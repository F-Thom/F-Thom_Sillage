/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) Built with SILLAGE_CS2X (core.h) only. GLOBAL's CS2X (KNOB 4) turns it on for a project: OFF, no CS2X page
 * shows and nothing is sent (a standalone project); ON, the pages show and their SysEx goes out, everything at once
 * when it turns ON and when a project with it ON loads.
 *
 * The Yamaha CS2x's effects in Performance mode, from Sillage, over MIDI OUT (USB; through a USB-MIDI host interface
 * to the CS2x's MIDI IN). Only what the CS2x takes in Performance mode, as tested on the hardware (2026-12): its
 * native Current Performance Common, F0 43 1n 63 60 00 pp dd dd F7 (Model 63, device n = 0):
 *   - FX > CS2X FX: the Reverb, Chorus and Variation TYPEs (pp 40, 42, 44; MSB LSB, the Data List's Effect Type List);
 *   - FX > CS2X VARI 1, 2: the Variation's Parameters 1..5 and 10 (pp 46, 48, 4A, 4C, 4E and 50; two bytes, MSB LSB,
 *     7 bits each: the delays' 14), what each one is depending on the type (cs2x_xg.h CSV_FAM).
 * Performance mode ignores the XG effect data (Model 4C: the Reverb's and Chorus's parameters, the Variation's 6..9
 * and 11..16, its routing), so none of it is offered or sent. Each block (CSX_BLK) is its TYPE, then its cards.
 * TYPE "--" sends nothing (the CS2x keeps the Performance's own); NO FX the type only. A Variation TYPE turned loads
 * the FM-1's defaults for its parameters, then the type and every parameter it has go out. A project loaded sends
 * it all likewise.
 *
 * The messages wait in a mask per block (cs2x_due: bit 0 the type, bit i the block's i-th card) and leave from the main
 * loop (cs2x_poll, ui_input), one at a time while the MIDI OUT ring keeps room for the notes (CSX_ROOM); nothing
 * leaves, and nothing is dropped, while no host has configured the USB. A knob turned fast sends its latest value
 * only; TYPE waits until its knob rests (CSX_SETTLE_MS), so turning through the types does not reset the CS2x's effect
 * at each one. */

#if SILLAGE_CS2X
#define CSX_DEV 0u                                     /* SysEx device number 1 (n = 0), the CS2x's default */
#define CSX_ROOM 48u                                   /* ring slots kept free for the notes and the clock */
#define CSX_SETTLE_MS 150u                             /* TYPE leaves once its knob has rested this long */

typedef struct {
    uint8_t g_type, g_last;                            /* its globals: the TYPE, then its cards up to g_last */
    uint8_t perf;                                      /* its type at 60 00 perf */
    uint8_t ntypes;                                    /* its TYPE's values ("--", NO FX, the CS2x's) */
    const uint16_t *ml;                                /* .. each one's MSB << 8 | LSB */
} cs2x_block_t;
static const cs2x_block_t CSX_BLK[] = {
    {G_CSR_TYPE, G_CSR_TYPE, 0x40, CSR_TYPES, CSR_TYPE_ML},          /* Reverb: the type only */
    {G_CSC_TYPE, G_CSC_TYPE, 0x42, CSC_TYPES, CSC_TYPE_ML},          /* Chorus: the type only */
    {G_CSV_TYPE, G_CSV_P10, 0x44, CSV_TYPES, CSV_TYPE_ML},           /* Variation: Parameters 1..5, 10 */
};
#define CSX_VARI 2u
#define CSX_NBLK (sizeof CSX_BLK / sizeof CSX_BLK[0])
static uint32_t cs2x_due[CSX_NBLK];
static uint32_t cs2x_type_ms[CSX_NBLK];                /* when its TYPE last turned */
static uint32_t cs2x_sent;                             /* (diagnostics, the emulator's log) messages sent */

/* the block global g is in (its TYPE or a card), CSX_NBLK for none */
static uint32_t cs2x_block(uint32_t g)
{
    uint32_t b;
    for (b = 0; b < CSX_NBLK; b++)
        if (g >= CSX_BLK[b].g_type && g <= CSX_BLK[b].g_last)
            return b;
    return CSX_NBLK;
}

/* the block's every message: its type and all its cards */
static uint32_t cs2x_mask(uint32_t b) { return (2u << (CSX_BLK[b].g_last - CSX_BLK[b].g_type)) - 1u; }

/* where card g of block b goes with type t: its address at 60 00 (a Variation Parameter's); 0 when that type lacks
 * it */
static uint32_t cs2x_out(uint32_t b, int32_t t, uint32_t g)
{
    uint32_t n;
    if (b != CSX_VARI || g < G_CSV_P1 || g > G_CSV_P10)
        return 0;
    n = CSV_NUM(g);
    return csv_kind(t, n) ? (n == 10u ? 0x50u : 0x46u + 2u * (n - 1u)) : 0u;
}

/* a value the chosen type does not have: its card is grey with "--" (ui_draw.c card_dead) and its knob does nothing
 * (ui_input.c edit_param) */
static int cs2x_dead(uint32_t g)
{
    uint32_t b = cs2x_block(g);
    return b < CSX_NBLK && g != CSX_BLK[b].g_type && !cs2x_out(b, song.g[CSX_BLK[b].g_type], g);
}

/* a SysEx message m (n bytes, F0 .. F7) into the MIDI OUT ring as USB-MIDI packets (CIN 4 start / continue, 5..7 the
 * end with 1..3 bytes); 0 and nothing queued when the ring has no room for all of it and the notes' reserve */
static int cs2x_sysex(const uint8_t *m, uint32_t n)
{
    uint32_t need = (n + 2u) / 3u, i, ok = 1;
    fm1_irq_off();
    if (MQO - (mo_w - mo_r) < need + CSX_ROOM) {
        fm1_irq_on();
        return 0;
    }
    for (i = 0; i < n && ok; i += 3u) {
        uint32_t left = n - i, cin = left > 3u ? 4u : 4u + left;
        uint32_t pkt = cin | (uint32_t)m[i] << 8;
        if (left > 1u)
            pkt |= (uint32_t)m[i + 1u] << 16;
        if (left > 2u)
            pkt |= (uint32_t)m[i + 2u] << 24;
        ok = mo_put(pkt, mo.now);
    }
    fm1_irq_on();
    return ok;
}

/* the native Current Performance Common's pp: two data bytes, MSB LSB (a type's, or a 14-bit value's 7 + 7 bits) */
static int cs2x_nat(uint32_t pp, uint32_t msb, uint32_t lsb)
{
    uint8_t m[10] = {0xF0, 0x43, (uint8_t)(0x10u | CSX_DEV), 0x63, 0x60, 0x00, (uint8_t)pp,
                     (uint8_t)(msb & 0x7Fu), (uint8_t)(lsb & 0x7Fu), 0xF7};
    return cs2x_sysex(m, 10u);
}

/* a Variation delay's knob (F_XG_D14, 0.1 .. 1486.0 ms; ui_input.c edit_param): 1 ms a detent (0.1 ms below 10 ms),
 * a fast turn up to 32 of them whatever MENU > KNOB ACCEL says (its timing as ui_input.c accel's: ui.enc_t; 100 /
 * ms per detent -> 25 ms x4, 10 ms x10, 3 ms or less x32), so a sweep of the whole range is a few quick turns. The
 * data to add to v */
static int32_t cs2x_d14_turn(uint32_t role, int32_t s, int32_t v)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if (!s)
        return 0;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;
    if (!st || ((st >> 24) & 1u) != up || i >= 40u)
        i = 127u;                                      /* a new turn, or reversed: one step a detent */
    else if (pi < 40u) {
        m = 100u / (i > pi ? i : pi ? pi : 1u);
        m = m < 1u ? 1u : m > 32u ? 32u : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m * (v >= 100 ? 10 : 1);
}

/* everything again (a project loaded, CS2X turned ON) */
static void cs2x_all(void)
{
    uint32_t b;
    for (b = 0; b < CSX_NBLK; b++)
        cs2x_due[b] = cs2x_mask(b);
}

/* a global turned (ui_input.c edit_param): vp is song.g's. GLOBAL's CS2X, or a card of a block */
static void cs2x_knob(const int16_t *vp)
{
    uint32_t g = (uint32_t)(vp - song.g), b;
    if (vp < song.g || g >= G_COUNT)
        return;
    if (g == G_CS2X) {                                 /* ON: the CS2x takes the project's settings; OFF: nothing more */
        if (song.g[G_CS2X])
            cs2x_all();
        else
            for (b = 0; b < CSX_NBLK; b++)
                cs2x_due[b] = 0;
        return;
    }
    b = cs2x_block(g);
    if (b >= CSX_NBLK)
        return;
    if (g == CSX_BLK[b].g_type) {                      /* a type: it, then all its parameters */
        if (b == CSX_VARI) {                           /* (the Variation's: the new type's defaults) */
            uint32_t k;
            for (k = G_CSV_P1; k <= G_CSV_P10; k++)
                song.g[k] = csv_desc_of(song.g[G_CSV_TYPE], CSV_NUM(k))->def;
        }
        cs2x_due[b] = cs2x_mask(b);
        cs2x_type_ms[b] = fm1_ms;
    } else
        cs2x_due[b] |= 1u << (g - CSX_BLK[b].g_type);
}

/* the main loop's (ui_input): the due messages, as the ring has room */
static void cs2x_poll(void)
{
    uint32_t b, i;
    if (!usb.config)
        return;
    for (b = 0; b < CSX_NBLK; b++) {
        const cs2x_block_t *k = &CSX_BLK[b];
        int32_t t = song.g[k->g_type];
        if (!cs2x_due[b])
            continue;
        if (!song.g[G_CS2X] || t <= 0 || t >= (int32_t)k->ntypes) {
            cs2x_due[b] = 0;                           /* CS2X OFF (a standalone project), or "--": the CS2x's own */
            continue;
        }
        if (cs2x_due[b] & 1u) {
            if (fm1_ms - cs2x_type_ms[b] < CSX_SETTLE_MS)
                continue;                              /* (the type still turning: the parameters wait for it too) */
            if (!cs2x_nat(k->perf, k->ml[t] >> 8, k->ml[t]))
                return;
            cs2x_due[b] &= ~1u;
            cs2x_sent++;
        }
        for (i = 1; cs2x_due[b] && i <= (uint32_t)(k->g_last - k->g_type); i++) {
            uint32_t g = k->g_type + i, pp;
            if (!(cs2x_due[b] & (1u << i)))
                continue;
            pp = t > 1 ? cs2x_out(b, t, g) : 0u;       /* (NO FX: no parameters) */
            if (pp) {
                const param_desc_t *d = csv_desc_of(t, CSV_NUM(g));
                int32_t v = clamp(song.g[g], d->min, d->max);
                if (!cs2x_nat(pp, (uint32_t)v >> 7, (uint32_t)v))
                    return;
                cs2x_sent++;
            }
            cs2x_due[b] &= ~(1u << i);
        }
    }
}
#endif /* SILLAGE_CS2X */
