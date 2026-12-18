/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Javier (Animatek): the ATEK303 voice this ports (FM1-Animatek atek303/app/dsp/atek_voice.c)
 * Open303 parts: Copyright (c) Robin Schmidt (www.rs-met.com), MIT licence.
 * Fixed-point port for Sillage, 2026: F-Thom.
 *
 * ACID (branch ACID, SILLAGE_ENG_ACID): a TB-303 voice, mono, after Animatek's ATEK303 for the FM-1, in fixed point
 * (Sillage has no float). Piece by piece, as atek_voice.c has them:
 *   - Open303's control side: the filter envelope (pure decay, DECAY's range of the schematic, 200 ms for an accented
 *     note), the measured cutoff / env-mod mapping (env_mod_scaler), the accent's RC into the cutoff, the amp envelope
 *     (attack 0, 1230 ms decay, released in 1 ms, 50 ms accented, plus the filter envelope's share while held), the
 *     declick;
 *   - ATEK's oscillator: a band-limited saw and a 44 % square (polyBLEP), their rounded edges and AC droops, and the
 *     extra layer behind WAVE's list (a sine, the other wave detuned, noise, ring, cross-mod: ATEK's 14 recipes);
 *   - ATEK's diode ladder: a soft diode (tanh) in each of the four cells, the real capacitor ratio, DRIVE, the feedback's
 *     high-pass, the resonance compensation;
 *   - ATEK's module: the accent build-up (fast and slow), slide in the pitch domain (tau 120 ms, between legato notes:
 *     a SLIDE step or keys held over each other), the OTA's and the output's soft saturation, analog drift.
 * Departures, on purpose (CPU: ATEK's float voice costs ~2,000 host instructions a sample):
 *   - 2x oversampling (ATEK 4x) and a two-sample average to come down (ATEK: a 12th-order elliptic);
 *   - the cutoff, its envelopes and the drift once a block (32 samples, 0.73 ms; ATEK: every sample / 16 samples);
 *   - TUNE is Sillage's (the track's, the global one), not ATEK's 400..480 Hz knob;
 *   - CUTOFF: the 303's range on 64..127, then down to 12 Hz on 0..64 (the sound fades out); the cutoff follows the key
 *     (100 %, from C2), so the resonance sits on the same harmonic whatever the note; below the 303's lowest cutoff the
 *     feedback's high-pass follows it down (else the resonance dies under ~150 Hz).
 * Units: signals Q24 (1.0 = 2^24), the ladder in units of its diodes' VT (ATEK's volts / 1.2); coefficients Q30.
 * State: the part's shared engine area (engines.c eng_mem), one voice a part (.poly 1). */
#include "acid_tables.h"
_Static_assert(ACID_OS == 1 || ACID_OS == 2 || ACID_OS == 4, "ACID_OS: 1, 2 or 4 (the down-sampling is a shift)");

static const char *const N_ACID_WAVE[] = {"SAW", "SAW+S", "FAT", "DTN+S", "SHINE", "METAL", "GROWL", "BRTH", "WILD",
                                          "OCTS", "OCT+", "5TH+", "SQR+S", "SQR"};
static const char *const N_ACID_DRIFT[] = {"OFF", "SUBTL", "MARKD", "HEAVY"};

#define AQ (1 << 24)
#define AQF(x) ((int32_t)((x) * 16777216.0 + 0.5))
typedef struct {
    uint32_t ph, ph2, phs, rng, drng;
    int32_t lp_saw, lp_sq, hs_y, hs_x, hq_y, hq_x, hs2_y, hq2_y;   /* the edges and droops (hs2 / hq2: the other wave) */
    int32_t lp_saw2, lp_sq2, hs2_x, hq2_x;
    int32_t pk0, pk1, pk2;                                         /* pink noise */
    int32_t y1, y2, y3, y4, fbhp, fbprev, h1x, h1y, h2x, h2y;      /* the ladder; the high-passes */
    int32_t apx, apy, nx1, nx2, ny1, ny2, ne;                      /* the output's all-pass and notch (ne: its remainder) */
    int32_t main, rc2, ampy, amps, accg, accf, accs, mdec;         /* the envelopes, the accent */
    int32_t slew, tgt, dp, dc;                                     /* pitch (pitch16 Q8), the drift */
    uint8_t live, ampon, racc, note;
} acid_part_t;

static inline int32_t amul(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 24); }     /* x Q24 */
static inline int32_t acoef(int32_t a, int32_t c) { return (int32_t)(((int64_t)a * c) >> 30); }    /* x Q30 */
static inline int32_t atanh24(int32_t x)                  /* tanh, Q24 in and out (the table to 8, then 1) */
{
    int32_t a = x < 0 ? -x : x, i = a >> 19, y;
    if (a < 0 || i >= 256)
        y = ACID_TANH[256];
    else
        y = ACID_TANH[i] + (int32_t)(((int64_t)(ACID_TANH[i + 1] - ACID_TANH[i]) * (a & 0x7FFFF)) >> 19);
    return x < 0 ? -y : y;
}
static inline uint32_t acid_rand(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
static inline int32_t acid_uni(uint32_t *s) { return (int32_t)(acid_rand(s) >> 7) - AQ; }   /* -1 .. 1, Q24 */

static acid_part_t *acid_of(const track_t *t) { return (acid_part_t *)eng_part(t); }

/* the accent and the filter envelope of a note (ATEK at_gate / set_accent_and_decay); retrig: a new attack (else a
 * slide into it: the pitch slews, the envelopes go on) */
static void acid_start(acid_part_t *a, const track_t *t, uint32_t note, int acc, int retrig)
{
    const int16_t *p = t->p;
    if (acc) {                                    /* the module's accent: the knob, more after accents (before this one's) */
        int32_t base = p[P_E5] * (AQ / 127);
        int32_t e = amul(base, AQ + amul(AQF(0.8), (a->accf + a->accs) >> 1));
        a->accg = e > AQ ? AQ : e;
        a->accf = a->accf + AQF(0.55) > AQ ? AQ : a->accf + AQF(0.55);
        a->accs = a->accs + AQF(0.55) > AQ ? AQ : a->accs + AQF(0.55);
    } else {
        a->accg = 0;
    }
    a->mdec = acc ? ACID_ACC_DEC : ACID_DEC[clamp(p[P_E4], 0, 127)];
    a->racc = (uint8_t)(acc != 0);
    a->note = (uint8_t)note;
    if (retrig) {
        if (!a->live) {                           /* from silence: clean states (ATEK trigger_note while idle) */
            a->lp_saw = a->lp_sq = a->hs_y = a->hs_x = a->hq_y = a->hq_x = 0;
            a->lp_saw2 = a->lp_sq2 = a->hs2_y = a->hs2_x = a->hq2_y = a->hq2_x = 0;
            a->y1 = a->y2 = a->y3 = a->y4 = a->fbhp = a->fbprev = 0;
            a->h1x = a->h1y = a->h2x = a->h2y = 0;
            a->apx = a->apy = a->nx1 = a->nx2 = a->ny1 = a->ny2 = a->ne = 0;
            a->ph = a->ph2 = a->phs = 0;
            a->amps = 0;
        }
        a->main = AQ;                             /* mainEnv.trigger() */
        a->ampy = AQ;                             /* ampEnv.noteOn: attack 0, straight to the top */
        a->ampon = 1;
        a->live = 1;
        a->slew = a->tgt;                         /* no slide into an attack */
    }
}

static void acid_note_on(track_t *t, voice_t *v)
{
    acid_part_t *a = acid_of(t);
    a->tgt = v->pitch16 << 8;
    acid_start(a, t, v->note, v->vel > 110, 1);
}

static int acid_done(track_t *t, voice_t *v)
{
    acid_part_t *a = acid_of(t);
    if (v->gate || a->ampy > (AQ >> 14) || a->amps > (AQ >> 14))
        return 0;
    a->live = 0;
    return 1;
}

/* ATEK's dac_error_cents: a fixed error per note (-1 .. 1, Q24), the "unit" 0 */
static int32_t acid_dac(uint32_t note)
{
    uint32_t h = note * 2654435761u;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return (int32_t)(h & 0xFFFFu) * 512 - AQ;
}

/* one oscillator sample (ATEK osc_sample, osc_sample_layer), Q24, the 303's +-1 */
static inline int32_t acid_edge(int32_t *lp, int32_t *hy, int32_t *hx, int32_t x, int32_t alp, int32_t ahp)
{
    *lp += acoef(x - *lp, alp);
    *hy = acoef(*hy + *lp - *hx, ahp);
    *hx = *lp;
    return *hy;
}
static inline int32_t acid_saw(uint32_t ph, uint32_t inc) { return osc_saw(ph, inc) * 512; }
static inline int32_t acid_sqr(uint32_t ph, uint32_t inc)   /* ATEK's comparator: +1 for the cycle's first 44 %, else -1 */
{
    return (osc_saw(ph + 2405181686u, inc) - osc_saw(ph, inc)) * 512 - AQF(0.12);   /* (two saws 0.56 apart) */
}
static __attribute__((noinline)) int32_t acid_layer(acid_part_t *a, const acid_osc_t *o, uint32_t inc)
{
    int32_t sine = 0, saw, sq, tb, out;
    uint32_t dt = inc, ps, pq, ds, dq;
    int sine_on = o->sin || o->ring || o->xmod;
    if (sine_on) {
        a->phs += (uint32_t)(((uint64_t)inc * (uint32_t)o->sin_r) >> 16);
        sine = sine_i(a->phs) * 512;
    }
    if (o->xmod) {                                /* linear FM of the 303's ramp, kept under Nyquist */
        int64_t d = (int64_t)inc + (((int64_t)inc * amul(o->xmod, sine * 4)) >> 24);
        dt = d < 0 ? 0u : d > 1932735283 ? 1932735283u : (uint32_t)d;
    }
    a->ph += dt;
    ps = pq = a->ph;
    ds = dq = dt;
    if (o->oth_r != 65536) {                      /* the other wave on its own phase */
        uint64_t d2 = ((uint64_t)dt * (uint32_t)o->oth_r) >> 16;
        uint32_t dt2 = d2 > 1932735283u ? 1932735283u : (uint32_t)d2;
        a->ph2 += dt2;
        if (o->sq) {
            ps = a->ph2;
            ds = dt2;
        } else {
            pq = a->ph2;
            dq = dt2;
        }
    }
    saw = acid_edge(&a->lp_saw, &a->hs_y, &a->hs_x, acid_saw(ps, ds), ACID_A_LP_SAW, ACID_A_HP_SAW);
    sq = acid_edge(&a->lp_sq, &a->hq_y, &a->hq_x, acid_sqr(pq, dq), ACID_A_LP_SQ, ACID_A_HP_SQ);
    tb = o->sq ? sq : saw;
    if (o->oth)                                   /* both waves: normalised as if uncorrelated */
        tb = amul(tb + amul(o->oth, o->sq ? saw : sq), o->norm);
    out = tb;
    if (sine_on)
        out = tb + amul(o->ring, amul(tb, sine) - tb) + amul(o->sin, sine);
    if (o->noise) {
        int32_t w = (int32_t)acid_rand(&a->rng) >> 7;                       /* white, Q24 */
        if (o->pink) {                                                      /* Paul Kellet's economy pink */
            a->pk0 = amul(AQF(0.99765), a->pk0) + amul(w, AQF(0.0990460));
            a->pk1 = amul(AQF(0.96300), a->pk1) + amul(w, AQF(0.2965164));
            a->pk2 = amul(AQF(0.57000), a->pk2) + amul(w, AQF(1.0526913));
            w = amul(AQF(0.25 * 1.35), a->pk0 + a->pk1 + a->pk2 + amul(w, AQF(0.1848)));
        }
        out += amul(o->noise, w);
    }
    return out;
}

/* the ladder at the oversampled rate (ATEK filt_sample), in VT units: in -> out */
typedef struct { int32_t b0, cb0, k, gc2, drive, fbhp; } acid_flt_t;
static inline int32_t acid_ladder(acid_part_t *a, const acid_flt_t *f, int32_t in)
{
    int32_t fb = amul(f->k, atanh24(a->y4)), x;
    a->fbhp = acoef(a->fbhp + fb - a->fbprev, f->fbhp);
    a->fbprev = fb;
    x = amul(f->drive, in) - a->fbhp;
    a->y1 += acoef(atanh24(x - a->y1 + a->y2), f->cb0);
    a->y2 += acoef(atanh24(a->y1 - 2 * a->y2 + a->y3), f->b0);
    a->y3 += acoef(atanh24(a->y2 - 2 * a->y3 + a->y4), f->b0);
    a->y4 += acoef(atanh24(a->y3 - 2 * a->y4), f->b0);
    if ((uint32_t)(a->y4 + (1 << 29)) > (1u << 30) || (uint32_t)(a->y1 + (1 << 29)) > (1u << 30))
        a->y1 = a->y2 = a->y3 = a->y4 = a->fbhp = a->fbprev = 0;   /* runaway: start again */
    return amul(f->gc2, a->y4);
}

/* the block's control side: cutoff, filter, amplitude (ATEK update_params and at_render's per-sample control) */
/* key tracking: the cutoff follows the note by ACID_KEYTRACK / 256 (C2, where the generator writes, unchanged), so the
 * resonance sits on the same harmonic whatever the note (the 303 has none: there a fixed cutoff screams on one note and
 * misses the next). Measured (RESO 127 against 0, ENV MOD 0, C2..C5): the resonance's level spread 11..18 dB note to note
 * without, 2..6 dB at 75 %, ~2 dB at 100 % */
#ifndef ACID_KEYTRACK
#define ACID_KEYTRACK 256
#endif
#define ACID_KT_REF (36 * 16)                     /* C2, pitch16 (ACID_P16_LO's floor is C2's) */
static void acid_control(acid_part_t *a, const track_t *t, const vmod_t *m, acid_flt_t *f, int32_t *amp1)
{
    const int16_t *p = t->p;
    int32_t k = clamp(p[P_E1], 0, 127), res = p[P_E2] * (AQ / 127), x = p[P_E3] * (AQ / 127), e, scaler, offset;
    int32_t c = k > ACID_K303 ? (k - ACID_K303) * (AQ / (127 - ACID_K303)) : 0;   /* the 303's CUTOFF (0 below its range) */
    int32_t tmp, expo, cut, i, fr, b0, ks, g, drift = clamp(p[P_E7], 0, 3);
    static const int32_t CUT_DRIFT[4] = {0, AQF(0.015), AQF(0.045), AQF(0.10)};
    e = amul(amul(x, x), x);                      /* the env mod pot: log (x^3) */
    scaler = amul(AQ - c, amul(e, AQF(3.773996325111173)) + AQF(0.736965594166206)) +
             amul(c, amul(e, AQF(4.194548788411135)) + AQF(0.864344900642434));
    offset = amul(c, AQF(0.048292930943553)) + AQF(0.294391201442418);
    a->main = acoef(a->main, a->mdec);            /* the filter envelope: a pure decay */
    tmp = a->accg ? a->main : 0;                  /* the accent's RC */
    a->rc2 = tmp + acoef(a->rc2 - tmp, ACID_RC2);
    expo = amul(scaler, a->main - offset) + amul(a->accg, a->rc2);   /* octaves */
    cut = (k >= ACID_K303 ? ACID_P16_303 + amul(c, ACID_P16_SPAN) : ACID_P16_LO + ACID_P16_LOSPAN / ACID_K303 * k)
          + (int32_t)(((int64_t)expo * (192 * 256)) >> 24)          /* pitch16 Q8 */
          + (m->cutoff * (ACID_P16_SPAN / (127 - ACID_K303)) >> 8)   /* LFO / matrix FILTER: CUTOFF's steps (the 303's) */
          + ((a->slew - (ACID_KT_REF << 8)) * ACID_KEYTRACK >> 8);   /* key tracking, from C2 (the slide's pitch) */
    if (drift)
        cut += amul(amul(a->dc, CUT_DRIFT[drift]), 70910);   /* log2(1 + x): 1.4427 x octaves */
    cut = clamp(cut >> 4, 0, 134 << 8);           /* semitones Q8 */
    i = cut >> 8;
    fr = cut & 255;
    b0 = ACID_B0[i] + (int32_t)(((int64_t)(ACID_B0[i + 1] - ACID_B0[i]) * fr) >> 8);
    ks = ACID_KS[i] + (int32_t)(((int64_t)(ACID_KS[i + 1] - ACID_KS[i]) * fr) >> 8);
    f->b0 = b0;
    f->fbhp = ACID_FB_HP[i + (fr >> 7)];          /* (the nearest semitone's) */
    f->cb0 = (int32_t)(((int64_t)b0 * 30037) >> 14);   /* the capacitor ratio 33 / 18 */
    g = (int32_t)(((int64_t)ks * 986895) >> 16);  /* the gain compensation (ATEK filt_coeffs): ks x 256 / 17, no divide */
    g = amul(g - AQ, res) + AQ;
    f->gc2 = 2 * amul(g, AQ + res);
    f->k = amul(ks << 8, res);
    if (f->k > 40 * AQ)                           /* (K_MAX 40: never with ks <= 25) */
        f->k = 40 * AQ;
    f->drive = (int32_t)(((int64_t)AQ * ACID_DRIVE[clamp(p[P_E6], 0, 127)]) >> 16);
    /* the amplitude: the amp envelope, the filter envelope's share while held, the declick */
    a->ampy = acoef(a->ampy, a->ampon ? ACID_AMP_DEC : a->racc ? ACID_AMP_REL_ACC : ACID_AMP_REL);
    tmp = a->ampy + (a->ampon ? amul(AQF(0.45) + 4 * a->accg, a->main) : 0);
    a->amps += acoef(tmp - a->amps, ACID_SMOOTH);
    *amp1 = a->amps;
    /* the accent build-up decays */
    a->accf = acoef(a->accf, ACID_ACC_FAST);
    a->accs = acoef(a->accs, ACID_ACC_SLOW);
}

static void acid_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    acid_part_t *a = acid_of(t);
    const int16_t *p = t->p;
    const acid_osc_t *o = &ACID_OSC[clamp(p[P_E0], 0, 13)];
    acid_flt_t f;
    int32_t amp0 = a->amps, amp1, pitch, fine, drift = clamp(p[P_E7], 0, 3), tgt = v->pitch16 << 8;
    uint32_t inc, i, j;
    static const int32_t DAC_CENTS[4] = {0, AQF(1.5), AQF(5.0), AQF(12.0)};
    static const int32_t DRIFT_CENTS[4] = {0, AQF(1.5), AQF(3.5), AQF(6.0)};
    if (tgt != a->tgt) {                          /* a new note without an attack: slide to it */
        a->tgt = tgt;
        acid_start(a, t, v->note, t->m_vel > 110, 0);
    }
    if (!v->gate)
        a->ampon = 0;                             /* the gate down: the amp releases */
    a->slew = a->tgt + acoef(a->slew - a->tgt, ACID_SLIDE);
    if (drift) {                                  /* the drift's random walks, pitch and cutoff */
        int32_t g1 = acid_uni(&a->drng) + acid_uni(&a->drng) + acid_uni(&a->drng);
        int32_t g2 = acid_uni(&a->drng) + acid_uni(&a->drng) + acid_uni(&a->drng);
        a->dp = clamp(acoef(a->dp, ACID_DRIFT_KEEP) + acoef(g1, ACID_DRIFT_STEP), -3 * AQ, 3 * AQ);
        a->dc = clamp(acoef(a->dc, ACID_DRIFT_KEEP) + acoef(g2, ACID_DRIFT_STEP), -3 * AQ, 3 * AQ);
    }
    acid_control(a, t, m, &f, &amp1);
    /* the pitch: the slewed note, plus what Sillage adds (TUNE, bend, the LFO, the matrix), plus the drift */
    pitch = a->slew + ((m->pitch16 - v->pitch_cur) << 8);
    if (drift)
        pitch += amul(amul(acid_dac(a->note), DAC_CENTS[drift]) + amul(a->dp, DRIFT_CENTS[drift]), 41);   /* cents Q24 -> Q8 */
    pitch = clamp(pitch, 0, 2047 << 8);
    inc = pitch_inc(pitch >> 8);
    fine = m->fine + ((pitch & 255) * 3786 >> 16);   /* the fraction of 1/16 semitone (14.79 / 4096) */
    if (fine)
        inc += (uint32_t)((int32_t)(inc >> 12) * fine);
    inc /= ACID_OS;
    if (inc > 1932735283u)
        inc = 1932735283u;
    for (i = 0; i < n; i++) {
        int32_t s = 0, ampi = amp0 + (int32_t)(((int64_t)(amp1 - amp0) * (int32_t)i) >> CTL_LOG2);
        for (j = 0; j < ACID_OS; j++) {
            int32_t x;
            if (o->on) {
                x = acid_layer(a, o, inc);
            } else {
                a->ph += inc;
                x = o->sq ? acid_edge(&a->lp_sq, &a->hq_y, &a->hq_x, acid_sqr(a->ph, inc), ACID_A_LP_SQ, ACID_A_HP_SQ)
                          : acid_edge(&a->lp_saw, &a->hs_y, &a->hs_x, acid_saw(a->ph, inc), ACID_A_LP_SAW, ACID_A_HP_SAW);
            }
            x = -amul(x, AQF(0.484 / 1.2));           /* OSC_GAIN, in VT units; inverted as ATEK's */
            {                                         /* the pre-filter high-pass, 44.5 Hz */
                int32_t y = acoef(x - a->h1x, ACID_HP1_B0) + acoef(a->h1y, ACID_HP1_A1);
                a->h1x = x;
                a->h1y = y;
                x = y;
            }
            s += acid_ladder(a, &f, x);
        }
        s >>= ACID_OS == 4 ? 2 : ACID_OS == 2 ? 1 : 0;   /* down to 44.1 kHz (a shift: a signed / 2 is the CPU's divide) */
        {                                             /* the output's fixed filters: all-pass 14 Hz, high-pass 24 Hz, */
            int32_t y = acoef(s - a->apy, ACID_AP) + a->apx;   /* notch 7.5 Hz (ATEK's, in its order) */
            a->apx = s;
            a->apy = y;
            s = y;
            y = acoef(s - a->h2x, ACID_HP2_B0) + acoef(a->h2y, ACID_HP2_A1);
            a->h2x = s;
            a->h2y = y;
            s = y;
            {                                         /* (its poles sit by DC: an error inside comes out x 874,000 */
                int64_t acc = (int64_t)ACID_N_B0 * (s + a->nx2) + (int64_t)ACID_N_B1 * a->nx1 +   /* there; the floor */
                              (int64_t)ACID_N_A1 * a->ny1 + (int64_t)ACID_N_A2 * a->ny2 + a->ne; /* made -0.044 of DC, */
                y = (int32_t)(acc >> 28);                                     /* a thump under every note: so the */
                a->ne = (int32_t)(acc - ((int64_t)y << 28));                  /* remainder goes into the next sample) */
            }
            a->nx2 = a->nx1;
            a->nx1 = s;
            a->ny2 = a->ny1;
            a->ny1 = y;
            s = y;
        }
        /* the OTA: 0.6 tanh(volts / 0.6), the ladder's VT 1.2; the amp; the output's soft saturation 7 tanh(V / 7)
         * at the module's 5 V a unit and back: 1.4 tanh(0.6 tanh(2 s) amp 2.5 / 7) */
        s = amul(AQF(0.6), atanh24(2 * s));
        s = amul(AQF(1.4), atanh24(amul(amul(s, ampi), AQF(2.5 / 7.0))));
        out[i] += voice_amp2(s >> 9, m, i);           /* Q24 -> Q15, x2: ATEK's +-1 at twice the voice level (as loud as ANALOG ACID) */
    }
}

/* the sounds: ATEK303's ACID CLASSIC, then the 15 factory presets of the ATEK303 1.6.1 (Javier's, from his FM-1), their
 * knobs x 127 (CUTOFF: 64 + x 63, the 303's range on the knob's upper half); their drive pedal as DIST, chorus / delay / reverb mixes as the sends. DRIVE +6 dB, DRIFT SUBTL (ATEK's) */
#define ACID_P(nm, w, c, r, em, d, ac, fx) {nm, {w, c, r, em, d, ac, 64, 1}, {0, 0, 127, 0}, 0, 1, fx, TAG(PT_BASS)}
static const preset_t ACID_PRESETS[] = {
    ACID_P("ACID CLASSIC", 0, 83, 99, 79, 48, 89, FX(0, 0, 23, 10)),
    ACID_P("COSMIC TRAX", 0, 73, 121, 23, 64, 76, FX(0, 5, 46, 13)),
    ACID_P("MELTED BOX", 0, 75, 127, 53, 28, 65, FX(40, 22, 41, 23)),
    ACID_P("ELEC PULSE", 0, 66, 127, 53, 28, 65, FX(60, 46, 41, 23)),
    ACID_P("ACID TRAX", 0, 82, 104, 84, 43, 91, FX(60, 0, 13, 13)),
    ACID_P("DUB ACID", 0, 64, 0, 127, 0, 76, FX(0, 5, 18, 1)),
    ACID_P("HYPER BLOB", 13, 89, 89, 119, 64, 122, FX(0, 19, 41, 19)),
    ACID_P("FUZZY SNAKE", 13, 73, 24, 46, 64, 122, FX(80, 108, 17, 9)),
    ACID_P("SPACE MELT", 13, 80, 89, 64, 89, 64, FX(0, 44, 38, 44)),
    ACID_P("LASER PULSE", 0, 89, 122, 70, 64, 65, FX(40, 22, 41, 23)),
    ACID_P("BUBBLE ZAP", 13, 88, 94, 116, 0, 89, FX(0, 5, 9, 1)),
    ACID_P("BENT LINE", 0, 68, 93, 8, 127, 127, FX(0, 5, 18, 1)),
    ACID_P("SQUELCH GOO", 0, 76, 0, 50, 0, 76, FX(0, 5, 18, 1)),
    ACID_P("SNAKE SMILE", 2, 78, 127, 0, 127, 127, FX(0, 5, 34, 1)),
    ACID_P("ACIDTRAK", 0, 102, 121, 23, 64, 76, FX(0, 5, 46, 13)),
    ACID_P("MELODIEE202", 0, 96, 123, 88, 117, 80, FX(0, 5, 46, 13)),
};

static const engine_t ENG_ACID = {
    .name = "ACID",
    .page_title = {"303", "MORE"},
    .edit = {
        {"WAVE", N_ACID_WAVE, 0, 13, 0, F_ENUM, 0},
        {"CUTOFF", 0, 0, 127, 86, F_PCT, 0},   /* (64: 313.8 Hz, the 303 knob's bottom; 0: 12 Hz at C2) */
        {"RESO", 0, 0, 127, 64, F_PCT, 0},
        {"ENV MOD", 0, 0, 127, 64, F_PCT, 0},
        {"DECAY", 0, 0, 127, 51, F_PCT, 0},
        {"ACCENT", 0, 0, 127, 64, F_PCT, 0},
        {"DRIVE", 0, 0, 127, 64, F_PCT, 0},
        {"DRIFT", N_ACID_DRIFT, 0, 3, 1, F_ENUM, 0},
    },
    .presets = ACID_PRESETS,
    .npresets = NELEM(ACID_PRESETS),
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = 1,
    .note_on = acid_note_on,
    .render = acid_render,
    .ownenv = 1,
    .done = acid_done,
};
