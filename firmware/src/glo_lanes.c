/* (branch effects, SILLAGE_GLO_LANES) GLO: a DRUM track's 8 lanes muted from the GLO map, design/EFFECTS.md.
 *
 * Held in GLO, a DRUM track's black key (its MUTE) turns the 8 white keys around it into its lanes' mutes: the 4 on its
 * left lanes 1..4 (BD SD CP CH), the 4 on its right lanes 5..8 (OH TM RS CB), clamped at the keyboard's ends. A tap of
 * one toggles that lane (eng_drum.c drum_mute, as EDIT's black keys do). Every DRUM track alike; the whole track's
 * SOLO (its white neighbour, the black key not held) and MUTE (a tap of the black key) as before.
 *
 * The black key's hold: a melodic track is cut from the press, as before. A DRUM track plays on while its lanes are
 * picked: it is cut only once held past MENU's HOLD with no lane key pressed (as PERFORM's hold); a lane key ends the
 * cut, and the key's let-go then toggles nothing. Included by ui_layer.c after mk (its black keys' state). */

static uint8_t gl_used;                                 /* a lane key pressed while this track's black key is held */

static int gl_defer(uint32_t t) { return SILLAGE_GLO_LANES && t < NTRK && drum_track(&trk[t]); }

/* the DRUM track whose black key is held in GLO now (the latest pressed of several), else NTRK */
static uint32_t gl_track(void)
{
    uint32_t t, best = NTRK;
    for (t = 0; t < NTRK; t++)
        if (((mk.dn >> t) & 1u) && mk.l[t] == LAYER_GLO && gl_defer(t) && (best == NTRK || mk.t0[t] - mk.t0[best] < 0x80000000u))
            best = t;
    return best;
}

/* the white place of track t's first lane: 3 whites left of the white just left of its black key */
static uint32_t gl_first(uint32_t t)
{
    uint32_t k, w;
    for (k = 1; k < 27u; k++)
        if (key_black(k) && key_place(k) == t)
            break;
    w = key_place(k - 1u);
    return w < 3u ? 0u : w - 3u > 8u ? 8u : w - 3u;     /* (16 whites: the 8 lanes fit) */
}

/* key k's lane for track t, else NLANE */
static uint32_t gl_lane(uint32_t t, uint32_t k)
{
    uint32_t p = key_place(k), f = gl_first(t);
    return !key_black(k) && p >= f && p < f + NLANE ? p - f : NLANE;
}

/* layer_key, GLO: a white key while a DRUM track's black key is held. 1: taken (a lane toggled or out of range) */
static int gl_key(uint32_t k)
{
    uint32_t t = gl_track(), l;
    if (t >= NTRK || key_black(k))
        return 0;
    l = gl_lane(t, k);
    if (l >= NLANE)
        return 1;                                       /* (the other whites do nothing meanwhile) */
    drum_mute[t] ^= (uint8_t)(1u << l);
    gl_used |= (uint8_t)(1u << t);
    mk.cut &= (uint8_t)~(1u << t);                     /* (hearing the lanes) */
    ui_say(drum_lane_name(&trk[t], l), (drum_mute[t] >> l) & 1u ? " MUTED" : " ON");
    ui.force = 1;
    return 1;
}

/* layer_leds, GLO, white key k while a DRUM track's black key is held: a lane sounding lit, a muted one breathes */
static void gl_led(uint32_t k, uint32_t *on, uint32_t *can)
{
    uint32_t t = gl_track(), l = gl_lane(t, k);
    *can = l < NLANE;
    *on = l < NLANE && !((drum_mute[t] >> l) & 1u);
}

/* the GLO map's signature: which track's lanes and their mutes */
static uint32_t gl_sig(void)
{
    uint32_t t = gl_track();
    return t < NTRK ? (t + 1u) * 40503u + drum_mute[t] * 2654435761u : 0u;
}

/* the GLO map while a DRUM track's black key is held: its lanes in the keys' order, each its name and key, a muted
 * one dim. 1: drawn */
static int gl_map(void)
{
    uint32_t t = gl_track(), f, i;
    char note[4], title[32];
    if (t >= NTRK)
        return 0;
    f = gl_first(t);
    title[0] = 'T';
    title[1] = (char)('1' + t);
    str_cpy(title + 2, " DRUM LANES   TAP: MUTE / ON", sizeof title - 2);
    cv_text_in(4, 2, 232, &AF_S, title, T_TRK(t), cv_bg);
    for (i = 0; i < NLANE; i++) {
        int32_t x = 6 + 29 * (int32_t)i;
        uint32_t m = (drum_mute[t] >> i) & 1u;
        uint16_t ink, fill = lc_box(x, 22, 25, 36, lc_fill(m ? LS_DIM : LS_HELD, &ink));
        cv_text_in(x, 26, 25, &AF_S, drum_lane_abbr(&trk[t], i), ink, fill);
        glo_note(note, f + i, 0);
        cv_text_in(x, 42, 25, &AF_S, note, ink, fill);
    }
    return 1;
}
