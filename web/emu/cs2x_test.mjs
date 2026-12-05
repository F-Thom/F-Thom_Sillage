// SPDX-License-Identifier: GPL-3.0-only
// (CS2X) GLOBAL's CS2X and FX > CS2X REVERB 1..4 in the browser build (SILLAGE_CS2X, SILLAGE_LOCAL_TEST): CS2X OFF
// shows no CS2X page and sends nothing; ON, the pages come after REVERB GLOBAL, TYPE "--" sends nothing, a type sends
// the XG Reverb Type (02 01 00), the CS2x's Performance one (4B 60 00 40) and its parameters, a knob its parameter;
// page 4's WIDTH .. WALL are "--" (no turn, nothing sent) outside WHITE ROOM .. BASEMENT; CS2X turned ON sends it all.
// The bytes as the CS2x Data List's MIDI Data Table <1-2>.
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
const lastOf = (m, a) => m.filter((x) => x[3] === 0x4C && x[6] === a).pop();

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
check("  CS2X ON with TYPE \"--\": nothing sent", sysex().length === 0);
seen = goto(B.FX, "CS2X REVERB 1");
check("FX steps to CS2X REVERB 1", title() === "CS2X REVERB 1", seen.join(" > "));
check("  right after REVERB GLOBAL", seen[seen.length - 2] === "REVERB GLOBAL");

turn(EN.K2, 3);                                         // TIME while "--": still nothing
render(100);
check("  a knob while \"--\": nothing sent", sysex().length === 0);

turn(EN.K1, 2);                                         // -- > NO FX > HALL 1
render(300);
let m = sysex();
check("  turning the type: one type message (sent once the knob rests)", m.filter((x) => x[3] === 0x4C && x[6] === 0).length === 1);
const xgType = m.find((x) => x[3] === 0x4C && x[6] === 0x00);
check("HALL 1: XG Reverb Type F0 43 10 4C 02 01 00 01 00 F7",
      xgType && hex(xgType) === "F0 43 10 4C 02 01 00 01 00 F7", m.map(hex).join(" | "));
const perf = m.find((x) => x[3] === 0x4B);
check("  CS2x Performance Reverb Type F0 43 10 4B 60 00 40 01 00 F7", perf && hex(perf) === "F0 43 10 4B 60 00 40 01 00 F7");
const params = m.filter((x) => x[3] === 0x4C && x[6] !== 0x00).map((x) => x[6]);
check("  then its 11 parameters (1..5, 10..15), not 6..9",
      hex(params) === "02 03 04 05 06 0B 10 11 12 13 14", hex(params));
check("  TIME: data 21 (its default 18, + 3 turned while \"--\")", lastOf(m, 0x02)?.[7] === 21);

// page 1: TYPE TIME DRY/WET DIFFUSE
turn(EN.K2, 5);                                         // TIME + 5
render(200);
m = sysex();
check("REVERB 1 K2 TIME + 5: 02 01 02 = 26", m.length && hex(m[m.length - 1]) === "F0 43 10 4C 02 01 02 1A F7", m.map(hex).join(" | "));
check("  only TIME messages", m.every((x) => x[6] === 0x02));
turn(EN.K3, -4);                                        // DRY/WET (Parameter 10) - 4: 127 > 123
render(200);
m = sysex();
check("REVERB 1 K3 DRY/WET - 4: Parameter 10 at 02 01 0B = 123", m.length && hex(m[m.length - 1]) === "F0 43 10 4C 02 01 0B 7B F7",
      m.map(hex).join(" | "));
turn(EN.K4, -2);                                        // DIFFUSE (Parameter 2) - 2: 10 > 8
render(200);
m = sysex();
check("REVERB 1 K4 DIFFUSE - 2: Parameter 2 at 02 01 03 = 8", m.length && hex(m[m.length - 1]) === "F0 43 10 4C 02 01 03 08 F7",
      m.map(hex).join(" | "));

// page 2: INIT DLY REV DLY HPF LPF
tap(B.FX);
check("FX: CS2X REVERB 2", title() === "CS2X REVERB 2");
const knobSends = (role, n, addr, val, what) => {
  turn(role, n);
  render(200);
  const r = sysex();
  check(what, r.length && hex(r[r.length - 1]) === hex([0xF0, 0x43, 0x10, 0x4C, 0x02, 0x01, addr, val, 0xF7]), r.map(hex).join(" | "));
};
knobSends(EN.K1, 2, 0x04, 10, "REVERB 2 K1 INIT DLY + 2: Parameter 3 at 02 01 04 = 10");
knobSends(EN.K2, 2, 0x10, 2, "REVERB 2 K2 REV DLY + 2: Parameter 11 at 02 01 10 = 2");
knobSends(EN.K3, 1, 0x05, 1, "REVERB 2 K3 HPF + 1: Parameter 4 at 02 01 05 = 1");
knobSends(EN.K4, -1, 0x06, 59, "REVERB 2 K4 LPF - 1: Parameter 5 at 02 01 06 = 59");

// page 3: DENSITY ER/REV HI DAMP FEEDBACK
tap(B.FX);
check("FX: CS2X REVERB 3", title() === "CS2X REVERB 3");
knobSends(EN.K1, -1, 0x11, 2, "REVERB 3 K1 DENSITY - 1: Parameter 12 at 02 01 11 = 2");
knobSends(EN.K2, 1, 0x12, 65, "REVERB 3 K2 ER/REV + 1: Parameter 13 at 02 01 12 = 65");
knobSends(EN.K3, -1, 0x13, 9, "REVERB 3 K3 HI DAMP - 1: Parameter 14 at 02 01 13 = 9");
knobSends(EN.K4, -3, 0x14, 61, "REVERB 3 K4 FEEDBACK - 3: Parameter 15 at 02 01 14 = 61 (-3)");

// page 4 with HALL 1: shown, its cards "--": no turn, nothing sent
tap(B.FX);
check("FX: CS2X REVERB 4 shows with HALL 1 too", title() === "CS2X REVERB 4", title());
turn(EN.K4, 4);
turn(EN.K1, 3);
render(200);
check("  WALL + 4, WIDTH + 3 on HALL 1 (\"--\"): nothing sent", sysex().length === 0);

goto(B.FX, "CS2X REVERB 1");
turn(EN.K1, 8);                                         // HALL 1 > .. > WHITE ROOM
render(400);
m = sysex();
check("WHITE ROOM: type 10 00 sent", m.some((x) => x[3] === 0x4C && x[6] === 0x00 && x[7] === 0x10),
      m.filter((x) => x[6] === 0).map(hex).join(" | "));
const p2 = m.filter((x) => x[3] === 0x4C && x[6] !== 0x00).slice(-15).map((x) => x[6]);
check("  with all 15 parameters (6..9 too)", hex(p2) === "02 03 04 05 06 07 08 09 0A 0B 10 11 12 13 14", hex(p2));
check("  one type message", m.filter((x) => x[3] === 0x4C && x[6] === 0).length === 1);
check("  TIME keeps the FM-1's value (26)", lastOf(m, 0x02)?.[7] === 26);
check("  WALL 0, WIDTH 20: the turns on \"--\" did not move them", lastOf(m, 0x0A)?.[7] === 0 && lastOf(m, 0x07)?.[7] === 20,
      `WALL ${lastOf(m, 0x0A)?.[7]} WIDTH ${lastOf(m, 0x07)?.[7]}`);
goto(B.FX, "CS2X REVERB 4");
knobSends(EN.K4, 4, 0x0A, 4, "REVERB 4 K4 WALL + 4 (WHITE ROOM): Parameter 9 at 02 01 0A = 4");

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
const p3 = m.filter((x) => x[3] === 0x4C && x[6] !== 0x00).map((x) => x[6]);
check("CS2X ON again: the type and all 15 parameters sent", m.some((x) => x[3] === 0x4C && x[6] === 0 && x[7] === 0x10) &&
      hex(p3) === "02 03 04 05 06 07 08 09 0A 0B 10 11 12 13 14", hex(p3));
check(`messages counted by the firmware: ${ex.web_cs2x_sent()}`, ex.web_cs2x_sent() > 40);

console.log(fails ? `cs2x: ${fails} FAILED` : "cs2x: all ok");
process.exit(fails ? 1 : 0);
