# Effects branch: a shorter delay, DUB-1's plate reverb, the drum lanes' mutes in GLO

Branch `effects` (from main 3e720ae, 2026-12-18). The user's three requests:

1. GLO: a mute for each of the 8 lanes of a drum track, from the GLO map (first asked for the MIXER page and the
   first drum track only; the user's choice then: the GLO map, every drum track alike).
2. DELAY: its memory down from 128 KiB to 80 KiB; at its longest it was longer than needed.
3. REVERB: DUB-1's long reverb in place of ROOM / SPRING / HALL / STADIUM, with a filter: mostly a low-pass, a
   high-pass too.

## DELAY: 80 KiB

`fx.c` `DLY_LEN` 65,536 → 40,960 samples (int16). MONO: 0.93 s at 44.1 kHz (was 1.49 s); STEREO and PING: two lines
of 20,480 at 22.05 kHz, 0.93 s each. A TIME longer than the line clamps at slow tempos, as before: a 1/4 fits from
65 BPM (was 40). 40,960 isn't a power of 2, so the index wraps by a compare (`dly_wrap`) instead of a mask; a MODE
change starts the new layout's lines from 0 (`dly_clear`). The tests' reference copies (`stdelay_test.c`,
`reverb_test.c`) wrap the same way. Saves 48 KiB of the pool.

## REVERB: the plate (`SILLAGE_REV_PLATE`, `firmware/src/rev_plate.c`)

**What it is.** Dattorro's plate ("Effect Design, Part 1", JAES 1997), as DUB-1 plays it (fm1-dub
`firmware/src/dsp/amb.c`, from Charles Vestal's FoMni / AMB-1, GPL-3.0-only like Sillage). Four input diffusers, then
a figure-eight tank of two halves (a modulated allpass, a delay, a damping low-pass, an allpass, a delay, each half
feeding the other), stereo out from seven taps a side. At half the rate (22.05 kHz), as DUB-1 and HALL.

**The page** (GLO > REVERB, one page; REVERB 2 is gone; FX > REVERB GLOBAL shows the send, DECAY, DAMP, FILTER):

| Knob | Parameter | What it does |
|---|---|---|
| DECAY | `G_RSIZE` (SIZE before) | The tank's gain 0.50 .. 0.985: RT60 1.8 s (0), 3.9 s (64), 6.6 s (90, default), 13 s (110), ~1 min (127) |
| DAMP | `G_RDAMP` (DECAY before) | The tank's low-passes: bright (0) .. dark (127); 60 (default) is DUB-1's |
| FILTER | `G_RTONE` (stored, never read before) | 0 flat; below 0 a low-pass closing to 200 Hz; above 0 a high-pass opening to 3 kHz (12 dB/oct) |
| PRE-DELAY | `G_RPRE` | 0 .. 23 ms, as before |

The FILTER is on the plate's outputs, not its input, so a sweep also changes the tail that is already ringing.
The page's picture says PLATE (PLATE LP, PLATE HP when the filter is on) and draws the tail by DECAY.

**Old projects.** Their TYPE (`G_RTYPE`) is kept but no longer read: every project plays the plate. Their SIZE and
DECAY values now mean DECAY and DAMP; `G_RTONE` was 0 in every project (never on a page), so the FILTER starts flat.
No storage format changed.

**Fixed point.** Sillage has no float. The lines are int32 with 8 bits below an int16 step (`PL_SH`): in int16 lines
a long tail's last 30 dB were a handful of steps and the rounding ate them (19 s at the decay where DUB-1 rings 63 s).
Products go through 64 bits. The allpasses round to the nearest; the decay gain rounds to the nearest while the
signal is loud and towards zero once it is quiet (`pl_g`), so a tail ends in exact silence; the low-passes keep their
remainders (no offset). The send enters at HALL's level (`PL_IN`); measured, a full-scale send held at DECAY 127
reaches the lines' clamp, so no more level fits. The output gain (`PL_OUT`) makes a burst's loudest 50 ms as loud as
HALL's.

**Checked against DUB-1's float plate** (built from amb.c in a scratch harness, not kept): RT60 1.8 / 3.9 / 64 s
against 1.7 / 3.9 / 63 s at decay 0.50 / 0.75 / 0.985; stereo uncorrelated (r 0.01) as DUB-1's.

**Cost.** On the host 21 ns a sample (24 with the FILTER on), against HALL 15.6 and SPRING 21.4.

**Memory.** The plate: 67 KiB of pool. ROOM / SPRING / HALL's buffers (12 KiB) are not built with the switch on.
With the delay's 48 KiB back: pool 321,520 B of 360,448 (main: 316,140), image 544,908 B, fixed RAM −80 B.

**What else changed for it.** `tests/regress.c` renders 18 s of tail after the voices are free with the plate (3 s
before): at the default DECAY the tail and then the master DC blocker need it. `tests/reverb_test.c` (the old
models) builds with `SILLAGE_REV_PLATE=0`. `tests/mod_test.c` clears the reverb with `rev_clear()`.
`tests/plate_test.c`: RT60 by DECAY, silence, level, stereo, FILTER, a full-scale send.

**Switch off** (`SILLAGE_REV_PLATE 0`): the four models, their pages and labels as before.

## GLO: a DRUM track's lanes (`SILLAGE_GLO_LANES`, `firmware/src/glo_lanes.c`)

Hold GLO, then hold a DRUM track's black key (its MUTE: C#4 for T4, F#4 for T6). The 8 white keys around it become
its lanes, in the grid's order: the 4 on its left lanes 1..4 (BD SD CP CH), the 4 on its right lanes 5..8 (OH TM RS
CB). T4: G3 A3 B3 C4 | D4 E4 F4 G4; T6: C4 D4 E4 F4 | G4 A4 B4 C5 (a track whose key is near the keyboard's end: the
8 whites nearest it). A tap of a lane key toggles that lane's mute (the same `drum_mute` as EDIT's black keys: kept
with the sound, cleared by a sound load). The map shows the lanes in the keys' order, each its name and key, a muted
one dim; the LEDs: a lane sounding lit, a muted one breathes.

The rest of GLO is unchanged: a tap of the black key mutes the whole track, its white neighbour SOLOs the whole
track (the black key not held). One difference for DRUM tracks: a held black key cut the track from the press;
now a DRUM track's black key held never cuts it, however long (the user's, after trying a cut past HOLD: a long
press must do nothing but open the lanes). After a lane key, letting go of the black key toggles nothing. Melodic tracks as before.

Hooks in `ui_layer.c`: `mute_keys` (the deferred cut, no toggle after a lane key), `layer_key` (the white keys),
`layer_leds`, `layer_glo` (the map) and the map's signature. Test: `tests/glo_lanes_test.c`, on `ui_test.c`'s harness
(`UI_TEST_NO_MAIN`). `ui_test.c` itself got the two sources the firmware builds since ACID / chain_simple
(`acid_demo.c`, `chain_simple.c`) and `audio_peak_us`; it then builds, but crashes partway as on main before this
branch (not looked into). `tests/ui_render.c` does not build on main either (`host_slot_make` missing).
