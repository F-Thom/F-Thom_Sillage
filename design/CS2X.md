# Sillage × Yamaha CS2x: design notes

Branch `cs2x` of the F-Thom/F-Thom_Sillage fork. This document sets out what the CS2x support is meant to become, what has been
validated on the hardware, and the decisions taken so far. It is the reference for every later step: update it when a decision
changes or a test gives an answer.

Last updated: 2026-12-14.

## 1. Goal

Use the FM-1 running Sillage as the sequencer and sound controller of a Yamaha CS2x (1998 control synthesizer), next to Sillage's
own sounds:

- the CS2x plays some of Sillage's tracks (drums and synths) over MIDI, with their sound set up from the FM-1;
- Sillage's own engines keep playing the other tracks;
- everything is saved with the project and sent to the CS2x when the project loads.

The CS2x is used in **Performance mode only**. Its Multi (XG) mode is set aside because the XG sounds are much weaker than the
Performance banks' sounds.

## 2. References

All in `~/Synth_Docu/CS2X_References` (outside the repository):

| File | What it is |
|---|---|
| `Yamaha CS2x Data List.txt` | The Data List as text (voice lists, effect lists, MIDI data format). Grep this, not the PDF. |
| `Yamaha CS2x Manual.txt` | The Owner's Manual as text. |
| `yamaha_cs2x_datalist.pdf`, `yamaha_cs2x_manual.pdf` | The originals. |
| `cs2x_constats_materiel_*.txt` | The hardware test log (French), the source of section 3. |
| `cs2x_control_en.html` | The test editor (v10b). Its `buildPanel()` holds every command confirmed on the CS2x; its `D.voices` is the sound list. |

## 3. What the CS2x does in Performance mode (validated on the hardware)

### 3.1 Structure

- **Part 1** is the Performance: 1 to 4 layers, on the Performance's receive channel (channel 1 here).
- **Parts 5–16** are 12 extra single-voice parts, on channels 5–16 by default. Parts 2–4 don't exist in this mode; their slots
  are the layers. Each part's receive channel can be changed in Utility mode or by XG part SysEx (`08 pp 04`).
- 64 notes of polyphony, shared by everything.
- **Channel 5 is tied to channel 1**: channel 1's effect settings also act on channel 5. In practice channel 5 behaves almost
  like a 5th layer of the Performance. The documents don't explain it. A clue: CC17 is the CS2x's Knob 4 (ASSIGN 1), whose
  target is set per Performance, and CC16/CC17 only acted on channels 1 and 5 in the tests. **Treat channel 5 as unusable for an
  independent part** unless a test shows otherwise.

### 3.2 Sounds

- **The sound list is the 116 entries of the editor's `D.voices`**: 92 single-layer voices plus 24 drum kits. Each one is
  self-sufficient, unlike multi-layer Performances.
- They come from the Data List's *Voices for Performances* banks PRE00–PRE20 (Bank MSB 63, Bank LSB = PRE number, Program
  Change = program − 1). PRE13–16 hold layers A–D of Performance Bank 1 and PRE17–20 layers A–D of Bank 2 (program = Performance
  number). PRE12 holds the drum kits.
- Checked against the Data List with a script: the 92 are exactly the layer-A voices that have no layer B, and nothing is
  missing.
- Of the 256 preset Performances, 35 have a single layer.

### 3.3 Commands that work on parts 5–16

Rule for the firmware, as for the editor: **CC first, then RPN, then NRPN, then SysEx**, with duplicates dropped.

| Kind | Validated |
|---|---|
| CC | 1 mod wheel, 5 portamento time, 7 volume, 10 pan, 11 expression, 71 resonance, 72 release, 73 attack, 74 cutoff, 75 decay, 84 portamento note, 64–67 pedals, 120/121/123, 126/127 mono/poly; pitch bend |
| CC, not working | 76–78 (vibrato): use NRPN. CC16/CC17 only act on channels 1 and 5. |
| RPN | 00 01 fine tune, 00 02 transpose. 00 00 bend range: only audible while bending; to retest. |
| NRPN | 01 08/09/0A vibrato rate/depth/delay (the part's LFO), 01 24 HPF, 01 30/31/34/35 EQ low/high gain and frequency |
| XG part SysEx `F0 43 10 4C 08 pp aa dd F7` | 0C/0D velocity sensitivity, 0F/10 note limits, 6D/6E velocity limits, 1D–1F mod wheel → pitch/filter/amp, 20–22 mod wheel → LFO pitch/filter/amp depth, 23 bend → pitch, 69–6C pitch EG, 04 receive channel, 06 same-note mode, 07 part mode, 33/35/37 receive switches |
| Not working in Performance mode | XG part SysEx 0B volume, 0E pan, 11 dry, 12–14 sends: use CC 7, 10, 91, 93 |

### 3.4 Drums (to test)

The CS2x's drum NRPNs address **one note of the kit** (MSB + note number): 14 cutoff, 15 resonance, 16 attack, 17 decay, 18/19
pitch coarse/fine, 1A level, 1C pan, 1D/1E/1F reverb/chorus/variation send, 24 HPF, 30–35 EQ. If they work on parts 5–16, every
element of a kit gets its own sound settings even when the whole kit is on one channel. **Status: untested**; to be tested with a
new version of the editor. This is a key test for the drum design (section 5.1).

### 3.5 Effects

- **Native SysEx, model 63**: `F0 43 10 63 60 00 pp MSB LSB F7`. Validated: Reverb type (40), Chorus type (42), Variation type
  (44), Variation parameters 1–5 (46, 48, 4A, 4C, 4E) and 10 (50). Untested: 54 Chorus → Reverb, 55/56 Variation → Reverb/Chorus,
  09 common volume, 60–68 mod wheel, foot controller, bend and portamento settings.
- **Not available in Performance mode**: Reverb and Chorus parameters, Variation parameters 6–9 and 11–16, Variation routing.
  Performance mode ignores XG effect SysEx (model 4C, `02 01 xx`).
- **The Variation is an insertion effect on the Performance's layers only.** It cannot be applied to parts 5–16 (manual p.71).
  Parts 5–16 get Reverb and Chorus through their sends (CC 91, 93).
- **Warning**: Variation type "Effect Off" (00 00) **mutes** every layer whose Variation Send is on, which is all of them by
  default (manual p.44). Use THRU (40 00) to bypass the Variation.

### 3.6 Mode and timing

- Switch to Performance mode: `F0 43 10 63 50 00 06 03 F7`, then wait about 800 ms.
- Leave about 25 ms between two SysEx messages.
- Native layer settings (`60 0L xx`, L = 1–4) give full access to the Performance's layers: LFO, filter EG, pitch EG, sustain.
  This is the Performance's own scope (channel 1), not the parts'.

## 4. Sillage features this builds on

Sillage already has **EXT MIDI tracks** (MENU > MIDI, a track's channel set to EXT). Such a track has no internal voice. It
sends its notes on its channel (`seq.c` `mo_note`), and its automation and parameter locks go out as CCs (`seq.c` `mo_motion`,
`midi_control.c` `MIDI_CC_MAP`: CC 1, 5, 7, 10, 71, 72, 73, 74, 75, 91, 93, 94). That map is almost exactly the CS2x's working
CC set.

So everything that works at note level carries over to CS2x tracks: the sequencer, scales, chords, follow, Evolve, takes, live
pattern launch, chains, song mode and mute.

## 5. Decisions

### 5.1 Drums

- **First version: one kit on one MIDI channel** (the "simple kit"). This is the easiest to build, with the fewest pages and
  options.
- **Later, if ROM and RAM allow: a kit spread over up to 8 channels**, as many as Sillage's kit lanes. Each element then gets
  its own CS2x kit and its own settings (effect sends, tone, envelope, filter): it's only MIDI commands, so it is "almost free"
  on the FM-1's side. Using 8 of the 12 parts is fine: Sillage tracks plus about 3 CS2x synths is already a lot for the FM-1.
- If the drum NRPNs work (3.4), the single-channel kit already gets per-element settings. Only "a different kit for each
  element" needs several channels.
- **Step after that**: save kits in the firmware so they can be reused across projects, and offer as many kit presets as the
  CS2x has kits.

### 5.2 Synths

- The sound list is the 116 entries as they are (3.2).
- The sequencer stays exactly as in Sillage.
- The sound pages stay **as close to Sillage as possible**: same pages where possible, with parameters replaced, pages removed
  or pages added where the CS2x differs.
- **Modulation**: Sillage's LFOs, envelopes and mod matrix act on its internal engines and are not sent over MIDI. CS2x tracks
  use the CS2x's own modulation instead (vibrato via NRPN, mod-wheel routing via XG part SysEx). When more modulation is
  needed, use a Sillage voice, not the CS2x.

### 5.3 Effects

- Fewer pages than the first attempt, because the CS2x offers fewer settings in Performance mode.
- **No Variation at all in the first iteration**, neither its type nor its parameters (decided 2026-12-14). The Variation
  only affects the Performance (channel 1), not the parts the FM-1 plays, and it is controlled from the CS2x's own buttons. It
  is a nice-to-have, to be added later if there is enough ROM and RAM. (The current `cs2x` code still has the Variation type
  and the CS2X VARI pages from step 1; see section 8.)
- Sillage's audio effects only act on the FM-1's own sound: per-track FX (insert, drive, slicer, duck, EQ, delay send), the
  global reverb, delay and chorus, the master, the PERFORM layer and throws. Some could be imitated on the CS2x with MIDI
  commands in parallel, but probably not all of them.

### 5.4 Performance and arpeggiator

The CS2x's arpeggiator is not driven from the firmware. The Performance is played on the CS2x itself, with its own settings and
arpeggiator.

### 5.5 Loading a project

When a project loads, the FM-1 sends the whole CS2x setup once: Performance mode, each part's sound and all its settings, at the
pace the CS2x needs. It takes the time it takes.

### 5.6 MIDI bandwidth

Keep as much bandwidth as possible for the notes:

- **MIDI clock** to the CS2x is optional, not required.
- **Parameter locks over MIDI** must be used carefully. A CC is cheap; an NRPN is 5 messages; SysEx is heavier still. Which
  parameters may be locked per step will be decided later.

### 5.7 Saving

Projects store each CS2x track's sound and settings. User presets ("save sound") and the saved kits (5.1) need a CS2x version.
All of this costs flash, RAM and project-format space, so it is part of the budget below.

## 6. Hardware connections (to come)

**Bluetooth MIDI and USB host** must be added. Today the link is the FM-1's USB MIDI through a USB-MIDI host interface to the
CS2x's MIDI IN. Both features will cost a lot of ROM and RAM; see section 7.

## 7. Memory budget

The FM-1 build with CS2X on doesn't fit yet. After step 1 it is **8.6 KB of code (XIP) and 12 bytes of RAM over**. Stock
Sillage 3.9.1 leaves only 84 bytes of RAM free. Bluetooth MIDI and USB host will need much more. The plan, in order:

1. **ROM: compress fixed content that is rarely used**, such as texts and graphics. Measure first which items are worth it.
2. **Remove Sillage sounds and engines that the CS2x makes unnecessary**, e.g. the piano sample, and **cut most of Sillage's
   drum kits** (the user doesn't like most of them). Sillage already has build switches of this kind (`FELUCCA_SLICE`,
   `FELUCCA_FM4`, `FELUCCA_CPU2`); new ones can follow the same pattern.
3. Build CS2x tracks on the existing EXT tracks rather than adding parallel code.
4. Keep CS2x pages and tables lean. For example, the Variation parameter tables (`cs2x_xg.h`) go if the Variation page goes.

Build and size check: `JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK bash recompiler-fm1.sh` (plain
`./build.sh` lacks `SILLAGE_SAMPLE_RATE=13230`). `SILLAGE_CS2X=0` builds stock Sillage.

## 8. Status

| Step | State |
|---|---|
| Rebase on Sillage 3.9.1 | Done 2026-12-14 |
| Step 1: native model-63 SysEx only; XG effect pages removed. Pages: CS2X FX (3 types), CS2X VARI 1–2 (Variation 1–5, 10) | Done 2026-12-14, commit `e436cb4` |
| Remove the Variation type and the CS2X VARI pages from the code (5.3) | To do. This also removes the known issue that the Variation list's NO FX mutes the Performance's layers (3.5), and frees the Variation tables. |
| Drum per-note NRPN test (3.4) | To do, with a new editor version |
| Make the CS2X build fit (7) | To do |
| CS2x drum track (5.1), synth tracks (5.2), saving (5.7), project load (5.5) | To design |
| Bluetooth MIDI, USB host (6) | To design |

Tests: `EMU_CFLAGS=-DSILLAGE_LOCAL_TEST sh web/emu/build.sh`, then `node web/emu/cs2x_test.mjs build/emu/felucca.wasm`.
