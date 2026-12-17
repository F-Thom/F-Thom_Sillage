/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Javier (Animatek): the ATEK303 SEQ's generator this ports (FM1-Animatek atek303/app/dsp/acid_pattern.c,
 * after src/AcidPattern.hpp, AcidGen.hpp, AcidCorpus.hpp of UZZ-VCV-RACK). Integer port for Sillage, 2026: F-Thom.
 *
 * (branch ACID, SILLAGE_ENG_ACID) SEQ TOOLS' ACID (G4 on a melodic track): a new 303 line into the track's steps
 * 1..LEN, the generator v5 of the ATEK303 SEQ: a rhythm cell of 3 or 4 steps repeated with activation thresholds (the
 * cell's first step more often on), ties, a small vocabulary of scale degrees drawn by a corpus's pitch-class
 * weights, a contour (pedal, rise, fall, zigzag, scatter) shifted now and then, octave jumps, accents (the cell's start
 * more), slides out of a note into the next one (the big leaps more, the octave most), the range folded in.
 * The knobs are ATEK303's firmware defaults (DENSITY 1.0, RANGE 0.80, ACCENTS 0.51, SLIDES 0.44, TIE 0.4). The track's
 * SCALE and ROOT (CHR: ATEK's ACID scale, the minor pentatonic), its notes from C2 + ROOT on an ACID track (ATEK's
 * octave -1; a note below C1 an octave up), C3 + ROOT on another. Every random draw is in the C++'s order on its own stream; the probabilities are
 * Q24 here, so a seed's line is near, not bit for bit, VCV's. Main loop only (no float: Sillage has none) */

#define AG_N NSTEP                                     /* 64, as ACID_MAX_STEPS */
#define AG_Q (1 << 24)
#define AG_QF(x) ((int32_t)((x) * 16777216.0 + 0.5))
enum { AG_REST, AG_NOTE, AG_TIE };
enum { AGC_PEDAL, AGC_RISE, AGC_FALL, AGC_ZIGZAG, AGC_SCATTER, AGC_N };
typedef struct { int8_t degree, octave; uint8_t accent, slide; } ag_pitch_t;
typedef struct { uint8_t n; int8_t s[12]; } ag_scale_t;
typedef struct {
    uint8_t len, npitch, time[AG_N];
    ag_pitch_t pitch[AG_N];
} ag_pattern_t;

static const int16_t AG_PC_WEIGHT[12] = {538, 138, 123, 173, 112, 181, 100, 146, 173, 119, 219, 108};   /* x100 */
#define AG_VOCAB_MAX 7
static const int32_t AG_VOCAB_CDF[AG_VOCAB_MAX] = {AG_QF(0.143), AG_QF(0.264), AG_QF(0.457), AG_QF(0.636), AG_QF(0.772),
                                                   AG_QF(0.851), AG_Q};
static const int32_t AG_SLIDE_BY_LEAP[13] = {AG_QF(0.074), AG_QF(0.274), AG_QF(0.348), AG_QF(0.217), AG_QF(0.525),
    AG_QF(0.307), AG_QF(0.406), AG_QF(0.241), AG_QF(0.307), AG_QF(0.226), AG_QF(0.280), AG_QF(0.320), AG_QF(0.391)};
#define AG_DENSITY AG_Q                                 /* the knobs (ATEK303 firmware's defaults) */
#define AG_RANGE AG_QF(0.80)
#define AG_SLIDE AG_QF(0.44)
#define AG_ACC_CURVE 6420614                            /* 0.9 ACCENTS^1.27, ACCENTS 0.51 */
#define AG_TWO_OCT AG_QF(0.45 * (0.80 - 0.35) / 0.65)   /* two octaves' share of the jumps: clamp((RANGE - .35) / .65) x .45 */
#define AG_TIE_CHANCE 3346048                           /* min(0.9, 2.77 x 0.072 x TIE / 0.4), TIE 0.4 */

static int ag_semi(const ag_scale_t *sc, int d, int o)
{
    int i = (d % sc->n + sc->n) % sc->n;
    return sc->s[i] + 12 * (o + (d - i) / sc->n);
}
static uint32_t ag_next(uint32_t *r)
{
    *r ^= *r << 13;
    *r ^= *r >> 17;
    *r ^= *r << 5;
    return *r;
}
static int32_t ag_unit(uint32_t *r) { return (int32_t)(ag_next(r) >> 8); }   /* 0 .. 1, Q24 */
static int ag_pick(uint32_t *r, int n) { return n > 0 ? (int)(((int64_t)ag_unit(r) * n) >> 24) % n : 0; }
static uint32_t ag_mix(uint32_t seed, uint32_t stream)
{
    uint32_t z = seed ^ stream ^ 0x9e3779b9u;
    z ^= z >> 16;
    z *= 0x85ebca6bu;
    z ^= z >> 13;
    z *= 0xc2b2ae35u;
    z ^= z >> 16;
    return z ? z : 1u;
}
static int32_t ag_activation(int32_t u, int cell_start)          /* Q24, may pass 1 */
{
    int32_t fl = cell_start ? AG_QF(0.30) : AG_QF(0.05), rs = cell_start ? AG_QF(1 / 0.70) : AG_QF(1 / 0.80);   /* (no 64-bit */
    return u <= fl ? 0 : (int32_t)(((int64_t)(u - fl) * rs) >> 24);                                       /* division) */
}
static int ag_vocab(int *voc, const ag_scale_t *sc, int want, uint32_t *r)
{
    uint8_t taken[12] = {0};
    int nv = 1, d, i, j;
    voc[0] = 0;
    taken[0] = 1;
    while (nv < want && nv < 12) {
        int32_t total = 0, x;
        for (d = 1; d < sc->n; d++)
            if (!taken[d])
                total += AG_PC_WEIGHT[sc->s[d] % 12];
        if (total <= 0)
            break;
        x = (int32_t)(((int64_t)ag_unit(r) * total) >> 24);
        for (d = 1; d < sc->n; d++) {
            if (taken[d])
                continue;
            x -= AG_PC_WEIGHT[sc->s[d] % 12];
            if (x < 0) {
                taken[d] = 1;
                voc[nv++] = d;
                break;
            }
        }
    }
    for (i = 1; i < nv; i++)
        for (j = i; j > 0 && voc[j - 1] > voc[j]; j--) {
            int t = voc[j];
            voc[j] = voc[j - 1];
            voc[j - 1] = t;
        }
    return nv;
}
static void ag_fold(ag_pattern_t *p, const ag_scale_t *sc, int limit)   /* the range: the far notes an octave in */
{
    int pass, i;
    for (pass = 0; pass < 6; pass++) {
        int lo = 999, hi = -999, from, delta, moved = 0, mid;
        for (i = 0; i < p->npitch; i++) {
            int v = ag_semi(sc, p->pitch[i].degree, p->pitch[i].octave);
            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
        if (hi - lo <= limit)
            return;
        mid = (hi + lo) / 2;
        from = (hi - mid) >= (mid - lo) ? hi : lo;
        delta = from == hi ? -1 : 1;
        for (i = 0; i < p->npitch; i++) {
            ag_pitch_t *q = &p->pitch[i];
            int o = q->octave + delta;
            if (ag_semi(sc, q->degree, q->octave) != from || o < -2 || o > 2)
                continue;
            q->octave = (int8_t)o;
            moved = 1;
        }
        if (!moved)
            return;
    }
}

/* acid_generate (v5), into p; returns the contour */
static __attribute__((noinline)) int ag_generate(ag_pattern_t *p, const ag_scale_t *sc, int length, uint32_t seed)
{
    uint32_t style = ag_mix(seed, 0x5354594cu), tr = ag_mix(seed, 0x54494d45u), pr = ag_mix(seed, 0x50495443u);
    uint32_t orr = ag_mix(seed, 0x4f435441u), ar = ag_mix(seed, 0x41434345u), sr = ag_mix(seed, 0x534c4944u);
    int32_t act[AG_N], u;
    uint8_t tie[AG_N] = {0};
    int cand_at[AG_N], ev_at[AG_N], vocab[12], cv[4] = {0}, vshift[AG_N] = {0};
    ag_pitch_t cand[AG_N];
    int cell, contour, want, forced = 0, s, i, ncand = 0, nv, ev;
    static const int32_t CW[AGC_N] = {AG_QF(0.22), AG_QF(0.18), AG_QF(0.15), AG_QF(0.26), AG_QF(0.19)};
    memset(p, 0, sizeof *p);
    p->len = (uint8_t)length;
    cell = ag_unit(&style) < AG_QF(0.25) ? 3 : 4;
    u = ag_unit(&style);
    for (contour = 0; contour < AGC_N; contour++)
        if ((u -= CW[contour]) <= 0)
            break;
    if (contour == AGC_N)
        contour = AGC_PEDAL;
    u = ag_unit(&style);
    for (want = 1; want < AG_VOCAB_MAX && u >= AG_VOCAB_CDF[want - 1]; want++)
        ;
    want = want < sc->n ? want : sc->n;
    for (s = 0; s < length; s++) {                   /* the rhythm: thresholds, the lowest one always on */
        act[s] = ag_activation(ag_unit(&tr), s % cell == 0);
        if (act[s] < act[forced])
            forced = s;
    }
    for (s = 1; s < length; s++)
        tie[s] = act[s - 1] <= act[s] && ag_unit(&tr) < (tie[s - 1] ? (int32_t)(((int64_t)AG_TIE_CHANCE * AG_QF(0.35)) >> 24)
                                                                    : AG_TIE_CHANCE);
    for (s = 0; s < length; s++) {
        int on = act[s] <= AG_DENSITY || s == forced;
        p->time[s] = !on ? AG_REST : s > 0 && tie[s] ? AG_TIE : AG_NOTE;
    }
    if (p->time[forced] == AG_TIE)
        p->time[forced] = AG_NOTE;
    for (s = 0; s < AG_N; s++)
        cand_at[s] = -1;
    for (s = 0; s < length; s++)
        if ((act[s] <= AG_Q || s == forced) && !(s > 0 && tie[s] && s != forced))
            cand_at[s] = ncand++;
    nv = ag_vocab(vocab, sc, want, &pr);
    switch (contour) {                               /* the cell's degrees */
    case AGC_PEDAL:
        for (i = 0; i < cell; i++)
            cv[i] = (i == 0 || ag_unit(&pr) < AG_QF(0.45)) ? 0 : ag_pick(&pr, nv);
        break;
    case AGC_RISE:
    case AGC_FALL: {
        int a, b;
        for (i = 0; i < cell; i++)
            cv[i] = ag_pick(&pr, nv);
        for (a = 0; a < cell; a++)
            for (b = a + 1; b < cell; b++)
                if (contour == AGC_RISE ? vocab[cv[b]] < vocab[cv[a]] : vocab[cv[b]] > vocab[cv[a]]) {
                    int t = cv[a];
                    cv[a] = cv[b];
                    cv[b] = t;
                }
        if (ag_unit(&pr) < AG_QF(0.6))
            cv[0] = 0;
        break;
    }
    case AGC_ZIGZAG: {
        int top = nv > 1 ? 1 + ag_pick(&pr, nv - 1) : 0;
        for (i = 0; i < cell; i++)
            cv[i] = i % 2 ? top : 0;
        break;
    }
    default:
        cv[0] = ag_pick(&pr, nv);
        for (i = 1; i < cell; i++)
            cv[i] = ag_unit(&pr) < AG_QF(0.40) ? cv[i - 1] : ag_pick(&pr, nv);
        break;
    }
    for (i = 1; i * cell < AG_N; i++)                /* the cell's repeats, shifted in the vocabulary now and then */
        if (nv > 1 && ag_unit(&pr) < AG_QF(0.45)) {
            static const int8_t SHIFT[6] = {1, -1, 1, -1, 2, -2};
            vshift[i] = SHIFT[ag_pick(&pr, 6)];
        }
    p->npitch = (uint8_t)ncand;
    for (i = 0; i < AG_N; i++) {                     /* a pitch for every candidate: degree, octave, accent */
        int pos = i % cell, rep = i / cell, vi = ((cv[pos] + vshift[rep]) % nv + nv) % nv, deg = vocab[vi];
        int32_t jump = (int32_t)(((int64_t)AG_RANGE * (pos == 0 ? AG_QF(0.55) : AG_QF(0.38))) >> 24), acc;
        ag_pitch_t *q = &p->pitch[i];
        if (rep > 0 && ag_unit(&pr) < AG_QF(0.18))
            deg = vocab[ag_pick(&pr, nv)];
        q->degree = (int8_t)deg;
        if (ag_unit(&orr) < jump) {
            int amount = ag_unit(&orr) < AG_TWO_OCT ? 2 : 1;
            q->octave = (int8_t)(ag_unit(&orr) < AG_QF(0.55) ? amount : -amount);
        }
        acc = pos == 0 ? (int32_t)(((int64_t)AG_ACC_CURVE * AG_QF(1.05)) >> 24) : (int32_t)(((int64_t)AG_ACC_CURVE * AG_QF(0.95)) >> 24);
        acc = acc > (pos == 0 ? AG_QF(0.95) : AG_QF(0.90)) ? (pos == 0 ? AG_QF(0.95) : AG_QF(0.90)) : acc;
        q->accent = ag_unit(&ar) < acc;
        q->slide = 0;
    }
    ag_fold(p, sc, 12 + 19);                         /* 12 + lround(RANGE x 24) */
    memcpy(cand, p->pitch, sizeof cand);
    p->npitch = 0;
    for (s = 0; s < length; s++)                     /* the notes that sound take their candidates' pitches */
        if (p->time[s] == AG_NOTE && cand_at[s] >= 0 && cand_at[s] < ncand)
            p->pitch[p->npitch++] = cand[cand_at[s]];
    for (s = 0, ev = 0; s < AG_N; s++)
        ev_at[s] = s < length && p->time[s] == AG_NOTE ? ev++ : -1;
    for (s = 0; s < length; s++) {                   /* slides: out of a note into the next step's note */
        int e = ev_at[s], nx = ev_at[(s + 1) % length], leap;
        ag_pitch_t *h;
        const ag_pitch_t *x;
        if (e < 0 || nx < 0)
            continue;
        h = &p->pitch[e];
        x = &p->pitch[nx];
        leap = ag_semi(sc, x->degree, x->octave) - ag_semi(sc, h->degree, h->octave);
        leap = leap < 0 ? -leap : leap;
        if (!leap)
            continue;
        {
            int32_t ch = (int32_t)(((int64_t)AG_SLIDE_BY_LEAP[leap > 12 ? 12 : leap] * 2 * AG_SLIDE) >> 24);
            h->slide = ag_unit(&sr) < (ch > AG_QF(0.95) ? AG_QF(0.95) : ch);
        }
    }
    return contour;
}

/* the line into t's steps 1..len: a NOTE its note, ACCENT, SLIDE; a TIE the note before going on; the rest emptied */
static const char *const AG_CONTOUR[AGC_N] = {"PEDAL", "RISE", "FALL", "ZIGZAG", "SCATTER"};
static const char *acid_line(track_t *t, uint32_t len, uint32_t seed)
{
    static ag_pattern_t pat;
    ag_scale_t sc;
    uint32_t mask = scale_mask(t), i, pc;
    int base = (t->eng_req == ENGI_ACID ? 36 : 48) + t->p[P_ROOT] % 12, contour, ev = 0, last = 0, have = 0;
    if (mask == 0xFFFu)
        mask = 1u | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 10;   /* CHR: ATEK's ACID scale */
    for (pc = 0, sc.n = 0; pc < 12u; pc++)
        if ((mask >> pc) & 1u)
            sc.s[sc.n++] = (int8_t)pc;
    if (!sc.n || sc.s[0]) {                          /* (every scale has its root) */
        sc.n = 1;
        sc.s[0] = 0;
    }
    len = len < 1u ? 1u : len > AG_N ? AG_N : len;
    contour = ag_generate(&pat, &sc, (int)len, seed ? seed : 1u);
    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        step_clear(s);
        if (pat.time[i] == AG_NOTE && ev < pat.npitch) {
            const ag_pitch_t *q = &pat.pitch[ev++];
            last = base + ag_semi(&sc, q->degree, q->octave);
            last = clamp(last < 24 ? last + 12 : last, 0, 127);   /* (below C1, 32.7 Hz: an octave up, else unheard) */
            have = 1;
            s->time = ST_NOTE;
            s->n = 1;
            s->note[0] = (uint8_t)last;
            s->vel = 96;
            s->flags = (uint8_t)((q->accent ? SF_ACCENT : 0u) | (q->slide ? SF_SLIDE : 0u));
        } else if (pat.time[i] == AG_TIE && have) {
            s->time = ST_TIE;
            s->n = 1;
            s->note[0] = (uint8_t)last;
            s->vel = 96;
        } else {
            have = 0;
        }
    }
    return AG_CONTOUR[contour];
}
