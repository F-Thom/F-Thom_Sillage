/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 F-Thom */
/* (branch ACID) SAVE > PROJECT's ACID DEMO: a new project (project_new: unnamed, on no slot until SAVE writes one),
 * 125 BPM; track 2 ACID (ACID CLASSIC) with a 64-step line (seed 42: always the same one), track 4 DRUM (its kit) with
 * 4 bars of house: the kick on every beat, snare and clap on 2 and 4, open hats off the beat, closed hats between,
 * a rim answer in bars 2 and 4, a snare fill to the top. Also the first power-on's music, once (main.c) */
#define ACID_DEMO_SEED 42u
static int acid_demo(void)                              /* 0 made, 1 PATTERNS FULL (nothing changed) */
{
    track_t *a = &trk[1], *d = &trk[3];
    uint32_t i;
    if (keep_all() == 1) {                              /* (as project_new: the tracks' patterns kept first; */
        ui_way("PATTERNS FULL", WAY_PATTERNS);          /* nothing changes when that fails) */
        return 1;
    }
    project_new();
    song.g[G_BPM] = 125;
    set_engine_of(a, ENGI_ACID);
    apply_preset_to(a, 0);
    a->p[P_SLEN] = 64;
    (void)acid_line(a, 64, ACID_DEMO_SEED);
    if (d->eng_req != ENGI_DRUM) {
        set_engine_of(d, ENGI_DRUM);
        apply_preset_to(d, 0);
    }
    d->p[P_SLEN] = 64;
    for (i = 0; i < 64u; i++) {
        uint32_t b = i % 16u, bar = i / 16u;
        step_clear(&d->step[i]);
        if (b % 4u == 0u)
            grid_hit(d, i, DV_KICK, 1);
        if (b == 4u || b == 12u) {
            grid_hit(d, i, DV_CLAP, 1);
            grid_hit(d, i, DV_SNARE, 1);
        }
        if (b % 4u == 2u) {
            grid_hit(d, i, DV_HATO, 1);
            grid_acc(d, i, DV_HATO, 1);
        } else
            grid_hit(d, i, DV_HATC, 1);
        if ((bar == 1u || bar == 3u) && (b == 7u || b == 15u))
            grid_hit(d, i, DV_RIM, 1);
        if (bar == 3u && b >= 13u) {
            grid_hit(d, i, DV_SNARE, 1);
            grid_acc(d, i, DV_SNARE, b == 15u);
        }
    }
    grid_acc(d, 0, DV_KICK, 1);
    str_cpy(proj_name, "ACID DEMO", sizeof proj_name);
    sel_set(1);                                         /* (on the ACID track) */
    ui_message("ACID DEMO");
    return 0;
}
