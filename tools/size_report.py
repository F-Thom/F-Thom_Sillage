#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Where the flash and the RAM go: a per-component (or per-file) size report of a built firmware.

  tools/size_report.py [--elf build/felucca.elf] [--files] [--top N] [--json OUT]

Reads the ELF's symbol table and its disassembly (build/felucca.dis, written by tools/build.py; objdump -d when
it is missing or older than the ELF) with the JieLi toolchain's objdump (JIELI_TOOLCHAIN, else ~/.jieli/toolchain).

The firmware is one compilation unit without debug info (firmware/src/felucca.c), so a symbol is mapped to its
source file by finding its definition in firmware/src, firmware/hal and build/gen. Bytes without a name of their own
(LLVM's merged globals, string pools, switch tables) go to the file of the code that references them, split at each
referenced address. Inlined helpers count in their caller's file. Every byte of every section is attributed.

Flash = .text + .ram_text + .data (their load image). Fixed RAM = .data + .bss + .ram_text + .ramx + .noinit.
Pool = .pool. Nothing is allocated at run time (no heap): the RAM in use is all of it, plus the stacks (app.ld).
"""
import argparse
import bisect
import collections
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECS = [".text", ".ram_text", ".ramx", ".data", ".bss", ".pool", ".noinit"]
SOURCES = ["firmware/src/*.c", "firmware/src/*.h", "firmware/src/*.inc", "firmware/src/ble/*.[ch]",
           "firmware/hal/*.h", "build/gen/*.h"]
KW = {"if", "for", "while", "switch", "sizeof", "return", "static", "const", "unsigned", "int", "void", "struct",
      "enum", "union", "volatile", "inline", "__attribute__", "aligned", "section", "char", "short", "long", "float",
      "double", "signed", "uint8_t", "uint16_t", "uint32_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint64_t",
      "bool", "used", "noinline", "always_inline"}
# A symbol defined in several files (one per board, a stub and the real one): which file is built for the FM-1
OVERRIDE = {"trk": "firmware/src/core.h", "fm1_in": "firmware/hal/fm1_input.h",
            "fm1_adc_read": "firmware/hal/fm1_adc.h", "fm1_enc_take": "firmware/hal/fm1_input.h",
            "fm1_input_edges": "firmware/hal/fm1_input.h", "fm1_led": "firmware/hal/fm1_input.h",
            "fm1_led_dim_level": "firmware/hal/fm1_input.h", "fm1_ms": "firmware/src/core.h"}

COMPONENTS = {
    "Engines (synthesis + DSP)": "dsp.c eng_analog.c eng_digital.c eng_drum.c eng_drumx.c eng_fm6.c eng_formant.c "
        "eng_grain.c eng_lofi.c eng_noise.c eng_phase.c eng_phys.c eng_sample.c eng_slice.c eng_trio.c "
        "eng_wavetable.c eng_wheel.c engines.c drum_voice.c drumx_voice.c fm6_core.c fm4_convert.c phys_dsp.c "
        "phys_symp.c sillage_wt_frames.h felucca_fm6.h sillage_3256_analog.inc sillage_3256_grain_analog.inc "
        "sillage_3256_trio.inc sillage_sample_presets.inc felucca_samples.h",
    "Factory presets (data)": "",           # the engines' preset and kit tables (PRESET below)
    "Voices, modulation, params, mixer": "voice.c mod.c params.c audio.c core.h master.c",
    "Effects": "fx.c slicer.c perform.c click.c duck.c throw.c track_eq.c track_eq_table.h",
    "Shared DSP tables": "felucca_tables.h",
    "Sequencer": "seq.c evolve.c chord.c follow.c take.c motion.c launch.c chain_simple.c bank.c",
    "UI logic & input": "ui.c ui_input.c ui_layer.c ui_tools.c ui_take.c ui_slice.c ui_events.c favorites.c "
        "transpose_ui.c smk_ui.c panel.c ui_name.c ui_home.c ui_dx.c ui_fm6.c ui_track_eq.c",
    "Graphics (drawing code)": "lcd.c gfx.c ui_draw.c ui_graph.c ui_pgraph.c ui_blocks.c transpose_draw.c "
        "evolve_draw.c ui_quark.c ui_neon.c ui_crypt.c fm1_lcd_hw.h",
    "Fonts, icons, palettes (data)": "icons.c ui_fonts.h ui_icons.h ui_sprites.h ui_palettes.h ui_pixfont.h "
        "ui_keycaps.h fm1_led_anim.h",
    "Menus": "ui_menu.c menu_items.c",
    "User presets": "upreset.c up_fm6.c",
    "Save (flash, projects, settings)": "storage.c storage_hw.c project.c settings_persist.c fm1_flash.h "
        "slice_store.c",
    "MIDI (TRS, USB host, clock, learn)": "midi_control.c midi_clock.c midi_uart.c midi_learn.c usb_host.c "
        "usb_host_desc.h",
    "Bluetooth MIDI": "midi_ble.c midi_ble.h ble_sillage.c fm1_ble.h fm1_ble_rf.h ble_rf_tables_v15.h "
        "fm1_rf_cal.h rf_share.h",                                        # (and everything in firmware/src/ble/)
    "USB device (MIDI + audio out)": "usb.c uac_fir.h fm1_usb.h",
    "Web editor, updates, console": "editor.c editor_backup.c editor_fm6.c editor_menu.c editor_preferences.c "
        "editor_project.c editor_song.c ota.c ota_hw.c console.c",
}
SYSTEM = "System, HAL, boot, core 2"
PRESET = re.compile(r"PRESET|FACTORY|^DV_KIT|^DX_KIT|_KITS$")


def objdump(*args):
    tc = Path(os.environ.get("JIELI_TOOLCHAIN", Path.home() / ".jieli" / "toolchain"))
    tool = tc / "common" / "bin" / "objdump"
    if not tool.exists():
        raise SystemExit(f"{tool} not found: set JIELI_TOOLCHAIN")
    return subprocess.run([str(tool), *args], check=True, capture_output=True, text=True).stdout


def read_symbols(elf):
    syms, heads = [], {}
    for ln in objdump("-t", str(elf)).splitlines():
        m = re.match(r"^([0-9a-f]{8}) (.{7}) (\S+)\s+([0-9a-f]{8}) (.+)$", ln)
        if m and m.group(3) in SECS and int(m.group(4), 16):
            syms.append((m.group(3), int(m.group(1), 16), int(m.group(4), 16), m.group(5).strip()))
    for ln in objdump("-h", str(elf)).splitlines():
        p = ln.split()
        if len(p) >= 4 and p[1] in SECS:
            heads[p[1]] = (int(p[3], 16), int(p[2], 16))
    return syms, heads


def definitions():
    """name -> [(file, 1 definition / 0 prototype)], from the top-level lines of every source"""
    defs = collections.defaultdict(list)
    for pat in SOURCES:
        for f in sorted(ROOT.glob(pat)):
            rel = str(f.relative_to(ROOT))
            txt = f.read_text(encoding="utf-8", errors="replace")
            txt = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), txt, flags=re.S)
            for ln in txt.split("\n"):
                if ln.startswith("}"):          # the end of `static struct { ... } name[N];`
                    m = re.match(r"^\}\s*(?:__attribute__\s*\(\(.*?\)\)\s*)?([A-Za-z_]\w*)\s*(\[|;|=|,|__attr)", ln)
                    if m:
                        defs[m.group(1)].append((rel, 1))
                    continue
                if not ln or ln[0] in " \t#/{" or ln.startswith(("extern", "typedef", "return")):
                    continue
                ln = re.sub(r"__attribute__\s*\(\(.*?\)\)", " __attribute__ ", ln)
                head = ln.split("=")[0]
                fn = next((m for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", head) if m.group(1) not in KW), None)
                if fn:
                    defs[fn.group(1)].append((rel, 0 if ln.rstrip().endswith(");") else 1))
                    continue
                for m in re.finditer(r"\b([A-Za-z_]\w*)\s*(\[|;|,|$|__attribute__|[A-Z][A-Z0-9_]*MEMORY|=)",
                                     head + "="):
                    if m.group(1) not in KW:
                        defs[m.group(1)].append((rel, 1))
    return defs


def source_of(name, defs):
    base = re.sub(r"\.\d+$", "", name)
    if base.startswith(".L"):
        base = base[2:]
    for n in (base, base.split(".")[0]):      # `func.var`: a function's static
        if n in OVERRIDE:
            return OVERRIDE[n]
        if n in defs:
            best = max(s for _, s in defs[n])
            return sorted((f for f, s in defs[n] if s == best), key=lambda f: (not f.endswith(".c"), f))[0]
    return None


def disassembly(elf):
    dis = elf.with_suffix(".dis")
    if dis.exists() and dis.stat().st_mtime >= elf.stat().st_mtime:
        return dis.read_text(errors="replace")
    return objdump("-d", str(elf))


def attribute(elf):
    syms, heads = read_symbols(elf)
    defs = definitions()
    named = []
    for sec, a, s, n in syms:
        if "MergedGlobals" in n:
            continue                            # its bytes are gaps below, split by reference
        named.append((sec, a, s, n, source_of(n, defs) or "?"))
    funcs = sorted((a, a + s, f) for sec, a, s, n, f in named if sec in (".text", ".ram_text"))
    fstart = [x[0] for x in funcs]

    def owner(pc):
        i = bisect.bisect_right(fstart, pc) - 1
        return funcs[i][2] if i >= 0 and funcs[i][0] <= pc < funcs[i][1] else None

    gaps = []
    for sec, (base, size) in heads.items():
        cur, prev = base, "?"
        for a, e, f in sorted((a, a + s, f) for se, a, s, n, f in named if se == sec):
            if a > cur:
                gaps.append((cur, a, sec, prev))
            if e > cur:
                cur, prev = e, f
        if cur < base + size:
            gaps.append((cur, base + size, sec, prev))
    gaps.sort()
    gstart = [g[0] for g in gaps]
    refs = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    pat = re.compile(r"^\s*([0-9a-f]+):.*?=\s*(-?\d+)\b")
    for ln in disassembly(elf).splitlines():
        m = pat.match(ln)
        if not m:
            continue
        v = int(m.group(2)) & 0xFFFFFFFF
        j = bisect.bisect_right(gstart, v) - 1
        if j >= 0 and gaps[j][0] <= v < gaps[j][1]:
            f = owner(int(m.group(1), 16))
            if f:
                refs[j][v][f] += 1
    out = list(named)
    for j, (a, e, sec, prev) in enumerate(gaps):
        offs = sorted(refs[j])
        if not offs:                            # alignment: the code before it
            out.append((sec, a, e - a, "(gap)", prev if sec in (".text", ".ram_text") else "(unreferenced)"))
            continue
        cuts = [a] + offs[1:]
        for k, o in enumerate(cuts):
            end = cuts[k + 1] if k + 1 < len(cuts) else e
            out.append((sec, o, end - o, "(unnamed)", refs[j][offs[k]].most_common(1)[0][0]))
    return out, heads


def component(f, name, sec):
    b = os.path.basename(f)
    if f.startswith("firmware/src/ble/"):
        return "Bluetooth MIDI"
    for g, files in COMPONENTS.items():
        if b in files.split():
            if g.startswith("Engines") and sec == ".text" and PRESET.search(name):
                return "Factory presets (data)"
            return g
    return SYSTEM


def regions(heads):
    """the app.ld regions and how full they are"""
    ld = (ROOT / "firmware" / "app.ld").read_text()
    num = lambda v: int(v[:-1]) * 1024 if v[-1] in "Kk" else int(v, 0)
    mem = {m.group(1): num(m.group(2)) for m in
           re.finditer(r"^\s*(\w+)\s*\([rwx]+\)\s*:\s*ORIGIN\s*=\s*\S+,\s*LENGTH\s*=\s*(\w+)", ld, re.M)}
    sys.path.insert(0, str(ROOT / "tools"))
    try:
        import fm1pkg_make
        slot = fm1pkg_make.APP_SLOT
    except Exception:
        slot = None
    sz = lambda s: heads.get(s, (0, 0))[1]
    flash = sz(".text") + sz(".ram_text") + sz(".data")
    ram = heads[".bss"][0] + sz(".bss") - heads[".data"][0]
    rows = [("Flash image", flash, slot),
            ("RAM (.data + .bss)", ram, mem.get("RAM")),
            ("Pool", sz(".pool"), mem.get("POOL")),
            ("RAM code + .ramx", sz(".ram_text") + sz(".ramx"), mem.get("RAMTEXT")),
            ("NOINIT", sz(".noinit"), mem.get("NOINIT"))]
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--files", action="store_true", help="one row per source file instead of per component")
    ap.add_argument("--top", type=int, default=0, help="also list the N largest symbols of each section")
    ap.add_argument("--json", help="write every attributed range (section, address, size, name, file) here")
    a = ap.parse_args()
    elf = Path(a.elf)
    out, heads = attribute(elf)

    print(f"{elf}\n")
    print(f"{'region':22s} {'used':>9s} {'size':>9s} {'free':>9s}")
    for name, used, size in regions(heads):
        free = f"{size - used:9d}" if size else f"{'?':>9s}"
        print(f"{name:22s} {used:9d} {size or 0:9d} {free}")
    print("Pool: tools/build.py requires 8192 B of it to stay free. No heap: the RAM in use is all of the above, "
          "plus the stacks (app.ld).\n")

    rows = collections.defaultdict(collections.Counter)
    for sec, addr, s, n, f in out:
        key = f if a.files else component(f, n, sec)
        rows[key][sec] += s
    k = lambda v: f"{v / 1024:7.1f}" if v else f"{'-':>7s}"
    flash_all = sum(c[".text"] + c[".ram_text"] + c[".data"] for c in rows.values())
    print(f"{'(KB)':38s} {'flash':>7s} {'%':>4s} {'fixRAM':>7s} {'pool':>7s} {'RAMtot':>7s}")
    order = sorted(rows, key=lambda g: -(rows[g][".text"] + rows[g][".ram_text"] + rows[g][".data"]))
    tot = collections.Counter()
    for g in order:
        c = rows[g]
        tot.update(c)
        fl = c[".text"] + c[".ram_text"] + c[".data"]
        fixed = c[".data"] + c[".bss"] + c[".ram_text"] + c[".ramx"] + c[".noinit"]
        print(f"{g[:38]:38s} {k(fl)} {100 * fl / flash_all:3.0f}% {k(fixed)} {k(c['.pool'])} {k(fixed + c['.pool'])}")
    fl = tot[".text"] + tot[".ram_text"] + tot[".data"]
    fixed = tot[".data"] + tot[".bss"] + tot[".ram_text"] + tot[".ramx"] + tot[".noinit"]
    print(f"{'total':38s} {k(fl)} {'':4s} {k(fixed)} {k(tot['.pool'])} {k(fixed + tot['.pool'])}")

    if a.top:
        for sec in SECS:
            print(f"\n{sec}: the {a.top} largest")
            for s_, addr, size, n, f in sorted((x for x in out if x[0] == sec), key=lambda x: -x[2])[:a.top]:
                print(f"  {size:8d}  {n:32s} {f}")
    if a.json:
        Path(a.json).write_text(json.dumps(out))


if __name__ == "__main__":
    main()
