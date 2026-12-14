// SPDX-License-Identifier: GPL-3.0-only
// (CS2X) GLOBAL's CS2X and FX > CS2X FX, VARI 1, 2 in the browser build (SILLAGE_CS2X, SILLAGE_LOCAL_TEST): CS2X OFF
// shows no CS2X page and sends nothing; ON, the pages come after REVERB GLOBAL, a TYPE "--" sends nothing. Everything
// goes out as the CS2x's native Current Performance Common, F0 43 10 63 60 00 pp MSB LSB F7 (Model 63: what the CS2x
// takes in Performance mode), never as XG (4C) nor 4B: the Reverb, Chorus and Variation types (pp 40, 42, 44), the
// Variation's Parameters 1..5 and 10 (pp 46 .. 4E, 50) as the type has them; a Variation type turned loads its
// defaults; a card the type lacks is "--" (no turn, nothing sent); CS2X turned ON sends it all.
//   node web/emu/cs2x_test.mjs [build/emu/felucca.wasm]
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { FX: 0, GLO: 5 }, EN = { K1: 3, K2: 4, K3: 5, K4: 6 };
let fails = 0;
const check = (what, ok, more = "") => { console.log(`cs2x: ${what.padEnd(70)} ${ok ? "ok" : "FAIL"} ${more}`); if (!ok) fails++; };
const hex = (a) => Array.from(a, (b) => b.toString(16).toUpperCase().padStart(2, "0")).join(" ");

const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports, mem = ex.memory;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
let out = [];
const all = [];                                         // every SysEx message of the run
const render = (ms) => {
  for (let k = 0, n = Math.round(ms * 44.1); k < n; k += 128) {
    ex.web_render(Math.min(128, n - k));
    const nb = ex.web_midi_out();
    if (nb) out.push(...new Uint8Array(mem.buffer, ex.web_midi_out_buf(), nb));
  }
};
const title = () => {
  const p = ex.web_test_page_title(), b = new Uint8Array(mem.buffer, p, 32);
  return String.fromCharCode(...b.slice(0, b.indexOf(0)));
};
const tap = (b) => { ex.web_buttons(1 << b); render(60); ex.web_buttons(0); render(60); };
const turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(40); } };
const sysex = () => {                                   // the SysEx messages out since the last call
  const msgs = [];
  let cur = null;
  for (const b of out) {
    if (b === 0xF0) cur = [];
    if (cur) cur.push(b);
    if (b === 0xF7 && cur) { msgs.push(cur); cur = null; }
  }
  out = [];
  all.push(...msgs);
  return msgs;
};

render(4500);                                           // the splash, then HOME
const goto = (btn, name) => {                           // tap btn until the page is name; the titles passed
  const seen = [];
  for (let i = 0; i < 24 && title() !== name; i++) { tap(btn); seen.push(title()); }
  return seen;
};
const fxTitles = () => {                                // FX's pages, once round (from the page after REVERB GLOBAL)
  goto(B.FX, "REVERB GLOBAL");
  const seen = [];
  for (let i = 0; i < 24; i++) { tap(B.FX); if (seen.includes(title())) break; seen.push(title()); }
  return seen;
};
const nat = (pp, msb, lsb) => hex([0xF0, 0x43, 0x10, 0x63, 0x60, 0x00, pp, msb, lsb, 0xF7]);
const at = (m, pp) => m.filter((x) => x[6] === pp);     // the messages to 60 00 pp
const val = (m, pp) => { const x = at(m, pp).pop(); return x && x[7] * 128 + x[8]; };
const pps = (m) => hex(m.map((x) => x[6]).sort((a, b) => a - b));
const silent = (role, n, what) => { turn(role, n); render(200); check(what, sysex().length === 0); };

// CS2X OFF (a new project's): no CS2X page, nothing sent
let pages = fxTitles();
check("CS2X OFF: no CS2X page among FX's", !pages.some((x) => x.startsWith("CS2X")), pages.join(" > "));
render(300);
check("  nothing sent", sysex().length === 0);

// GLOBAL > KNOB 4: CS2X ON
let seen = goto(B.GLO, "GLOBAL");
check("GLO reaches GLOBAL", title() === "GLOBAL", seen.join(" > "));
turn(EN.K4, 1);
render(300);
check("  CS2X ON with the TYPEs \"--\": nothing sent", sysex().length === 0);
pages = fxTitles();
check("FX's pages: CS2X FX, VARI 1, VARI 2 right after REVERB GLOBAL",
      pages.slice(0, 3).join(" > ") === "CS2X FX > CS2X VARI 1 > CS2X VARI 2", pages.join(" > "));
check("  no CS2X REVERB / CHORUS page any more", !pages.some((x) => /CS2X (REVERB|CHORUS)/.test(x)));

// CS2X FX: REVERB, CHORUS, VARI
goto(B.FX, "CS2X FX");
turn(EN.K1, 2);                                         // -- > NO FX > HALL 1
render(300);
let m = sysex();
check("REVERB HALL 1: one message, F0 43 10 63 60 00 40 01 00 F7", m.length === 1 && hex(m[0]) === nat(0x40, 1, 0), m.map(hex).join(" | "));
turn(EN.K1, 3);                                         // HALL 1 > .. > ROOM 2, quickly
render(300);
m = sysex();
check("  a quick turn through 3 types: the last one only (ROOM 2, 02 01)", m.length === 1 && hex(m[0]) === nat(0x40, 2, 1), m.map(hex).join(" | "));
turn(EN.K2, 2);                                         // -- > NO FX > CHORUS 1
render(300);
m = sysex();
check("CHORUS CHORUS 1: one message, F0 43 10 63 60 00 42 41 00 F7", m.length === 1 && hex(m[0]) === nat(0x42, 0x41, 0), m.map(hex).join(" | "));
turn(EN.K2, 12);                                        // CHORUS 1 > .. > ENSEMBLE DETUNE
render(300);
m = sysex();
check("  ENSEMBLE DETUNE: 57 00", m.length === 1 && hex(m[0]) === nat(0x42, 0x57, 0), m.map(hex).join(" | "));

// VARI while "--": its cards send nothing
goto(B.FX, "CS2X VARI 1");
silent(EN.K1, 1, "VARI \"--\": VARI 1 K1 sends nothing");

// VARI DELAY L,R: the type, then Parameters 1..5, 10
goto(B.FX, "CS2X FX");
turn(EN.K3, 15);                                        // -- > .. > DLY LR
render(400);
m = sysex();
check("VARI DELAY L,R: the type 60 00 44 06 00", at(m, 0x44).length === 1 && hex(at(m, 0x44)[0]) === nat(0x44, 6, 0),
      at(m, 0x44).map(hex).join(" | "));
check("  then Parameters 1..5, 10: 60 00 46 48 4A 4C 4E 50", pps(m.filter((x) => x[6] !== 0x44)) === "46 48 4A 4C 4E 50", pps(m));
check("  L DLY 250.0 ms: 60 00 46 13 44 (2500, 14 bits)", at(m, 0x46).length === 1 && hex(at(m, 0x46)[0]) === nat(0x46, 0x13, 0x44));
check("  FEEDBACK +20 (84), DRY/WET 127", val(m, 0x4E) === 84 && val(m, 0x50) === 127, `${val(m, 0x4E)} ${val(m, 0x50)}`);

goto(B.FX, "CS2X VARI 1");
turn(EN.K1, 1);
render(200);
m = sysex();
check("VARI 1 K1 L DLY + 1 (slow): 1 ms, 60 00 46 = 2510", m.length === 1 && val(m, 0x46) === 2510, m.map(hex).join(" | "));
for (let i = 0; i < 20; i++) { ex.web_enc(EN.K1, 1); render(5); }       // a fast turn: 20 detents in 100 ms
render(200);
m = sysex();
check("  a fast turn of 20 detents: well past 20 ms (accelerated)", val(m, 0x46) > 2510 + 2000, `${val(m, 0x46)}`);
turn(EN.K4, -2);
render(200);
m = sysex();
check("VARI 1 K4 FB DLY 2 - 2 (1 ms a detent): 60 00 4C = 3730", m.length >= 1 && m.every((x) => x[6] === 0x4C) && val(m, 0x4C) === 3730, m.map(hex).join(" | "));
goto(B.FX, "CS2X VARI 2");
turn(EN.K2, -3);
render(200);
m = sysex();
check("VARI 2 K2 DRY/WET - 3 (Parameter 10): F0 43 10 63 60 00 50 00 7C F7", m.length && hex(m[m.length - 1]) === nat(0x50, 0, 0x7C),
      m.map(hex).join(" | "));
turn(EN.K1, 2);
render(200);
m = sysex();
check("VARI 2 K1 FEEDBACK + 2 (Parameter 5): 60 00 4E = 86", m.length && val(m, 0x4E) === 86, m.map(hex).join(" | "));
silent(EN.K3, 2, "VARI 2 K3 (no card): nothing sent");

// VARI AMBIENCE: Parameters 1, 2, 10 only; 3..5 are "--"
goto(B.FX, "CS2X FX");
turn(EN.K3, 23);                                        // DLY LR > .. > AMBIENCE
render(400);
m = sysex();
check("VARI AMBIENCE: type 58 00", hex(at(m, 0x44)[0] || []) === nat(0x44, 0x58, 0), at(m, 0x44).map(hex).join(" | "));
check("  its Parameters 1, 2, 10 only (46 48 50)", pps(m.filter((x) => x[6] !== 0x44)) === "46 48 50", pps(m));
goto(B.FX, "CS2X VARI 1");
silent(EN.K3, 2, "VARI 1 K3 (Parameter 3, \"--\" on AMBIENCE): nothing sent");

// VARI DISTORTION: its defaults loaded
goto(B.FX, "CS2X FX");
turn(EN.K3, 7);                                         // AMBIENCE > .. > DISTORT
render(400);
m = sysex();
check("VARI DISTORTION: type 49 00, Parameters 1..5, 10", hex(at(m, 0x44)[0] || []) === nat(0x44, 0x49, 0) &&
      pps(m.filter((x) => x[6] !== 0x44)) === "46 48 4A 4C 4E 50", pps(m));
check("  its defaults: DRIVE 64, LPF 52 (8.0 kHz), OUT LVL 100, DRY/WET 127", val(m, 0x46) === 64 && val(m, 0x4C) === 52 &&
      val(m, 0x4E) === 100 && val(m, 0x50) === 127, `${val(m, 0x46)} ${val(m, 0x4C)} ${val(m, 0x4E)} ${val(m, 0x50)}`);

// VARI THRU, NO FX: the type only
turn(EN.K3, 19);                                        // DISTORT > .. > THRU
render(400);
m = sysex();
check("VARI THRU: the type 40 00 only", m.length === 1 && hex(m[0]) === nat(0x44, 0x40, 0), m.map(hex).join(" | "));
turn(EN.K3, -63);                                       // THRU > .. > NO FX
render(400);
m = sysex();
check("VARI NO FX: the type 00 00 only", m.length === 1 && hex(m[0]) === nat(0x44, 0, 0), m.map(hex).join(" | "));
turn(EN.K3, 44);                                        // NO FX > .. > DISTORT again
render(400);
sysex();

// CS2X OFF again: the pages go, nothing sent; ON: everything again
goto(B.GLO, "GLOBAL");
turn(EN.K4, -1);
render(300);
check("CS2X OFF: nothing sent", sysex().length === 0);
pages = fxTitles();
check("  no CS2X page among FX's", !pages.some((x) => x.startsWith("CS2X")), pages.join(" > "));
goto(B.GLO, "GLOBAL");
turn(EN.K4, 1);
render(400);
m = sysex();
check("CS2X ON again: the 3 types (ROOM 2, ENS DET, DISTORT) and Parameters 1..5, 10",
      hex(at(m, 0x40)[0] || []) === nat(0x40, 2, 1) && hex(at(m, 0x42)[0] || []) === nat(0x42, 0x57, 0) &&
      hex(at(m, 0x44)[0] || []) === nat(0x44, 0x49, 0) && pps(m) === "40 42 44 46 48 4A 4C 4E 50", pps(m));

check("never an XG (4C) nor a 4B message; every one F0 43 10 63 60 00 .. (10 bytes)",
      all.length > 0 && all.every((x) => x.length === 10 && hex(x.slice(0, 6)) === "F0 43 10 63 60 00"),
      all.filter((x) => x.length !== 10 || x[3] !== 0x63).map(hex).join(" | "));
check(`messages counted by the firmware: ${ex.web_cs2x_sent()} (${all.length} seen)`, ex.web_cs2x_sent() === all.length);

console.log(fails ? `cs2x: ${fails} FAILED` : "cs2x: all ok");
process.exit(fails ? 1 : 0);
