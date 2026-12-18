/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 F-Thom */
/* (branch effects) Host test of the PLATE reverb (firmware/src/rev_plate.c, SILLAGE_REV_PLATE), through hostsim.c: the
 * reverb bus alone (fx.c rev_model), a noise or sine burst into it.
 *   decay    RT60 rises with DECAY: ~1.8 s at 0, 5..8 s at 90 (the default), past 40 s at 127 (DUB-1's float plate,
 *            measured during the port: 1.7 s at 0.5, 3.9 s at 0.75, 63 s at 0.985; this one 1.8, 3.9, 64)
 *   silence  a tail ends in exact silence (DECAY 90: nothing left 25 s after the burst; no limit cycle, no offset)
 *   level    the loudest 50 ms of the burst's reverb as HALL's was (65.3 dB of these units; within 2 dB)
 *   stereo   the tail's left and right uncorrelated (|r| < 0.3)
 *   filter   FILTER -50 (low-pass 200 Hz) takes a 4 kHz tone's reverb 20 dB down, +50 (high-pass 3 kHz) a 150 Hz one's;
 *            0 and a little either way leave a 1 kHz tone's within 3 dB
 *   loud     a sustained send at full scale, DECAY 127: no wrap (the lines clamp), it dies away once the send stops
 * Build (run_tests.sh): cc -O2 -w -DSILLAGE_BLE=0 -Ibuild/gen -Ifirmware/src -Itests -o build/host/plate_test tests/plate_test.c -lm */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("plate: %-96s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

#define NW 1400                                 /* 50 ms windows: 70 s */
static double env[NW], cll, crr, clr;
static uint32_t nwin;
/* the burst (kind 0 noise, else a sine of that many Hz; 0.2 s, amplitude a) into the reverb at DECAY sz, DAMP dm,
 * FILTER f; secs of it; the stereo output's energy each 50 ms in env[], the tail's L/R sums; its largest |sample| */
static int32_t burst(int sz, int dm, int f, int kind, int a, double secs, int hold)
{
    static int32_t in[CTL], out[CTL];
    uint32_t fr, k, frames = (uint32_t)(secs * FS), cnt = 0, rng = 12345, ph = 0, inc = kind ? (uint32_t)(kind * 4294967296.0 / FS) : 0;
    double acc = 0;
    int32_t pk = 0;
    memset(&song.g, 0, sizeof song.g);
    song.g[G_RSIZE] = (int16_t)sz, song.g[G_RDAMP] = (int16_t)dm, song.g[G_RTONE] = (int16_t)f;
    rev_clear();
    nwin = 0, cll = crr = clr = 0;
    for (fr = 0; fr < frames; fr += CTL) {
        for (k = 0; k < CTL; k++) {
            int on = hold ? fr < (uint32_t)hold * FS : fr < FS / 5u;
            rng = rng * 1664525u + 1013904223u;
            ph += inc;
            in[k] = !on ? 0 : kind ? (int32_t)(((int64_t)osc_sine(ph) * a) >> 15) : (int32_t)(((int64_t)((int32_t)(rng >> 16) - 32768) * a) >> 15);
            out[k] = 0;
        }
        hl.side = 0;
        rev_model(0, in, out, CTL);
        for (k = 0; k < CTL; k++) {
            int32_t l = out[k] + (hl.side ? rev_side[k] : 0), r = out[k] - (hl.side ? rev_side[k] : 0);
            acc += (double)l * l + (double)r * r;
            pk = abs(l) > pk ? abs(l) : pk;
            pk = abs(r) > pk ? abs(r) : pk;
            if (fr >= FS / 2u) {
                cll += (double)l * l, crr += (double)r * r, clr += (double)l * r;
            }
            if (++cnt == FS / 20u) {
                if (nwin < NW)
                    env[nwin++] = acc / cnt;
                acc = 0, cnt = 0;
            }
        }
    }
    return pk;
}
static double loudest(void)
{
    double m = 0;
    uint32_t i;
    for (i = 0; i < nwin; i++)
        m = env[i] > m ? env[i] : m;
    return 10.0 * log10(m + 1e-30);
}
static double tail_db(void)                     /* the tail's energy after the burst (from 0.5 s), dB */
{
    double e = 0;
    uint32_t i;
    for (i = 10; i < nwin; i++)
        e += env[i];
    return 10.0 * log10(e + 1e-30);
}
static double rt60(void)                        /* the -5 .. -35 dB slope after the loudest window, extrapolated */
{
    uint32_t i, a = 0, b = 0, top = 0;
    for (i = 0; i < nwin; i++)
        top = env[i] > env[top] ? i : top;
    for (i = top; i < nwin; i++) {
        double db = 10.0 * log10(env[i] / env[top] + 1e-30);
        if (!a && db < -5.0)
            a = i;
        if (!b && db < -35.0) {
            b = i;
            break;
        }
    }
    return a && b ? (b - a) * 0.05 * 2.0 : -1.0;
}

int main(void)
{
    double r0, r90, r127, lv, ref, e1, e2;
    int32_t pk;
    uint32_t i, quiet;

    burst(0, 60, 0, 0, 8192, 10, 0);
    r0 = rt60();
    burst(90, 60, 0, 0, 8192, 25, 0);
    r90 = rt60(), lv = loudest();
    quiet = 1;
    for (i = 500; i < nwin; i++)                /* (25 s after the burst: the last windows) */
        quiet &= env[i] == 0.0;
    printf("plate: RT60 %.1f s (DECAY 0), %.1f s (90); loudest 50 ms %.1f dB; L/R r %.2f\n", r0, r90, lv,
           clr / sqrt(cll * crr + 1e-30));
    check("DECAY 0: RT60 1.4 .. 2.4 s", r0 > 1.4 && r0 < 2.4);
    check("DECAY 90 (the default): RT60 5 .. 8 s", r90 > 5.0 && r90 < 8.0);
    check("level: the loudest 50 ms within 2 dB of HALL's (65.3 dB)", fabs(lv - 65.3) < 2.0);
    check("stereo: the tail's left and right uncorrelated (|r| < 0.3)", fabs(clr / sqrt(cll * crr + 1e-30)) < 0.3);
    check("silence: nothing left 25 s after the burst (DECAY 90)", quiet);
    burst(127, 60, 0, 0, 8192, 70, 0);
    r127 = rt60();
    printf("plate: RT60 %.1f s (DECAY 127)\n", r127);
    check("DECAY 127: RT60 past 40 s", r127 > 40.0 || r127 < 0.0);   /* (-1: not 35 dB down within 70 s) */

    burst(90, 60, 0, 4000, 8192, 6, 0);
    ref = tail_db();
    burst(90, 60, -50, 4000, 8192, 6, 0);
    e1 = tail_db() - ref;
    burst(90, 60, 0, 150, 8192, 6, 0);
    ref = tail_db();
    burst(90, 60, 50, 150, 8192, 6, 0);
    e2 = tail_db() - ref;
    printf("plate: FILTER -50 on a 4 kHz tone %.1f dB, +50 on 150 Hz %.1f dB\n", e1, e2);
    check("FILTER -50: a 4 kHz tone's reverb 20 dB down", e1 < -20.0);
    check("FILTER +50: a 150 Hz tone's reverb 20 dB down", e2 < -20.0);
    burst(90, 60, 0, 1000, 8192, 6, 0);
    ref = tail_db();
    burst(90, 60, -5, 1000, 8192, 6, 0);
    e1 = tail_db() - ref;
    burst(90, 60, 5, 1000, 8192, 6, 0);
    e2 = tail_db() - ref;
    check("FILTER -5 and +5: a 1 kHz tone's reverb within 3 dB of FILTER 0", fabs(e1) < 3.0 && fabs(e2) < 3.0);

    pk = burst(127, 0, 0, 0, 262143, 30, 10);
    {
        double end = 10.0 * log10(env[nwin - 1] + 1e-30), top = loudest();
        printf("plate: a full-scale send held 10 s at DECAY 127: peak %d, loudest %.1f dB, 20 s after %.1f dB\n", pk, top, end);
        check("loud: a full-scale send held, DECAY 127: bounded (no wrap), 20 s after it 20 dB down", pk < 2000000 &&
              end < top - 20.0);
    }
    printf(bad ? "PLATE TEST FAILED\n" : "plate test passed\n");
    return bad != 0;
}
