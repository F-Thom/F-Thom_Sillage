# Sillage 3.9.1 + MIDI expansion

This is F-Thom's fork of [Sillage](https://github.com/lelacnoir-lab/Sillage) by T-TAURI, an eight-track groovebox for the M-VAVE FM-1. It adds USB-MIDI host, Bluetooth MIDI and build switches to Sillage 3.9.1. It is not an official Sillage release: please report problems with these additions here, not to the original project.

[Download the fork's firmware](https://github.com/F-Thom/F-Thom_Sillage/releases/tag/v3.9.1-midi.1)

## What the MIDI expansion adds

- **USB-MIDI host**: plug a class-compliant USB-MIDI device, such as a controller, into the FM-1. MENU > MIDI > USB HOST turns it on and shows a live status. The FM-1 does not power its USB port, so the device needs its own power, for example through a powered hub. Tested with a USB-MIDI controller.
- **Bluetooth MIDI**: the FM-1 connects out to a BLE-MIDI adapter or can be found by a computer or phone. Rows in MENU > MIDI: BLUETOOTH, BT MODE, BT DEVICE, BT CONNECT, BT FORGET. Tested with a CME WIDI: notes both ways and clock.
- **Build switches**: `firmware/src/sillage_features.h` chooses what is built in (1 = in, 0 = out).
- MENU > ABOUT shows the build (branch and commit).

## Build switches

The FM-1 has too little memory for everything at once, so the default build leaves some sound engines out to make room for USB host and Bluetooth. They are only switched off, not removed: set a switch back to 1 to include it, as far as memory allows.

| Switch | Default | What it builds in |
|---|---|---|
| `SILLAGE_USB_HOST` | 1 | USB-MIDI host |
| `SILLAGE_BLE` | 1 | Bluetooth MIDI (about 54 KB of flash and 3.5 KB of RAM; not on the SMK-37 Pro) |
| `SILLAGE_BLE_DIAG` | 0 | MIDI counters on the BLUETOOTH row (N queued, W sent, I received, M MIDI in), for hardware tests |
| `SILLAGE_PIANO` | 0 | the factory PIANO samples |
| `SILLAGE_STUDIO_KIT` | 0 | DRUM's sampled STUDIO kit |
| `SILLAGE_ENG_SAMPLE` | follows `SILLAGE_PIANO` | the SAMPLE engine |
| `SILLAGE_ENG_GRAIN` | follows `SILLAGE_PIANO` | the GRAIN engine |
| `SILLAGE_ENG_VOICE` | 0 | the VOICE engine |
| `SILLAGE_ENG_DRUMX` | 0 | the DRUM-X engine and its kits |
| `FELUCCA_SLICE` | 0 | the SLICE engine and its loops |

Each switch can also be set for a single build from the environment, without editing the file, for example `SILLAGE_BLE=0 bash recompiler-fm1.sh`. With every switch at the original Sillage's values (all engines and samples 1, `SILLAGE_USB_HOST` and `SILLAGE_BLE` 0), the firmware is the same size as the original 3.9.1. See [BUILDING.md](BUILDING.md) for the toolchain.

A sound whose engine is left out keeps its place in projects and presets and plays silent.

## Known limitations

- Once Bluetooth has saved its state, installing a firmware without Bluetooth resets the settings once.

---

# Original Sillage 3.9.1 — by T-TAURI

The rest of this page is the original project's description. Its links point to the original Sillage site and releases, which do not include the MIDI expansion.

[Install / overview](https://lelacnoir-lab.github.io/Sillage/) · [Web editor](https://lelacnoir-lab.github.io/Sillage/editor.html) · [Demo](https://lelacnoir-lab.github.io/Sillage/demo.html) · [Download 3.9.1](https://github.com/lelacnoir-lab/Sillage/releases/tag/v3.9.1)

## Updated in 3.9.1

- Coloured frame around the selected track in LIVE JAM, with larger track/sound text and reliable GLO closing.
- HOME browsing crosses all preset families and displays the preset number.
- Linked A–D part lengths can be set independently within the chaining rules: preceding parts must be 64 steps; the last may be shorter.
- MIDI modulation wheel CC1 can be recorded and replayed as step automation using MODW.
- Hall/Stadium and zero-predelay processing avoid redundant work, preserving the effect equations and output.

The frame is the only functional addition from the validated private 3.9. Live Jam mutes, solos and RESET ALL remain immediate; no PRESETS quantization is added. Existing quantized FX HOLD is retained.

## Built for composition and performance

8 tracks · up to 256 steps per track (A–B–C–D) · polymeter · 454 presets. Five original WAVETABLE banks with morphing, tempo-synced modulation, SUB, gentle FOLD and DRIFT. EVOLVE, Sound Design / SAVE SOUND, live transpose, FX HOLD and Fill, bar editing, automation, parameter locks, SONG, groove, four-band track EQ, Juno Chorus I/II, ping-pong delay, Final Master and web editor with A/B comparison.

[Release notes](RELEASE_NOTES_3.9.1.md) · [French manual](Manuel-de-reference.md) · [English quick start](Prise-en-main.md) · [Build instructions](BUILDING.md).

The release distributes the exact maintainer-approved firmware and ZIP. Back up your music before installation. Target: FM-1. Heavy sound/effect combinations can still overload the device; no numerical CPU improvement or universal overload fix is claimed. No new Bluetooth or SMK-37 compatibility is added. Previous releases remain available.

Based on Skiff and Felucca; original author/contributor credits are preserved. GPL-3.0-only: see [LICENSE](LICENSE), [LICENSING.md](LICENSING.md) and asset credits.
