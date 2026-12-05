/* SPDX-License-Identifier: GPL-3.0-only
 * (CS2X) Built with SILLAGE_CS2X (core.h) only. GLOBAL's CS2X (KNOB 4) turns it on for a project: OFF, no CS2X page
 * shows and nothing is sent (a standalone project); ON, the pages show and their SysEx goes out, everything at once
 * when it turns ON and when a project with it ON loads.
 *
 * FX > CS2X REVERB 1..4: the Yamaha CS2x's system Reverb, from Sillage, over MIDI OUT (USB; through a USB-MIDI
 * host interface to the CS2x's MIDI IN).
 *
 * What goes out (cs2x_xg.h, the CS2x Data List):
 *   - XG Parameter Change, F0 43 1n 4C 02 01 aa dd.. F7 (Model 4C, device n = 0): Reverb Type at 02 01 00 (MSB LSB),
 *     Reverb Parameter 1..10 at 02 01 02..0B, 11..15 at 02 01 10..14. Multi Play mode: the CS2x takes all of them.
 *   - The CS2x's native Current Performance Reverb Type, F0 43 1n 4B 60 00 40 MSB LSB F7 (Model 4B): Performance mode
 *     ignores XG effect data ("Multi Effect Data (ignored in Performance Mode)") and has no reverb parameters, so there
 *     only the TYPE changes.
 * TYPE "--" sends nothing (no CS2x here, or the CS2x keeps its own). A changed TYPE sends the type, then every parameter
 * it has: the CS2x resets a type's parameters to its own defaults when the type changes, the FM-1's values follow it.
 * A project loaded sends it all likewise.
 *
 * The messages wait in a mask (cs2x_due: bit 0 the type, bit k Parameter k) and leave from the main loop (cs2x_poll,
 * ui_input), one at a time while the MIDI OUT ring keeps room for the notes (CSX_ROOM); nothing leaves, and nothing is
 * dropped, while no host has configured the USB. A knob turned fast sends its latest value only; TYPE waits until its
 * knob rests (CSX_SETTLE_MS), so turning through the types does not reset the CS2x's reverb at each one. */

#if SILLAGE_CS2X
#define CSX_DEV 0u                                     /* SysEx device number 1 (n = 0), the CS2x's default */
#define CSX_ROOM 48u                                   /* ring slots kept free for the notes and the clock */
#define CSX_ALL 0xFFFEu                                /* Parameters 1..15 */
#define CSX_ROOMP 0x03C0u                              /* .. 6..9: WHITE ROOM .. BASEMENT's only */

#define CSX_SETTLE_MS 150u                             /* TYPE leaves once its knob has rested this long */
static uint16_t cs2x_due;
static uint32_t cs2x_type_ms;                          /* when TYPE last turned */
static uint32_t cs2x_sent;                             /* (diagnostics, the emulator's log) messages sent */

/* a SysEx message b (n bytes, F0 .. F7) into the MIDI OUT ring as USB-MIDI packets (CIN 4 start / continue, 5..7 the
 * end with 1..3 bytes); 0 and nothing queued when the ring has no room for all of it and the notes' reserve */
static int cs2x_sysex(const uint8_t *b, uint32_t n)
{
    uint32_t need = (n + 2u) / 3u, i, ok = 1;
    fm1_irq_off();
    if (MQO - (mo_w - mo_r) < need + CSX_ROOM) {
        fm1_irq_on();
        return 0;
    }
    for (i = 0; i < n && ok; i += 3u) {
        uint32_t left = n - i, cin = left > 3u ? 4u : 4u + left;
        uint32_t pkt = cin | (uint32_t)b[i] << 8;
        if (left > 1u)
            pkt |= (uint32_t)b[i + 1u] << 16;
        if (left > 2u)
            pkt |= (uint32_t)b[i + 2u] << 24;
        ok = mo_put(pkt, mo.now);
    }
    fm1_irq_on();
    return ok;
}

/* XG Parameter Change of the Reverb block (02 01 lo): one data byte, or the type's two */
static int cs2x_xg(uint32_t lo, const uint8_t *d, uint32_t nd)
{
    uint8_t m[10] = {0xF0, 0x43, (uint8_t)(0x10u | CSX_DEV), 0x4C, 0x02, 0x01, (uint8_t)lo};
    uint32_t i;
    for (i = 0; i < nd; i++)
        m[7u + i] = d[i] & 0x7Fu;
    m[7u + nd] = 0xF7;
    return cs2x_sysex(m, 8u + nd);
}

/* the type now: the XG Reverb Type, then the native Performance one */
static int cs2x_type(uint32_t type)
{
    uint16_t ml = CSR_TYPE_ML[type];
    uint8_t d[2] = {(uint8_t)(ml >> 8), (uint8_t)ml};
    static const uint8_t perf_hdr[7] = {0xF0, 0x43, 0x10u | CSX_DEV, 0x4B, 0x60, 0x00, 0x40};
    uint8_t m[10];
    if (!cs2x_xg(0x00, d, 2u))
        return 0;
    memcpy(m, perf_hdr, sizeof perf_hdr);
    m[7] = d[0];
    m[8] = d[1];
    m[9] = 0xF7;
    (void)cs2x_sysex(m, 10u);                          /* (best effort: Multi Play mode ignores it) */
    return 1;
}

/* Reverb Parameter k (1..15): its address, 02 01 02..0B then 10..14 */
static uint32_t cs2x_addr(uint32_t k) { return k <= 10u ? k + 1u : k + 5u; }

/* the parameters type has (all 15 but 6..9 outside WHITE ROOM .. BASEMENT; none for NO FX or "--") */
static uint16_t cs2x_has(int32_t type)
{
    if (type <= CSR_NOFX || type >= (int32_t)CSR_TYPES)
        return 0;
    return csr_room(type) ? CSX_ALL : CSX_ALL & ~CSX_ROOMP;
}

/* everything again (a project loaded, the type changed, CS2X turned ON) */
static void cs2x_all(void) { cs2x_due = 1u | CSX_ALL; }

/* a CS2X REVERB value the chosen type does not have: Parameters 6..9 (WIDTH .. WALL) outside WHITE ROOM .. BASEMENT.
 * Its card is grey with "--" (ui_draw.c card_dead) and its knob does nothing (ui_input.c edit_param) */
static int cs2x_dead(uint32_t g)
{
    return g >= G_CSR_P6 && g <= G_CSR_P9 && !csr_room(song.g[G_CSR_TYPE]);
}

/* a value of FX > CS2X REVERB turned (ui_input.c edit_param): vp is song.g's */
static void cs2x_knob(const int16_t *vp)
{
    uint32_t g = (uint32_t)(vp - song.g);
    if (vp < song.g || g < G_CS2X || g > G_CSR_P15)
        return;
    if (g == G_CS2X) {                                 /* ON: the CS2x takes the project's settings; OFF: nothing more */
        if (song.g[G_CS2X])
            cs2x_all();
        else
            cs2x_due = 0;
        return;
    }
    if (g == G_CSR_TYPE) {
        cs2x_all();
        cs2x_type_ms = fm1_ms;
    }
    else
        cs2x_due |= (uint16_t)(1u << (g - G_CSR_TYPE));
}

/* the main loop's (ui_input): the due messages, as the ring has room */
static void cs2x_poll(void)
{
    int32_t type = song.g[G_CSR_TYPE];
    uint32_t k;
    if (!cs2x_due || !usb.config)
        return;
    if (!song.g[G_CS2X]) {
        cs2x_due = 0;                                  /* (CS2X OFF: a standalone project, the CS2x left alone) */
        return;
    }
    if (type <= CSR_NONE || type >= (int32_t)CSR_TYPES) {
        cs2x_due = 0;                                  /* "--": the CS2x keeps its own */
        return;
    }
    if (cs2x_due & 1u) {
        if (fm1_ms - cs2x_type_ms < CSX_SETTLE_MS)
            return;                                    /* (the type still turning: the parameters wait for it too) */
        if (!cs2x_type((uint32_t)type))
            return;
        cs2x_due &= (uint16_t)~1u;
        cs2x_sent++;
    }
    cs2x_due &= cs2x_has(type);
    for (k = 1; k <= 15u && cs2x_due; k++) {
        uint8_t d;
        if (!(cs2x_due & (1u << k)))
            continue;
        d = (uint8_t)clamp(song.g[G_CSR_TYPE + k], GP[G_CSR_TYPE + k].min, GP[G_CSR_TYPE + k].max);
        if (!cs2x_xg(cs2x_addr(k), &d, 1u))
            return;
        cs2x_due &= (uint16_t)~(1u << k);
        cs2x_sent++;
    }
}
#endif /* SILLAGE_CS2X */
