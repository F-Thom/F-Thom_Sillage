/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) Built with SILLAGE_CS2X (core.h) only. GLOBAL's CS2X (KNOB 4) turns it on for a project: OFF, no CS2X page
 * shows and nothing is sent (a standalone project); ON, the pages show and their SysEx goes out, everything at once
 * when it turns ON and when a project with it ON loads.
 *
 * The Yamaha CS2x's system effects, from Sillage, over MIDI OUT (USB; through a USB-MIDI host interface to the CS2x's
 * MIDI IN). Each one is a block (CSX_BLK): its globals (its TYPE, then one per card) and its XG addresses.
 *   - FX > CS2X REVERB 1..4: the Reverb. A card is Reverb Parameter k (G_CSR_Pk), the same for every type; 6..9 only
 *     WHITE ROOM .. BASEMENT have.
 *   - FX > CS2X CHORUS 1..5: the Chorus. A card is a setting (LFO FREQ, FEEDBACK ..: G_CSC_*); which Chorus Parameter
 *     carries it depends on the type's family (cs2x_xg.h CSC_PARAM): FEEDBACK is 3 on a CHORUS, 4 on the PHASER.
 *
 * What goes out (cs2x_xg.h, the CS2x Data List):
 *   - XG Parameter Change, F0 43 1n 4C 02 01 aa dd.. F7 (Model 4C, device n = 0): a block's Type at 02 01 lo (MSB LSB),
 *     its Parameter 1..10 at lo + 02..0B, 11..16 at lo + 10..15 (lo: Reverb 00, Chorus 20). Multi Play mode: the
 *     CS2x takes all of them.
 *   - The CS2x's native Current Performance effect type, F0 43 1n 4B 60 00 pp MSB LSB F7 (Model 4B; pp: Reverb 40,
 *     Chorus 42): Performance mode ignores XG effect data ("Multi Effect Data (ignored in Performance Mode)") and has
 *     no effect parameters, so there only the TYPE changes.
 * TYPE "--" sends nothing (the CS2x keeps its own); NO FX the type only. A changed TYPE sends the type, then every
 * parameter it has: the CS2x resets a type's parameters to its own defaults when the type changes, the FM-1's values
 * follow it. A project loaded sends it all likewise.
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
    uint8_t lo;                                        /* XG: its Type at 02 01 lo */
    uint8_t perf;                                      /* native: its Current Performance type at 60 00 perf */
    uint8_t ntypes;                                    /* its TYPE's values ("--", NO FX, the CS2x's) */
    const uint16_t *ml;                                /* .. each one's MSB << 8 | LSB */
} cs2x_block_t;
static const cs2x_block_t CSX_BLK[] = {
    {G_CSR_TYPE, G_CSR_P15, 0x00, 0x40, CSR_TYPES, CSR_TYPE_ML},     /* Reverb */
    {G_CSC_TYPE, G_CSC_RDLY, 0x20, 0x42, CSC_TYPES, CSC_TYPE_ML},    /* Chorus */
};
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

/* the XG Parameter number (1..16) card g of block b is with type t, 0 when that type lacks it. "--" and NO FX count
 * as their block's plainest types (a Reverb's HALL, a Chorus's CHORUS): their cards stay live, to set beforehand */
static uint32_t cs2x_num(uint32_t b, int32_t t, uint32_t g)
{
    if (b == 0u) {
        uint32_t k = g - G_CSR_TYPE;                   /* (Reverb: card k is Parameter k) */
        return k >= 6u && k <= 9u && !csr_room(t) ? 0u : k;
    }
    return CSC_PARAM[g - G_CSC_LFOF][csc_family(t)];
}

/* a value the chosen type does not have: its card is grey with "--" (ui_draw.c card_dead) and its knob does nothing
 * (ui_input.c edit_param) */
static int cs2x_dead(uint32_t g)
{
    uint32_t b = cs2x_block(g);
    return b < CSX_NBLK && g != CSX_BLK[b].g_type && !cs2x_num(b, song.g[CSX_BLK[b].g_type], g);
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

/* XG Parameter Change in the Effect 1 block (02 01 lo): one data byte, or a type's two */
static int cs2x_xg(uint32_t lo, const uint8_t *d, uint32_t nd)
{
    uint8_t m[10] = {0xF0, 0x43, (uint8_t)(0x10u | CSX_DEV), 0x4C, 0x02, 0x01, (uint8_t)lo};
    uint32_t i;
    for (i = 0; i < nd; i++)
        m[7u + i] = d[i] & 0x7Fu;
    m[7u + nd] = 0xF7;
    return cs2x_sysex(m, 8u + nd);
}

/* block b's type t now: the XG one, then the native Performance one */
static int cs2x_type(uint32_t b, uint32_t t)
{
    uint16_t ml = CSX_BLK[b].ml[t];
    uint8_t d[2] = {(uint8_t)(ml >> 8), (uint8_t)ml};
    uint8_t m[10] = {0xF0, 0x43, (uint8_t)(0x10u | CSX_DEV), 0x4B, 0x60, 0x00, CSX_BLK[b].perf, d[0], d[1], 0xF7};
    if (!cs2x_xg(CSX_BLK[b].lo, d, 2u))
        return 0;
    (void)cs2x_sysex(m, 10u);                          /* (best effort: Multi Play mode ignores it) */
    return 1;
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
            if (!cs2x_type(b, (uint32_t)t))
                return;
            cs2x_due[b] &= ~1u;
            cs2x_sent++;
        }
        for (i = 1; cs2x_due[b] && i <= (uint32_t)(k->g_last - k->g_type); i++) {
            uint32_t g = k->g_type + i, n;
            uint8_t d;
            if (!(cs2x_due[b] & (1u << i)))
                continue;
            n = t > 1 ? cs2x_num(b, t, g) : 0u;        /* (NO FX: no parameters) */
            if (n) {
                d = (uint8_t)clamp(song.g[g], GP[g].min, GP[g].max);
                if (!cs2x_xg(k->lo + (n <= 10u ? n + 1u : n + 5u), &d, 1u))
                    return;
                cs2x_sent++;
            }
            cs2x_due[b] &= ~(1u << i);
        }
    }
}
#endif /* SILLAGE_CS2X */
