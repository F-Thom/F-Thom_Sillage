/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 F-Thom */
/* (branch ACID) Host test of SILLAGE_ENG_ACID: design/ACID.md.
 *   generator  acid_gen.c's acid_line: the same seed the same line (golden hashes: a change of the generator shows
 *              here); the notes in the track's SCALE from its ROOT (CHR: the minor pentatonic), from C1 up; a TIE only
 *              after a note or a tie, its note; nothing written past LEN; over 300 lines the shares of notes, ties,
 *              accents and slides in their ranges.
 *   engine     the ACID DEMO line through the sequencer, mixer and effects: its level, no clipping, silent after STOP.
 *   filter     ACID CLASSIC held, 0.1 .. 0.5 s: CUTOFF 0 (12 Hz at C2, the key tracking's floor) 30 dB under its own
 *              CUTOFF on C2, C4, C5, RESO and ENV MOD at its values; with the key tracking the resonance as strong on
 *              every note (RESO 127 against 0, ENV MOD 0, C2..C5 at each semitone: a spread under 4 dB, the 303's own
 *              was 11..18); no DC under a held note with the filter shut (the output notch's remainder: its floor
 *              made a slow -500 .. -950 there, under every note).
 *   demo       acid_demo.c: the project (BPM, engines, preset, LEGATO, LEN, the drum lanes), its save to a slot and
 *              load back; the settings' mark (acid_demo_seen) through a save and load, 0 in an older record.
 * The sound against ATEK303's own float voice was checked during the port (design/ACID.md, "How it was checked"),
 * not here: that needs FM1-Animatek's sources.
 * Build (as tests/run_tests.sh builds the others; needs build/gen from one firmware build):
 *   cc -O1 -w -DSILLAGE_BLE=0 -Ibuild/gen -Ifirmware/src -Itests -o build/host/acid_test tests/acid_test.c -lm
 * The set-up below is tests/backup_test.c's: hostsim, the UI, storage, projects and the pattern bank on a RAM flash. */
static unsigned char host_samples[3][0x14000];
#define SMP_USER_XIP(k) host_samples[k]
#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define FELUCCA_FLASH 1
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
static void panel_setup(void) {}

static uint8_t nor[0x100000], flash_ok = 1;
static int erase_error;
static uint32_t erases;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { if (erase_error) return -8; memset(nor + off, 0xFF, 4096); erases++; return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { memcpy(nor + off, src, n); return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "../firmware/src/bank.c"                 /* (Skiff: the pattern bank, objects 16..31) */

enum { ED_BACKUP_LIST = 65, ED_BACKUP_GET, ED_BACKUP_PUT };
static uint8_t rep[4096];
static uint32_t rep_n;
static void ed_b(uint32_t v) { if (rep_n < sizeof rep) rep[rep_n++] = (uint8_t)(v & 127u); }
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j;
        na--;
        uint32_t k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static uint8_t ed_smp_buf[512] __attribute__((aligned(4)));
static void fm1_wdt_feed(void) {}
static int ed_flash_stop(void) { return transport_busy(); }
#include "../firmware/src/editor_backup.c"
#include "../firmware/src/chain_simple.c"         /* (felucca.c's, which ui.c calls) */
#include "../firmware/src/acid_gen.c"
#include "../firmware/src/acid_demo.c"

/* ACID CLASSIC on track 1, CUTOFF cut, RESO res (-1: the preset's), ENV MOD em (-1: the preset's), DRIFT off, no sends:
 * note held, the voices' sum 0.1 .. 0.5 s: its power in dB, its mean in *mean */
static double acid_held(int cut, int res, int em, int note, double *mean)
{
    static int32_t b[CTL];
    double sq = 0, sum = 0;
    uint32_t i, k, n = 0;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_preset(&trk[0], ENGI_ACID, 0);
    memset(acid_of(&trk[0]), 0, sizeof(acid_part_t));   /* (from rest: no tail of the note before) */
    trk[0].p[P_E1] = (int16_t)cut;
    if (res >= 0)
        trk[0].p[P_E2] = (int16_t)res;
    if (em >= 0)
        trk[0].p[P_E3] = (int16_t)em;
    trk[0].p[P_E7] = 0;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk_note_on(&trk[0], (uint32_t)note, 100);
    for (i = 0; i < FS / 2u; i += CTL) {
        memset(b, 0, sizeof b);
        track_render(&trk[0], b, CTL);
        for (k = 0; i >= FS / 10u && k < CTL; k++, n++) {
            sq += (double)b[k] * b[k];
            sum += b[k];
        }
    }
    if (mean)
        *mean = sum / n;
    return 10.0 * log10(sq / n + 1e-9);
}

static int check(const char *what, int ok)
{
    printf("acid: %-80s %s\n", what, ok ? "ok" : "FAIL");
    return !ok;
}
/* the lines of seeds 1, 2 and 42 (ACID DEMO's) on a CHR track from C, as acid_gen.c makes them (ACID_GOLDEN=1 prints
 * them: a change of the generator on purpose, then these again) */
#define GOLD_1 0xf5a781b1u
#define GOLD_2 0xa5d79afcu
#define GOLD_42 0xabee6ca0u
static void reset(void)                              /* (as backup_test.c: a blank unit) */
{
    memset(nor, 0xFF, sizeof nor);
    memset(&song, 0, sizeof song);
    sel_set(0);
    memset(trk, 0, sizeof trk);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(&settings, 0, sizeof settings);
    memset(&ui, 0, sizeof ui);
    panel = PANEL_DEFAULT;
    settings_init();
    host_tracks_init();
    fm1_ms = 0;
    transport_req = 0;
    bank_boot();
    lists_clear();
}
static uint32_t steps_hash(const track_t *t, uint32_t n)   /* FNV-1a over what acid_line writes */
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++) {
        const step_t *s = &t->step[i];
        uint8_t b[4] = {s->time, s->n, s->time == ST_REST ? 0u : s->note[0], s->flags};   /* (a rest keeps its old note) */
        for (uint32_t k = 0; k < 4u; k++)
            h = (h ^ b[k]) * 16777619u;
    }
    return h;
}
static int in_scale(const track_t *t, uint32_t note, uint32_t mask)
{
    return (mask >> ((note - (uint32_t)t->p[P_ROOT] % 12u + 120u) % 12u)) & 1u;
}
/* a line's rules: scale, range, ties, LEN */
static int line_ok(track_t *t, uint32_t len, uint32_t mask)
{
    uint32_t i, last = 0;
    int ok = 1;
    for (i = 0; i < len; i++) {
        const step_t *s = &t->step[i];
        if (s->time == ST_NOTE) {
            ok &= s->n == 1 && in_scale(t, s->note[0], mask) && s->note[0] >= 24u && s->note[0] <= 96u && s->vel == 96;
            last = s->note[0];
        } else if (s->time == ST_TIE) {
            ok &= i > 0 && t->step[i - 1].time != ST_REST && s->note[0] == last && !s->flags;
        } else
            ok &= s->time == ST_REST && !s->n && !s->flags;
    }
    for (; i < NSTEP; i++)                           /* (past LEN: as the test left it) */
        ok &= t->step[i].note[0] == 99u;
    return ok;
}
static void fill_99(track_t *t)
{
    for (uint32_t i = 0; i < NSTEP; i++) {
        step_clear(&t->step[i]);
        t->step[i].note[0] = 99;
    }
}

int main(void)
{
    static const uint32_t PENT = 1u | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 10;
    int bad = 0, ok;
    uint32_t i, seed;
    track_t *t;

    /* ---- the generator ---- */
    reset();
    t = &trk[1];
    set_engine_of(t, ENGI_ACID);
    t->engine = t->eng_req;
    fill_99(t);
    acid_line(t, 64, 1);
    {
        uint32_t h1 = steps_hash(t, 64);
        acid_line(t, 64, 2);
        uint32_t h2 = steps_hash(t, 64);
        acid_line(t, 64, ACID_DEMO_SEED);
        uint32_t h42 = steps_hash(t, 64);
        if (getenv("ACID_GOLDEN"))
            printf("acid: golden %#x %#x %#x\n", h1, h2, h42);
        bad += check("the same seed, the same line (seeds 1, 2, 42 as recorded: a generator change shows here)",
                     h1 == GOLD_1 && h2 == GOLD_2 && h42 == GOLD_42);
    }
    t->p[P_SCALE] = 0;                               /* CHR: the minor pentatonic */
    t->p[P_ROOT] = 0;
    for (seed = 1, ok = 1; seed <= 100u; seed++) {
        fill_99(t);
        acid_line(t, 64, seed);
        ok &= line_ok(t, 64, PENT);
    }
    bad += check("CHR: 100 lines in C minor pentatonic, C1..C7, ties after a note with its note, velocity 96", ok);
    t->p[P_SCALE] = 3;                               /* DOR from F */
    t->p[P_ROOT] = 5;
    for (seed = 1, ok = 1; seed <= 100u; seed++) {
        fill_99(t);
        acid_line(t, 37, seed);
        ok &= line_ok(t, 37, scale_mask(t));
    }
    bad += check("DORIAN from F, LEN 37: 100 lines in the scale, nothing written past LEN", ok);
    {
        uint32_t notes = 0, ties = 0, acc = 0, sl = 0, all = 0;
        t->p[P_SCALE] = 0;
        t->p[P_ROOT] = 0;
        for (seed = 1; seed <= 300u; seed++) {
            acid_line(t, 64, seed * 2654435761u);
            for (i = 0; i < 64u; i++, all++) {
                const step_t *s = &t->step[i];
                notes += s->time == ST_NOTE;
                ties += s->time == ST_TIE;
                acc += s->time == ST_NOTE && (s->flags & SF_ACCENT);
                sl += s->time == ST_NOTE && (s->flags & SF_SLIDE);
            }
        }
        printf("acid: 300 lines: notes %u%%, ties %u%%; of the notes accents %u%%, slides %u%%\n", notes * 100 / all,
               ties * 100 / all, acc * 100 / notes, sl * 100 / notes);
        bad += check("shares over 300 lines: notes 70..90 %, ties 3..15 %, accents 25..50 %, slides 8..25 % of the notes",
                     notes * 100 >= all * 70 && notes * 100 <= all * 90 && ties * 100 >= all * 3 && ties * 100 <= all * 15 &&
                     acc * 100 >= notes * 25 && acc * 100 <= notes * 50 && sl * 100 >= notes * 8 && sl * 100 <= notes * 25);
    }

    /* ---- the demo project ---- */
    reset();
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 96, 0, 0};   /* (music before it) */
    ok = acid_demo() == 0;
    for (i = 0; i < NTRK; i++)                       /* (the engine switches the audio ISR makes) */
        trk[i].engine = trk[i].eng_req;
    {
        const track_t *a = &trk[1], *d = &trk[3];
        uint32_t kicks = 0, snares = 0;
        for (i = 0; i < 64u; i++) {
            kicks += (d->step[i].hit >> DV_KICK) & 1u;
            snares += (d->step[i].hit >> DV_SNARE) & 1u;
        }
        bad += check("ACID DEMO: 125 BPM, no slot, named, track 1 emptied, track 2 selected",
                     ok && song.g[G_BPM] == 125 && proj_cur == PROJ_NO_SLOT && !strcmp(proj_name, "ACID DEMO") &&
                     seq_is_empty(&trk[0]) && trk_index(TSEL) == 1u);
        bad += check("ACID DEMO: track 2 ACID, ACID CLASSIC, LEGATO, LEN 64, the seed-42 line",
                     a->engine == ENGI_ACID && a->preset == 0 && a->p[P_VOICE] == V_LEGATO && a->p[P_SLEN] == 64 &&
                     steps_hash(a, 64) == GOLD_42);
        bad += check("ACID DEMO: track 4 DRUM, LEN 64, 16 kicks, 8 + 3 snares (the backbeat, the fill)",
                     d->engine == ENGI_DRUM && d->p[P_SLEN] == 64 && kicks == 16u && snares == 11u);
    }
    {                                                /* its sound: 4 bars through the sequencer, the mix and the effects */
        uint32_t frames = (uint32_t)((uint64_t)FS * 60u * 16u / 125u), f, peak = 0, tail = 0;
        uint64_t sq = 0;
        transport_req = 1;
        for (f = 0; f < frames; f += CTL) {
            int32_t o[2 * CTL];
            mix_block(o, CTL);
            for (int k = 0; k < 2 * CTL; k++) {
                uint32_t v = (uint32_t)(o[k] < 0 ? -o[k] : o[k]);
                peak = v > peak ? v : peak;
                sq += (uint64_t)((int64_t)o[k] * o[k]);
            }
        }
        transport_req = 2;
        for (f = 0; f < 2u * FS; f += CTL) {         /* STOP, then 2 s: the tails out */
            int32_t o[2 * CTL];
            mix_block(o, CTL);
            for (int k = 0; f >= FS + FS / 2u && k < 2 * CTL; k++) {
                uint32_t v = (uint32_t)(o[k] < 0 ? -o[k] : o[k]);
                tail = v > tail ? v : tail;
            }
        }
        {
            double rms = sqrt((double)sq / (2.0 * frames)) / 32768.0, db = 20.0 * log10(rms + 1e-9);
            printf("acid: the demo: RMS %.1f dBFS, peak %u, after STOP %u\n", db, peak, tail);
            bad += check("the demo's sound: RMS -24..-12 dBFS, no clipping (peak under 32000), under -60 dBFS 1.5 s after STOP",
                         db > -24.0 && db < -12.0 && peak < 32000u && tail < 33u);
        }
        transport_req = 0;
    }
    {
        uint32_t h = steps_hash(&trk[1], 64);
        ok = project_save(1) == 0;
        project_new();
        for (i = 0; i < NTRK; i++)
            trk[i].engine = trk[i].eng_req;
        ok &= seq_is_empty(&trk[1]);
        project_load(1);
        for (i = 0; i < NTRK; i++)
            trk[i].engine = trk[i].eng_req;
        bad += check("ACID DEMO saved to slot 2 and loaded back: name, engines, LEN, the same line and beat",
                     ok && !strcmp(proj_name, "ACID DEMO") && trk[1].engine == ENGI_ACID && trk[3].engine == ENGI_DRUM &&
                     trk[1].p[P_SLEN] == 64 && trk[3].p[P_SLEN] == 64 && steps_hash(&trk[1], 64) == h &&
                     trk[3].step[0].hit == (1u << DV_KICK | 1u << DV_HATC));
    }

    /* ---- the first power-on's mark ---- */
    {
        static sks_t s, t2;
        int rc;
        acid_demo_seen = ACID_DEMO_SEEN;
        settings_export(&s);
        t2 = s;
        acid_demo_seen = 0;
        rc = settings_import(&t2, sizeof t2);
        ok = rc == 1 && acid_demo_seen == ACID_DEMO_SEEN;
        memset(s.room, 0, sizeof s.room);            /* an older record: room[0] 0 */
        t2 = s;
        acid_demo_seen = 0x55;
        rc = settings_import(&t2, sizeof t2);
        bad += check("the first power-on's mark: kept through a settings save and load; 0 in an older record",
                     ok && rc == 1 && acid_demo_seen == 0);
    }

    /* ---- the filter: CUTOFF's floor, the key tracking, no DC ---- */
    {
        static const int notes[3] = {36, 60, 72};
        double fade = 1e9, lo = 1e9, hi = -1e9, dc = 0, m;
        int k, note, cut = ACID_PRESETS[0].e[1];
        for (k = 0; k < 3; k++) {
            double d = acid_held(cut, -1, -1, notes[k], 0) - acid_held(0, -1, -1, notes[k], 0);
            fade = d < fade ? d : fade;
            acid_held(0, 0, 0, notes[k], &m);        /* (the filter shut: what is left is the DC) */
            dc = fabs(m) > dc ? fabs(m) : dc;
        }
        for (note = 36; note <= 72; note++) {
            double d = acid_held(cut, 127, 0, note, 0) - acid_held(cut, 0, 0, note, 0);
            lo = d < lo ? d : lo;
            hi = d > hi ? d : hi;
        }
        printf("acid: CUTOFF 0 at least %.1f dB under ACID CLASSIC's; the resonance's spread C2..C5 %.1f dB; "
               "the largest mean %.1f\n", fade, hi - lo, dc);
        bad += check("CUTOFF 0 fades out: 30 dB under ACID CLASSIC's CUTOFF on C2, C4, C5", fade > 30.0);
        bad += check("the key tracking: RESO as strong on every note C2..C5 (spread under 4 dB)", hi - lo < 4.0);
        bad += check("no DC under a held note, the filter shut (mean under 60: the notch's floor made -500 .. -950)", dc < 60.0);
    }
    printf(bad ? "ACID TEST FAILED\n" : "acid test passed\n");
    return bad != 0;
}
