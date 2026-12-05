// SPDX-License-Identifier: GPL-3.0-only
// (CS2X) GLOBAL's CS2X and FX > CS2X REVERB 1..4 in the browser build (SILLAGE_CS2X, SILLAGE_LOCAL_TEST): CS2X OFF
// shows no CS2X page and sends nothing; ON, the pages come after REVERB GLOBAL, TYPE "--" sends nothing, a type sends
// the XG Reverb Type (02 01 00), the CS2x's Performance one (4B 60 00 40) and its parameters, a knob its parameter;
// page 4's WIDTH .. WALL are "--" (no turn, nothing sent) outside WHITE ROOM .. BASEMENT; CS2X turned ON sends it all.
// FX > CS2X CHORUS 1..5 after them: each card the Chorus Parameter its type's family has it as, "--" where it lacks it.
// FX > CS2X VARI 1..6 last: TYPE and routing, then Parameters 1..16 as the type has them (two bytes for 1..10), the
// Performance's Vari. Param 1..5 and 10 too; a type turned loads its defaults; PART counts on INSERT only.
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


// ------------------------------------------------------------------ CS2X CHORUS 1..5
const cho = (m) => m.filter((x) => x[3] === 0x4C && x[6] >= 0x20 && x[6] < 0x40);
const choParams = (m) => cho(m).filter((x) => x[6] !== 0x20);
const addrs = (m) => hex(choParams(m).map((x) => x[6]).sort((a, b) => a - b));
const valAt = (m, a) => choParams(m).filter((x) => x[6] === a).pop()?.[7];
const choSends = (role, n, addr, val, what) => {
  turn(role, n);
  render(200);
  const r = sysex();
  check(what, r.length && hex(r[r.length - 1]) === hex([0xF0, 0x43, 0x10, 0x4C, 0x02, 0x01, addr, val, 0xF7]), r.map(hex).join(" | "));
};
const choSilent = (role, n, what) => { turn(role, n); render(200); check(what, sysex().length === 0); };
const choType = (n, name) => {                          // KNOB 1 on CS2X CHORUS 1: the type's messages
  goto(B.FX, "CS2X CHORUS 1");
  turn(EN.K1, n);
  render(400);
  return sysex();
};

seen = goto(B.FX, "CS2X CHORUS 1");
check("FX steps to CS2X CHORUS 1, right after CS2X REVERB 4", seen[seen.length - 2] === "CS2X REVERB 4", seen.join(" > "));
choSilent(EN.K2, 1, "  TYPE \"--\": LFO FREQ + 1 sends nothing");
m = choType(2);                                         // -- > NO FX > CHORUS 1
check("CHORUS 1: XG Chorus Type F0 43 10 4C 02 01 20 41 00 F7", cho(m).some((x) => hex(x) === "F0 43 10 4C 02 01 20 41 00 F7"),
      cho(m).filter((x) => x[6] === 0x20).map(hex).join(" | "));
check("  CS2x Performance Chorus Type F0 43 10 4B 60 00 42 41 00 F7", m.some((x) => hex(x) === "F0 43 10 4B 60 00 42 41 00 F7"));
check("  its 10 parameters: 1..4, 6..10, 15 (02 01 22..25, 27..2B, 34)", addrs(m) === "22 23 24 25 27 28 29 2A 2B 34", addrs(m));
check("  no Reverb message with it", m.every((x) => x[3] !== 0x4C || x[6] >= 0x20));
check("  LFO FREQ 13 (its default 12, + 1 while \"--\")", valAt(m, 0x22) === 13);
choSends(EN.K3, -1, 0x2B, 126, "CHORUS 1 K3 DRY/WET - 1: Parameter 10 at 02 01 2B = 126");
choSends(EN.K4, 2, 0x23, 66, "CHORUS 1 K4 DEPTH + 2: Parameter 2 at 02 01 23 = 66");
tap(B.FX);
check("FX: CS2X CHORUS 2", title() === "CS2X CHORUS 2");
choSends(EN.K1, 2, 0x24, 74, "CHORUS 2 K1 FEEDBACK + 2 (CHORUS): Parameter 3 at 02 01 24 = 74");
choSends(EN.K2, 1, 0x25, 51, "CHORUS 2 K2 DLY OFS + 1: Parameter 4 at 02 01 25 = 51");
choSends(EN.K3, -1, 0x34, 0, "CHORUS 2 K3 INPUT - 1 (MONO): Parameter 15 at 02 01 34 = 0");
choSilent(EN.K4, 2, "CHORUS 2 K4 PH DIFF on a CHORUS (\"--\"): nothing sent");
tap(B.FX);
check("FX: CS2X CHORUS 3", title() === "CS2X CHORUS 3");
choSends(EN.K2, 3, 0x28, 67, "CHORUS 3 K2 EQ LO G + 3: Parameter 7 at 02 01 28 = 67 (+3 dB)");
tap(B.FX);
check("FX: CS2X CHORUS 4", title() === "CS2X CHORUS 4");
choSilent(EN.K2, -1, "CHORUS 4 K2 STAGE on a CHORUS (\"--\"): nothing sent");
tap(B.FX);
check("FX: CS2X CHORUS 5", title() === "CS2X CHORUS 5");
choSilent(EN.K1, 3, "CHORUS 5 K1 DETUNE on a CHORUS (\"--\"): nothing sent");

m = choType(13);                                        // CHORUS 1 > .. > PHASER
check("PHASER: type 48 00", cho(m).some((x) => x[6] === 0x20 && x[7] === 0x48 && x[8] === 0), cho(m).filter((x) => x[6] === 0x20).map(hex).join(" | "));
check("  its 10 parameters: 1..4, 6..10, 11, 12", addrs(m) === "22 23 24 25 27 28 29 2A 2B 30 31", addrs(m));
check("  FEEDBACK (74) now Parameter 4 (02 01 25), PH OFS (64) Parameter 3", valAt(m, 0x25) === 74 && valAt(m, 0x24) === 64,
      `25=${valAt(m, 0x25)} 24=${valAt(m, 0x24)}`);
check("  STAGE 6 (\"--\" turn did not move it), DIFFUSE STEREO", valAt(m, 0x30) === 6 && valAt(m, 0x31) === 1);
goto(B.FX, "CS2X CHORUS 4");
choSends(EN.K2, -1, 0x30, 5, "CHORUS 4 K2 STAGE - 1 (PHASER): Parameter 11 at 02 01 30 = 5");
choSends(EN.K1, 3, 0x24, 67, "CHORUS 4 K1 PH OFS + 3 (PHASER): Parameter 3 at 02 01 24 = 67");
goto(B.FX, "CS2X CHORUS 2");
choSends(EN.K1, 1, 0x25, 75, "CHORUS 2 K1 FEEDBACK + 1 (PHASER): Parameter 4 at 02 01 25 = 75");
choSilent(EN.K2, 1, "CHORUS 2 K2 DLY OFS on the PHASER (\"--\"): nothing sent");

m = choType(-1);                                        // PHASER > ENSEMBLE DETUNE
check("ENSEMBLE DETUNE: type 57 00", cho(m).some((x) => x[6] === 0x20 && x[7] === 0x57));
check("  its 4 parameters: 1, 2, 3, 10", addrs(m) === "22 23 24 2B", addrs(m));
check("  DETUNE 74 (+10 ct), L DELAY 30, R DELAY 50", valAt(m, 0x22) === 74 && valAt(m, 0x23) === 30 && valAt(m, 0x24) === 50);
goto(B.FX, "CS2X CHORUS 5");
choSends(EN.K1, -4, 0x22, 70, "CHORUS 5 K1 DETUNE - 4 (ENSEMBLE): Parameter 1 at 02 01 22 = 70");
choSends(EN.K3, 2, 0x24, 52, "CHORUS 5 K3 R DELAY + 2 (ENSEMBLE): Parameter 3 at 02 01 24 = 52");
goto(B.FX, "CS2X CHORUS 3");
choSilent(EN.K1, 2, "CHORUS 3 K1 EQ LO F on ENSEMBLE (\"--\"): nothing sent");

m = choType(-1);                                        // ENSEMBLE > SYMPHONIC
check("SYMPHONIC: 1, 2, 3 (DLY OFS), 6..10", addrs(m) === "22 23 24 27 28 29 2A 2B", addrs(m));
check("  DLY OFS (51) as Parameter 3", valAt(m, 0x24) === 51, `${valAt(m, 0x24)}`);
m = choType(-3);                                        // SYMPHONIC > FLANGER 1
check("FLANGER 1: type 43 00; 1..4, 6..10, 14", cho(m).some((x) => x[6] === 0x20 && x[7] === 0x43 && x[8] === 0) &&
      addrs(m) === "22 23 24 25 27 28 29 2A 2B 33", addrs(m));
goto(B.FX, "CS2X CHORUS 2");
choSends(EN.K4, 2, 0x33, 66, "CHORUS 2 K4 PH DIFF + 2 (FLANGER): Parameter 14 at 02 01 33 = 66 (+6 deg)");
m = choType(-9);                                        // FLANGER 1 > NO FX
check("NO FX: the type 00 00 only", cho(m).length === 1 && cho(m)[0][7] === 0 && cho(m)[0][8] === 0, cho(m).map(hex).join(" | "));


// ------------------------------------------------------------------ CS2X VARI 1..6
const vx = (m) => m.filter((x) => x[3] === 0x4C && x[6] >= 0x40);
const vAddrs = (m) => hex(vx(m).filter((x) => x[6] !== 0x40).map((x) => x[6]).sort((a, b) => a - b));
const vAt = (m, a) => { const x = vx(m).filter((y) => y[6] === a).pop(); return x && (x.length === 10 ? x[7] * 128 + x[8] : x[7]); };
const vSends = (role, n, check1, what) => { turn(role, n); render(200); const r = sysex(); check(what, r.length && check1(r), r.map(hex).join(" | ")); };
const vType = (n) => { goto(B.FX, "CS2X VARI 1"); turn(EN.K1, n); render(400); return sysex(); };

seen = goto(B.FX, "CS2X VARI 1");
check("FX steps to CS2X VARI 1, right after CS2X CHORUS 5", seen[seen.length - 2] === "CS2X CHORUS 5", seen.join(" > "));
goto(B.FX, "CS2X VARI 3");
choSilent(EN.K1, 1, "  TYPE \"--\": VARI 3 K1 (\"--\") sends nothing");
m = vType(15);                                          // -- > .. > DLY LR
check("DELAY L,R: XG Variation Type F0 43 10 4C 02 01 40 06 00 F7", vx(m).some((x) => hex(x) === "F0 43 10 4C 02 01 40 06 00 F7"));
check("  CS2x Performance Variation Type 60 00 44 06 00", m.some((x) => hex(x) === "F0 43 10 4B 60 00 44 06 00 F7"));
check("  routing: RETURN PAN TO REV TO CHO CONNECT (56..5A), not PART on SYSTEM", hex(vx(m).map((x) => x[6]).filter((a) => a >= 0x56 && a <= 0x5B).sort((a, b) => a - b)) === "56 57 58 59 5A");
check("  CONNECT SYSTEM (1), RETURN 64", vAt(m, 0x5A) === 1 && vAt(m, 0x56) === 64);
check("  Parameters 1..6, 10 (2 bytes: 42..4C, 54), 13..16 (72..75)", vAddrs(m) === "42 44 46 48 4A 4C 54 56 57 58 59 5A 72 73 74 75", vAddrs(m));
const lch = vx(m).find((x) => x[6] === 0x42);
check("  L DLY 250.0 ms: 02 01 42 13 44 (2500, 14 bits)", lch && hex(lch) === "F0 43 10 4C 02 01 42 13 44 F7", lch && hex(lch));
check("  FEEDBACK +20 (84), DRY/WET 127", vAt(m, 0x4A) === 84 && vAt(m, 0x54) === 127);
check("  Performance Vari. Param 1..5, 10 too (60 00 46..4E, 50)",
      hex(m.filter((x) => x[3] === 0x4B && x[6] >= 0x46).map((x) => x[6]).sort((a, b) => a - b)) === "46 48 4A 4C 4E 50");
goto(B.FX, "CS2X VARI 3");
turn(EN.K1, 1); render(200);
m = sysex();
check("VARI 3 K1 L DLY + 1 (slow): 1 ms, 02 01 42 = 2510", vAt(m, 0x42) === 2510, m.map(hex).join(" | "));
for (let i = 0; i < 20; i++) { ex.web_enc(EN.K1, 1); render(5); }       // a fast turn: 20 detents in 100 ms
render(200);
m = sysex();
check("  a fast turn of 20 detents: well past 20 ms (accelerated)", vAt(m, 0x42) > 2510 + 2000, `${vAt(m, 0x42)}`);
turn(EN.K1, -30);                                       // back down, slowly
render(200); sysex();
goto(B.FX, "CS2X VARI 4");
choSilent(EN.K4, 2, "VARI 4 K4 (Parameter 8, \"--\" on DELAY L,R): nothing sent");
goto(B.FX, "CS2X VARI 2");
vSends(EN.K1, -4, (r) => vAt(r, 0x57) === 60, "VARI 2 K1 PAN - 4: 02 01 57 = 60 (L4)");
goto(B.FX, "CS2X VARI 1");
choSilent(EN.K3, -1, "VARI 1 K3 PART on SYSTEM (\"--\"): nothing sent");
vSends(EN.K2, -1, (r) => vAt(r, 0x5A) === 0 && vAt(r, 0x5B) === 127, "VARI 1 K2 CONNECT INSERT: 5A = 0, then PART OFF (5B = 127)");
vSends(EN.K3, -1, (r) => vAt(r, 0x5B) === 15, "  K3 PART - 1 (16): 02 01 5B = 15");

m = vType(30);                                          // DLY LR > .. > DISTORT
check("DISTORTION: type 49 00", vx(m).some((x) => x[6] === 0x40 && x[7] === 0x49 && x[8] === 0));
check("  Parameters 1..5, 7..10 (2 bytes), 11 (70)", vAddrs(m).replace(/ 5[6-9A-B]/g, "") === "42 44 46 48 4A 4E 50 52 54 70", vAddrs(m));
check("  its defaults: DRIVE 64, LPF 52 (8.0 kHz), OUT LVL 100, EDGE 64", vAt(m, 0x42) === 64 && vAt(m, 0x48) === 52 &&
      vAt(m, 0x4A) === 100 && vAt(m, 0x70) === 64, `${vAt(m, 0x42)} ${vAt(m, 0x48)} ${vAt(m, 0x4A)} ${vAt(m, 0x70)}`);
check("  CONNECT INSERT and PART 16 kept", vAt(m, 0x5A) === 0 && vAt(m, 0x5B) === 15);
goto(B.FX, "CS2X VARI 5");
vSends(EN.K3, 2, (r) => vAt(r, 0x70) === 66, "VARI 5 K3 EDGE + 2 (Parameter 11): 02 01 70 = 66");
choSilent(EN.K4, 1, "VARI 5 K4 (Parameter 12, \"--\" on DISTORTION): nothing sent");
vSends(EN.K2, -3, (r) => vAt(r, 0x54) === 124 && r.some((x) => hex(x) === "F0 43 10 4B 60 00 50 00 7C F7"),
       "VARI 5 K2 DRY/WET - 3 (Parameter 10): 02 01 54 = 124, Performance 60 00 50 too");
m = vType(19);                                          // DISTORT > .. > THRU
check("THRU: the type 40 00, no Parameter", vx(m).some((x) => x[6] === 0x40 && x[7] === 0x40) && !/4[2-9A-F]|5[0-5]|7[0-5]/.test(vAddrs(m)), vAddrs(m));

console.log(fails ? `cs2x: ${fails} FAILED` : "cs2x: all ok");
process.exit(fails ? 1 : 0);
