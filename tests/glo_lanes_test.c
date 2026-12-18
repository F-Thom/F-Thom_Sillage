/* (branch effects) GLO: a DRUM track's black key held, the 8 white keys around it mute its lanes (glo_lanes.c,
 * design/EFFECTS.md). ui_test.c's harness (its keys, buttons, LEDs), its own checks: ui_test.c's main is not run. */
#define UI_TEST_NO_MAIN
#include "ui_test.c"

int main(void)
{
    uint32_t a, b2, mo;
    int ok, bad = 0;
    ui_power_on();
    usb.config = 1; mo = mo_w; MIDI_BYTE = NO_KEYS | MO_CLOCK_OFF;
    {   /* (branch effects) T4 (DRUM): its black key held, the whites G3..G4 around it its lanes' mutes */
        uint32_t hold = HOLD_MS[settings_hold % 4u];
        ok = drum_track(&trk[3]) && gl_first(3) == 1u && gl_first(5) == 4u;   /* (C#4: G3..C4 | D4..G4; F#4: C4..C5) */
        lay_combo(B_GLO, black(3));
        ok &= !trk_cut(3) && gl_track() == 3u;                        /* (not cut at the press: lanes heard) */
        key_down(white(1)); frame(); key_up(white(1)); frame();
        key_down(white(8)); frame(); key_up(white(8)); frame();
        ok &= drum_mute[3] == 0x81u && perf_solo == 0u;               /* BD and CB muted, no SOLO, no TAP */
        {
            uint32_t t0 = fm1_ms;
            a = leds_at(0); b2 = leds_at(250);
            fm1_ms = t0;
        }
        ok &= ((a ^ b2) >> white(1)) & 1u && ((a & b2) >> white(2)) & 1u && !(((a | b2) >> white(9)) & 1u);
        key_up(black(3)); frame();
        ok &= !trk[3].p[P_MUTE] && !trk_cut(3);                       /* (a lane key: the let-go toggles nothing) */
        bad += check("GLO + T4's black key held: G3..G4 mute its 8 lanes (BD, CB), the track not cut; LEDs: lane "
                     "sounding lit, muted breathes, A4 dark", ok);
        key_down(black(3)); frame(); key_up(black(3)); frame();
        ok = trk[3].p[P_MUTE] == 1;
        key_down(black(3)); frame(); key_up(black(3)); frame();
        ok &= !trk[3].p[P_MUTE];
        key_down(black(3)); frame();
        ok &= !trk_cut(3);
        frames(hold + 64u);
        ok &= !trk_cut(3) && !trk[3].p[P_MUTE];                       /* (a long press alone: no reaction) */
        key_up(black(3)); frame();
        ok &= !trk_cut(3) && !trk[3].p[P_MUTE];
        key_down(black(3)); frame();
        key_down(white(2)); frame(); key_up(white(2)); frame();
        ok &= !trk_cut(3) && drum_mute[3] == 0x83u;
        key_up(black(3)); frame();
        btn_up(B_GLO); frame();
        drum_mute[3] = 0;
        bad += check("  a tap: T4 MUTE as before; held past HOLD alone: no reaction (no cut, no MUTE)", ok && !trk_cut(3) &&
                     !trk[3].p[P_MUTE]);
    }
    {   /* a melodic track (T2) as before: cut from the press, a tap its MUTE */
        ui_power_on();                                  /* (GLO held past HOLD above: its map locked open) */
        lay_combo(B_GLO, black(1));
        ok = trk_cut(1) && gl_track() == NTRK;
        key_up(black(1)); frame();
        ok &= trk[1].p[P_MUTE] == 1;
        key_down(black(1)); frame(); key_up(black(1)); frame();
        btn_up(B_GLO); frame();
        bad += check("  T2 (melodic): cut from the press, a tap its MUTE, as before", ok && !trk[1].p[P_MUTE]);
    }
    printf("glo_lanes: %s\n", bad ? "FAIL" : "all passed");
    return bad != 0;
}
