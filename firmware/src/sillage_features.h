/* SPDX-License-Identifier: GPL-3.0-only */
/* The fork's feature switches (branch midi-expansion): one place to choose what is built in.
 * 1 = built in, 0 = left out. Each can also be set for one build without editing this file, by putting the same
 * name in the environment (e.g. SILLAGE_ENG_GRAIN=1 bash recompiler-fm1.sh): tools/build.py and web/emu/build.sh
 * pass it on as -D, and tools/sillage_features.py (the factory samples) reads it the same way.
 *
 * A sound whose engine is left out keeps its place in stored projects and user presets (the engine numbers never
 * move): it loads as a silent "-" sound, as SLICE does in upstream's FELUCCA_SLICE=0 builds.
 *
 * Included first by core.h, so the firmware, the emulator and the host tests all see the same choice. */
#pragma once

/* ---- factory samples (generated/felucca_samples.h, rewritten by tools/sillage_features.py) ---- */
#ifndef SILLAGE_PIANO
#define SILLAGE_PIANO 0          /* the factory PIANO (5 zones, 24.8 KB): SAMPLE's and GRAIN's factory sounds, SLICE's
                                  * PIANO source. Without it those play nothing ("PIANO" missing) */
#endif
#ifndef SILLAGE_STUDIO_KIT
#define SILLAGE_STUDIO_KIT 0     /* DRUM's sampled STUDIO kit (8 hits, 31.3 KB) and its preset STUDIO DRY.
                                  * (The preset STUDIO KIT is a synthesised kit: it stays) */
#endif

/* ---- engines (engines.c: the engine numbers stay, a left-out one is a silent placeholder) ---- */
#ifndef SILLAGE_ENG_SAMPLE
#define SILLAGE_ENG_SAMPLE SILLAGE_PIANO   /* SAMPLE: without the PIANO only user samples (USR1-3) are left to it.
                                            * The user-sample slots themselves stay (DRUM's USR kits use them) */
#endif
#ifndef SILLAGE_ENG_GRAIN
#define SILLAGE_ENG_GRAIN SILLAGE_PIANO    /* GRAIN: every factory GRAIN sound plays the PIANO */
#endif
#ifndef SILLAGE_ENG_VOICE
#define SILLAGE_ENG_VOICE 0      /* VOICE (eng_formant.c, the formant / vowel engine) */
#endif
#ifndef SILLAGE_ENG_DRUMX
#define SILLAGE_ENG_DRUMX 0      /* DRUM-X (eng_drumx.c) and its kits */
#endif
#ifndef FELUCCA_SLICE
#define FELUCCA_SLICE 0          /* SLICE (eng_slice.c, upstream's switch) and its BREAK and FUNK loops (22.4 KB) */
#endif

#ifndef SILLAGE_ENG_ACID
#define SILLAGE_ENG_ACID 1       /* (branch ACID) ACID (eng_acid.c): a TB-303 voice after Animatek's ATEK303, in the engine
                                  * slot of the retired NOISE (11: an old NOISE sound loads as ACID, not as SYNTH PLUCK);
                                  * SEQ TOOLS G4 on a melodic track: ACID, a new 303 line (acid_gen.c) */
#endif

#ifndef SILLAGE_GLO_LANES
#define SILLAGE_GLO_LANES 1      /* (branch effects) GLO: a DRUM track's black key held, the 8 white keys around it mute
                                  * its lanes (glo_lanes.c) */
#endif

#ifndef SILLAGE_REV_PLATE
#define SILLAGE_REV_PLATE 1      /* (branch effects) the reverb: DUB-1's Dattorro plate (rev_plate.c), long, in place of ROOM,
                                  * SPRING, HALL and STADIUM; GLO > REVERB: DECAY DAMP FILTER PRE-DELAY (FILTER: G_RTONE,
                                  * unused before: 0 flat, below a low-pass, above a high-pass) */
#endif

/* ---- MIDI ---- */
#ifndef SILLAGE_CHORD_MIDI
#define SILLAGE_CHORD_MIDI 1     /* chord keys (SCL > CHORD) on a MONO / LEGATO / UNISON track: the whole chord is played,
                                  * so MIDI OUT (and recording) get every note; the voice plays one of them by PRIORITY
                                  * (LOW: the root). 0: upstream's, the chord cut to its root before anything sees it */
#endif
#ifndef SILLAGE_USB_HOST
#define SILLAGE_USB_HOST 1       /* USB host: a class-compliant USB-MIDI device (through a powered hub) */
#endif

#ifndef SILLAGE_BLE
#define SILLAGE_BLE 1            /* Bluetooth MIDI (Optimist's own stack, via melodee): connect out to a BLE-MIDI adapter or
                                  * be found by a computer / phone; MENU > MIDI > BLUETOOTH */
#endif
#if BOARD_SMK37 && SILLAGE_BLE
#undef SILLAGE_BLE
#define SILLAGE_BLE 0                    /* (the SMK-37 Pro: no radio driver for it) */
#endif
#ifndef SILLAGE_BLE_DIAG
#define SILLAGE_BLE_DIAG 0       /* with SILLAGE_BLE: MENU > MIDI > BLUETOOTH shows MIDI counters once connected (N queued,
                                  * W sent, I received, M MIDI in) and LINK Gn during the MIDI service's discovery,
                                  * instead of the plain status. For hardware tests */
#endif

/* ---- the build's name ---- */
#ifndef SILLAGE_BUILD
#define SILLAGE_BUILD "local build"   /* tools/build.py: "branch commit" (a "+": with changes not committed); MENU > ABOUT */
#endif
