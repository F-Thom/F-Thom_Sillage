/* SPDX-License-Identifier: GPL-3.0-only
 * The plate: J. Dattorro, "Effect Design, Part 1", JAES 1997, as Charles Vestal's FoMni and AMB-1 have it and DUB-1
 * plays it (fm1-dub firmware/src/dsp/amb.c, "reverb: Dattorro's plate"; GPL-3.0-only). Fixed-point port for Sillage,
 * 2026: F-Thom.
 *
 * PLATE (branch effects, SILLAGE_REV_PLATE): the reverb bus's one model, in place of ROOM, SPRING, HALL and STADIUM (the
 * user's: a long reverb, DUB-1's). Four input diffusers, then a figure-eight tank of two halves, each a modulated
 * allpass, a delay, a damping low-pass, an allpass and a delay, feeding the other half; stereo out from seven taps a
 * side. At half the rate (22.05 kHz, as DUB-1 and HALL: the send every other sample, 1 2 1; the outputs back between
 * samples), so its lengths are the paper's (29761 Hz) times 22050 / 29761 (PL_DS).
 * Knobs (GLO > REVERB): DECAY (G_RSIZE: the tank's gain, 0.50 .. 0.985: RT60 ~1 s .. ~40 s), DAMP (G_RDAMP: the tank's
 * low-passes, bright .. dark), FILTER (G_RTONE, -50 .. 50: 0 flat, below a low-pass closing to 200 Hz, above a
 * high-pass opening to 3 kHz, on the outputs: a sweep moves the tail that is already ringing), PRE-DELAY (G_RPRE,
 * fx.c rev_model). Departures from DUB-1: no 30 ms predelay of its own (PRE-DELAY's); its LFO a sine table, once a
 * block; DECAY reaches 0.985 (DUB-1: 0.95); the FILTER is Sillage's.
 * Fixed point: the lines int32 (67 KB in the pool), the send at HALL's level with PL_SH more bits under it (in int16
 * lines a tail's last 30 dB were a few steps, the rounding ate it: 19 s where DUB-1's rings 63); products through 64
 * bits; the allpasses' rounded to the nearest, the decay's too while loud, towards zero once quiet (a tail ends in exact
 * silence, no limit cycle); the low-passes keep their steps' remainders (no offset). Mono in, the mid added to out and the side into rev_side (HALL's way: rev_side_mix). */
#define PL_DS(n) (((n) * 7409 + 5000) / 10000)          /* the paper's samples at 29761 Hz -> 22050 Hz */
#define PL_EXC PL_DS(16)                                /* the modulated allpasses' swing, samples */
enum { PL_IN1, PL_IN2, PL_IN3, PL_IN4, PL_APL, PL_D1L, PL_AP2L, PL_D2L, PL_APR, PL_D1R, PL_AP2R, PL_D2R, PL_NL };
static const uint16_t PL_LEN[PL_NL] = {PL_DS(142), PL_DS(107), PL_DS(379), PL_DS(277), PL_DS(672) + PL_EXC + 2,
                                       PL_DS(4453), PL_DS(1800), PL_DS(3720), PL_DS(908) + PL_EXC + 2, PL_DS(4217),
                                       PL_DS(2656), PL_DS(3163)};
#define PL_TOTAL (PL_DS(142) + PL_DS(107) + PL_DS(379) + PL_DS(277) + PL_DS(672) + PL_DS(4453) + PL_DS(1800) + \
                  PL_DS(3720) + PL_DS(908) + PL_DS(4217) + PL_DS(2656) + PL_DS(3163) + 2 * (PL_EXC + 2))
#define PL_LFO ((uint32_t)(0.70 * CTL / FS * 4294967296.0))   /* the tank's wobble, 0.70 Hz (DUB-1's), a block */
#define PL_SH 8                                         /* the lines' extra bits */
#define PL_MAX (32767 << PL_SH)                         /* .. their clamp (HALL's int16 full scale) */
#ifndef PL_IN
#define PL_IN 2580                                      /* the send's level into the lines (HALL's), Q15 */
#endif
#ifndef PL_OUT
#define PL_OUT 120                                      /* the outputs' gain, / 32 (measured: the loudest 50 ms of a burst as HALL's) */
#endif
static struct {
    int32_t b[PL_TOTAL];                                /* the lines, one after another */
    uint16_t i[PL_NL];                                  /* each line's write index */
    int32_t x, m, s;                                    /* the send's last sample; the last mid and side out */
    int32_t bw, bwe, dl, dle, dr, dre;                  /* the input's low-pass, the tank's two (their remainders) */
    int32_t f1[2], f2[2];                               /* the FILTER's states, left and right */
    uint32_t ph;                                        /* the wobble's phase */
} pl __attribute__((section(".pool")));

static inline int32_t *pl_line(uint32_t k)
{
    uint32_t o = 0, j;
    for (j = 0; j < k; j++)
        o += PL_LEN[j];
    return pl.b + o;
}
/* line k (from b): the sample d back from the next write (d = its length: the oldest) */
static inline int32_t pl_tap(const int32_t *b, uint32_t k, uint32_t d)
{
    uint32_t w = pl.i[k];
    return b[w >= d ? w - d : w + PL_LEN[k] - d];
}
#ifdef PL_PEAK
static int32_t pl_peak;                                 /* (host measures: the lines' largest value before the clamp) */
#endif
static inline void pl_push(int32_t *b, uint32_t k, int32_t v)
{
    uint32_t w = pl.i[k];
#ifdef PL_PEAK
    if ((v < 0 ? -v : v) > pl_peak)
        pl_peak = v < 0 ? -v : v;
#endif
    b[w] = clamp(v, -PL_MAX, PL_MAX);
    pl.i[k] = (uint16_t)(w + 1u >= PL_LEN[k] ? 0u : w + 1u);
}
static inline int32_t pl_mul(int32_t x, int32_t g) { return (int32_t)(((int64_t)x * g + 16384) >> 15); }   /* Q15 */
/* an allpass of length d (its line's), coefficient g (Q15): x -> out; rounded to the nearest */
static inline int32_t pl_ap(int32_t *b, uint32_t k, uint32_t d, int32_t x, int32_t g)
{
    int32_t z = pl_tap(b, k, d), v = clamp(x - pl_mul(z, g), -PL_MAX, PL_MAX);
    pl_push(b, k, v);
    return z + pl_mul(v, g);
}
/* .. its length d8 (Q8: between samples) */
static inline int32_t pl_ap_mod(int32_t *b, uint32_t k, uint32_t d8, int32_t x, int32_t g)
{
    int32_t z0 = pl_tap(b, k, d8 >> 8), z1 = pl_tap(b, k, (d8 >> 8) + 1u), v;
    int32_t z = z0 + (int32_t)(((int64_t)(z1 - z0) * (int32_t)(d8 & 255u) + 128) >> 8);
    v = clamp(x - pl_mul(z, g), -PL_MAX, PL_MAX);
    pl_push(b, k, v);
    return z + pl_mul(v, g);
}
/* x g (g Q15 < 1, the decay): rounded to the nearest while x is loud (the tail decays as it should: a truncation made a
 * long one die early, 18 s for DUB-1's 20), towards zero once it is quiet (it ends in exact silence, no limit cycle) */
#define PL_LOUD 64                                      /* (a quarter of an int16 step) */
static inline int32_t pl_g(int32_t x, int32_t g)
{
    int64_t m = (int64_t)x * g;
    return (int32_t)((m + ((uint32_t)(x + PL_LOUD) > 2u * PL_LOUD ? 16384 : (int32_t)(m >> 63) & 32767)) >> 15);
}
/* a one-pole low-pass at k (Q15), its state *l and its step's remainder *e */
static inline int32_t pl_lp(int32_t x, int32_t k, int32_t *l, int32_t *e)
{
    int64_t v = (int64_t)(x - *l) * k + *e;
    *e = (int32_t)(v & 32767);
    *l += (int32_t)(v >> 15);
    return *l;
}
/* the FILTER (G_RTONE f, -50 .. 50) on y (side c): the Simper SVF of fx.c's FILTR insert, Butterworth; at half the
 * rate, so a frequency's index is 14 above its own (SVF_G is for 44.1 kHz; 127: 30 Hz .. 16 kHz in 127 steps) */
#define PL_K 5793                                       /* damping sqrt(2), Q12 */
static inline int32_t pl_filter(const tsvf_t *c, int32_t f, int32_t y, uint32_t ch)
{
    int32_t in = clamp(y, -150000, 150000), v3 = in - pl.f2[ch], v1, v2;
    v1 = (c->a1 * pl.f1[ch] + c->a2 * v3 + 4096) >> 13;
    v2 = pl.f2[ch] + ((c->a2 * pl.f1[ch] + c->a3 * v3 + 4096) >> 13);
    pl.f1[ch] = clamp(2 * v1 - pl.f1[ch], -150000, 150000);
    pl.f2[ch] = clamp(2 * v2 - pl.f2[ch], -150000, 150000);
    return f < 0 ? v2 : in - ((PL_K * v1) >> 12) - v2;
}

static void rev_plate_clear(void)
{
    memset(&pl, 0, sizeof pl);
}

/* a block of the send (n = CTL) -> the mid added to out, the side into rev_side */
static __attribute__((noinline)) void rev_plate(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int32_t *bi1 = pl_line(PL_IN1), *bi2 = pl_line(PL_IN2), *bi3 = pl_line(PL_IN3), *bi4 = pl_line(PL_IN4);
    int32_t *bapl = pl_line(PL_APL), *bd1l = pl_line(PL_D1L), *bap2l = pl_line(PL_AP2L), *bd2l = pl_line(PL_D2L);
    int32_t *bapr = pl_line(PL_APR), *bd1r = pl_line(PL_D1R), *bap2r = pl_line(PL_AP2R), *bd2r = pl_line(PL_D2R);
    int32_t sz = clamp(song.g[G_RSIZE], 0, 127), dm = clamp(song.g[G_RDAMP], 0, 127), f = clamp(song.g[G_RTONE], -50, 50);
    int32_t dec = 16384 + sz * 15892 / 127;             /* 0.50 .. 0.985, Q15 */
    int32_t dd2 = clamp(dec + 4915, 8192, 16384);       /* the second allpasses: decay + 0.15 in 0.25 .. 0.5 (Dattorro) */
    int32_t kd = 31130 - dm * 170;                      /* the tank's low-pass: 0.95 (bright) .. 0.29 (dark) */
    int32_t xp = pl.x, mp = pl.m, sp = pl.s, ls, lc;
    uint32_t i, d8l, d8r;
    tsvf_t c;
    (void)n;
    pl.ph += PL_LFO;
    ls = osc_sine(pl.ph), lc = osc_sine(pl.ph + 0x40000000u);
    d8l = (uint32_t)((PL_DS(672) << 8) + ((ls * PL_EXC) >> 7));   /* (Q8; +-PL_EXC samples) */
    d8r = (uint32_t)((PL_DS(908) << 8) + ((lc * PL_EXC) >> 7));
    if (f)
        tsvf_coef_k(&c, (f < 0 ? 127 + f * 89 / 50 : f * 93 / 50) * 256 + 14 * 256, PL_K);   /* (LP 16 kHz .. 200 Hz,
                                                         * HP 32 Hz .. 3 kHz) */
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, a, b, fl, fr, l, r, mm, ss;
        xp = rev_in[2u * i + 1u];
        x = (int32_t)(((int64_t)clamp(x, -262143, 262143) * PL_IN) >> (15 - PL_SH));
        fl = pl_tap(bd2r, PL_D2R, PL_DS(3163)), fr = pl_tap(bd2l, PL_D2L, PL_DS(3720));   /* the tank's returns */
        x = pl_lp(x, 27525, &pl.bw, &pl.bwe);           /* the input's bandwidth: 0.84 (0.6 at the full rate) */
        x = pl_ap(bi1, PL_IN1, PL_DS(142), x, 24576);   /* the diffusers: 0.75, 0.75, 0.625, 0.625 */
        x = pl_ap(bi2, PL_IN2, PL_DS(107), x, 24576);
        x = pl_ap(bi3, PL_IN3, PL_DS(379), x, 20480);
        x = pl_ap(bi4, PL_IN4, PL_DS(277), x, 20480);
        a = pl_ap_mod(bapl, PL_APL, d8l, x + pl_g(fl, dec), -22938);   /* the left half: -0.7 */
        pl_push(bd1l, PL_D1L, a);
        b = pl_lp(pl_tap(bd1l, PL_D1L, PL_DS(4453)), kd, &pl.dl, &pl.dle);
        b = pl_ap(bap2l, PL_AP2L, PL_DS(1800), pl_g(b, dec), dd2);
        pl_push(bd2l, PL_D2L, b);
        a = pl_ap_mod(bapr, PL_APR, d8r, x + pl_g(fr, dec), -22938);   /* the right half */
        pl_push(bd1r, PL_D1R, a);
        b = pl_lp(pl_tap(bd1r, PL_D1R, PL_DS(4217)), kd, &pl.dr, &pl.dre);
        b = pl_ap(bap2r, PL_AP2R, PL_DS(2656), pl_g(b, dec), dd2);
        pl_push(bd2r, PL_D2R, b);
        l = pl_tap(bd1r, PL_D1R, PL_DS(266)) + pl_tap(bd1r, PL_D1R, PL_DS(2974)) - pl_tap(bap2r, PL_AP2R, PL_DS(1913)) +
            pl_tap(bd2r, PL_D2R, PL_DS(1996)) - pl_tap(bd1l, PL_D1L, PL_DS(1990)) - pl_tap(bap2l, PL_AP2L, PL_DS(187)) -
            pl_tap(bd2l, PL_D2L, PL_DS(1066));
        r = pl_tap(bd1l, PL_D1L, PL_DS(353)) + pl_tap(bd1l, PL_D1L, PL_DS(3627)) - pl_tap(bap2l, PL_AP2L, PL_DS(1228)) +
            pl_tap(bd2l, PL_D2L, PL_DS(2673)) - pl_tap(bd1r, PL_D1R, PL_DS(2111)) - pl_tap(bap2r, PL_AP2R, PL_DS(335)) -
            pl_tap(bd2r, PL_D2R, PL_DS(121));
        l = (int32_t)(((int64_t)l * 19661) >> (15 + PL_SH));   /* x 0.6 (Dattorro's), the extra bits off */
        r = (int32_t)(((int64_t)r * 19661) >> (15 + PL_SH));
        if (f) {
            l = pl_filter(&c, f, l, 0);
            r = pl_filter(&c, f, r, 1);
        }
        mm = (l + r) * PL_OUT >> 5, ss = (l - r) * PL_OUT >> 5;
        out[2u * i] += (mp + mm) >> 1;                  /* back to 44.1 kHz, between samples */
        out[2u * i + 1u] += mm;
        rev_side[2u * i] = (sp + ss) >> 1;
        rev_side[2u * i + 1u] = ss;
        mp = mm, sp = ss;
    }
    pl.x = xp, pl.m = mp, pl.s = sp;
    hl.side = 1;
}
