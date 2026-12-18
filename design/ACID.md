# ACID: a 303 engine, an acid line generator and a demo project

Branch `ACID`, behind the switch `SILLAGE_ENG_ACID` (`firmware/src/sillage_features.h`). With it at 0
none of this is built and the firmware is main's (engine slot 11 goes back to retired NOISE).

The sound and the generator are ported from **ATEK303** by Javier (Animatek),
<https://github.com/animatek/FM1-Animatek> (`atek303/app/dsp/atek_voice.c`, `acid_pattern.c`),
GPL-3.0-or-later; its Open303 parts (Robin Schmidt) are MIT. Both fit Sillage's GPL-3.0. The ported files
say so in their headers.

## What the user sees

| Where | What |
|---|---|
| ENGINE list, after TRIO | **ACID**: a mono TB-303 voice. Page 303: WAVE, CUTOFF, RESO, ENV MOD (the 4 knobs); page MORE: DECAY, ACCENT, DRIVE, DRIFT. 16 presets (ATEK's 15 + ACID CLASSIC). |
| SEQ held + **G4**, melodic track | **ACID**: a new 303 line over steps 1..LEN (notes, ties, rests, accents, slides) in the track's SCALE and ROOT. UNDO takes it back. Any engine; on a DRUM track G4 stays the lane's CLR. |
| SAVE > PROJECT, KNOB 3's last choice | **ACID DEMO**: a new project, 125 BPM, track 2 ACID with a 64-step line, track 4 DRUM with 4 bars of house. Asks first over unsaved music, as NEW does. |
| The first power-on | ACID DEMO in place of the last session, once (ready to PLAY, not started). |

## Files

New files (all the feature's code):

| File | What |
|---|---|
| `firmware/src/eng_acid.c` | the engine: oscillator, diode ladder filter, envelopes, accent, slide, drift; its presets and `ENG_ACID` |
| `firmware/src/acid_tables.h` | its tables (tanh, filter coefficients per semitone, decays, wave recipes). Generated: do not edit |
| `tools/gen_acid_tables.py` | makes `acid_tables.h`: `python3 tools/gen_acid_tables.py > firmware/src/acid_tables.h` |
| `firmware/src/acid_gen.c` | the line generator, `acid_line(track, len, seed)` |
| `firmware/src/acid_demo.c` | the demo project, `acid_demo()` |
| `tests/acid_test.c` | the host test (below) |

Hooks in shared files, each marked `(branch ACID)` and behind the switch:

| File | Hook |
|---|---|
| `sillage_features.h` | the switch |
| `core.h` | `ENGI_ACID 11`; the engine count shown |
| `engines.c` | includes `eng_acid.c`; ACID's state in the per-track engine memory (`eng_mem_t`); slot 11; its place in the list |
| `fx.c` | `ENG_VCOST[11]`: its CPU cost, for the split between the two cores |
| `ui_tools.c`, `ui_layer.c` | G4's ACID: the action and its cell |
| `ui.c`, `ui_input.c`, `ui_draw.c`, `ui_blocks.c` | KNOB 3's ACID DEMO (`PK3_DEMO`) and its dialog (`CF_ACID_DEMO`) |
| `felucca.c` | includes `acid_demo.c` (after `project.c`, whose names it uses) |
| `main.c`, `settings_persist.c` | the first power-on's demo and the settings byte that remembers it |
| `tests/run_tests.sh` | runs `acid_test` |

## Choices worth knowing

**Engine number 11.** Engines are stored by number in projects and user sounds, and `NENGINES` (16) is also
the "user sound" mark in the favourites and the editor protocol, so a 17th engine can't simply be appended.
11 was NOISE's, retired in this fork. Consequence: a project or sound saved with NOISE loads as ACID.

**No floating point.** Sillage has none anywhere: the firmware is built without the FPU and its interrupts don't
save FPU registers. ATEK's voice is all float at 4x oversampling (~2,060 instructions a sample on the host).
The port is fixed point: signals Q24 (1.0 = 2^24), coefficients Q30, multiplies through 64 bits (one
instruction on the pi32v2). Filter coefficients are looked up per semitone and interpolated, once a control
block (32 samples), not every sample. The ladder runs at **2x** oversampling (`ACID_OS` in the generator
script; 1, 2 or 4). Result: ~550 host instructions a sample (FAT + DRIFT: 720), about 3–4 ANALOG voices.
No divide in the per-sample loop: on the pi32v2 even a signed `/ 2` is a hardware divide (use shifts).

**CUTOFF reaches below the 303, and follows the key** (2026-12-18, the user's request). The 303's own range,
313.8 .. 2394 Hz (Open303's mapping), is CUTOFF 64..127; 0..64 goes on down to 12 Hz, where the sound fades
out (32 to 55 dB under ACID CLASSIC's CUTOFF). Open303's envelope and ENV MOD formulas see the 303 knob at 0
below 64, so the 303 range plays as before; the presets' CUTOFF values were moved to the new scale (64 + x
63 / 127), within a quarter semitone. The cutoff then follows the played note at 100 %, from C2 (where the
generator writes): a 303 has no key tracking, so a fixed cutoff screams on one note and nearly vanishes on the
next one (measured, RESO 127 against 0 over C2..C5: an 11..18 dB spread; now ~2 dB). It is also why the floor
is 12 Hz and not the 40 Hz first asked for: with the tracking, CUTOFF 0 sits two octaves under every note
(12 Hz for C2, ~40 Hz around A3, 48 Hz for C4); 40 Hz at C2 left the sound 8 to 31 dB down, not gone. Below
313.8 Hz the feedback's 150 Hz high-pass follows the cutoff down (0.478 x), so the resonance keeps its strength
at the bottom. `ACID_KEYTRACK` (eng_acid.c, /256) is the amount; LFO / matrix FILTER moves the cutoff in the
303 range's knob steps. Upper notes of a line now come out brighter than on a 303.

**The output notch keeps its remainder.** ATEK's 7.5 Hz notch has its poles by DC: an error inside it comes out
x 874,000 there. The first port floored its sum, which built a DC of -0.044 of full scale under every note,
shaped by the amp into a slow subsonic thump (and the floor CUTOFF 0 couldn't go under). The remainder of each
sample's shift now goes into the next one (error feedback): the DC is gone.

**Slides and accents** use Sillage's own steps: `SF_SLIDE` plays legato into the next note (the presets set
VOICE LEGATO), `SF_ACCENT` is velocity 127 (ACID's accent is velocity above 110).

**G4 has two meanings.** SEQ TOOLS' places are white keys; place 8 (G4) is the drum lanes' CLR and was
unused on melodic tracks. `TL_ACID` names it in `ui_tools.c`; which tool runs depends on the track's kind.

**The generator** is ATEK303 SEQ's v5 in integers (probabilities Q24, its random streams in the same order),
with ATEK firmware's default knobs (DENSITY 1.0, RANGE 0.80, ACCENTS 0.51, SLIDES 0.44, TIE 0.4). Lines start
at C2 + ROOT on an ACID track, C3 + ROOT otherwise; CHR plays the minor pentatonic (ATEK's ACID scale); notes
below C1 go an octave up. A seed's line is close to, not bit for bit, ATEK's. Its 336-byte work buffer is
static (fixed RAM), as stack depth under the UI is not measured.

**The demo is built by code, not stored**: `acid_demo()` runs NEW (`project_new`), then sets the tracks; the
line is `acid_line` with seed 42, so it is the same every time. Projects hold no steps (the shared pattern
bank does), so a stored demo would have needed pattern bank records too.

**The first power-on's mark** is byte 0 of `room` in the settings record (`sks_t` in `settings_persist.c`).
`room` is a spare 32-byte area at the record's end (unrelated to the reverb's ROOM); Sillage already keeps its
track recording preferences in bytes 8..15 and extra MIDI channels from 16. The favourites row where the
other one-time marks live (`favorites.factory[15]`, e.g. `ui_set_rev`) has no free byte left. Every older
record has 0 there, so the demo comes once on a unit that had another firmware; MENU > RESET SETTINGS brings
it back. If PATTERNS FULL stops the NEW, nothing changes and no mark is written.

## Memory (FM-1 build, `tools/size_report.py`)

| | main 31bea12 | ACID |
|---|---|---|
| Image | 531,000 B | 543,920 B (+12.9 KB) |
| Fixed RAM (.data + .bss) | 92,304 B | 92,656 B (+352 B: the generator's buffer, the mark) |
| Pool, RAM code | unchanged | unchanged |

ACID's per-track state lives in the existing engine memory union (no new RAM).

## How it was checked

- **Against ATEK's float voice**, during the port: both voices built on the host (ATEK's from FM1-Animatek with
  fm1-base's `fastmath.h`), the same notes rendered, compared by level, envelope and harmonics. On 15 cases
  (saw, square, accent, closed and open filter, each layered wave) the level is within 0.4 dB and the
  brightness within a few percent; single harmonics of open-resonance square tones differ by up to 9 dB.
  Two things mattered: ATEK's fixed output filters (a 14 Hz all-pass and a 7.5 Hz notch), and the 44 % square's
  phase, matching ATEK's comparator (without it the layered waves came out duller). That harness used
  ATEK's sources from outside the repo and was not kept.
- **Loudness**: ACID's output is doubled (`voice_amp2`) so a line plays as loud as the ANALOG "ACID" preset.
- **`tests/acid_test.c`** (in `tests/run_tests.sh`): golden lines for seeds 1, 2, 42; scale, range, ties and LEN
  over 200 lines; the shares of notes / ties / accents / slides over 300; the demo project, its sound through
  the whole mix (level, no clipping, silence after STOP), its save and load; the power-on mark through the
  settings; CUTOFF 0's fade (30 dB), the resonance's spread over C2..C5 (under 4 dB), no DC with the filter shut. A change of the generator on purpose: `ACID_GOLDEN=1` prints the new hashes.
- **`tests/regress.c`**: the 16 ACID presets render clean (its health checks); no other preset's render changed.
- **On the unit** (2026-12-17, the user): plays without artefacts on a project that isn't crowded.
  Not measured yet: ACID's real CPU cost on the FM-1 in a full project.

## Notes for later

- The test suite in this fork has known failures that are also on main (hostsim needs `-DSILLAGE_BLE=0`, the
  UI render test doesn't compile, `tests/golden.txt` predates the fork's engine changes).
- Ideas not done: the generator's knobs (density, range, accents, slides) as SEQ TOOLS values; ATEK's mutations
  (change a bar's notes or articulation); RAT and FUZZ drives from ATEK's `fx.c` as DIST types.
