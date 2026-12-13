// SPDX-License-Identifier: GPL-3.0-only
// The browser emulator without a browser (specs/roadmap.md, phase 2 exit): build/emu/helios.wasm (web/emu/build.sh)
// driven as web/emu/worklet.js drives it, in Node. Boots, plays C4, HOLD keeps it after the key is let go, HOLD off
// lets it go; the screen shows HOME (gold on the stage, the strip drawn), the PLAY LED follows HOLD; a preset saves.
//   node tests/emu_check.mjs [build/emu/helios.wasm]
import { readFileSync } from "node:fs";

const path = process.argv[2] || "build/emu/helios.wasm";
const { instance, module } = await WebAssembly.instantiate(readFileSync(path), {});
const ex = instance.exports;
let fail = 0;
const check = (ok, what) => { console.log(`${what.padEnd(64)} ${ok ? "ok" : "FAIL"}`); fail |= !ok; };

ex.web_master(1023);
ex.web_boot();
const render = (ms) => {                         // ms of audio, as the worklet asks for it (128 frames at a time); its RMS
  let sum = 0, n = 0;
  for (let k = 0; k < Math.round(ms * 44.1 / 128); k++) {
    ex.web_render(128);
    const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), 128);
    for (const v of l) { sum += v * v; n++; }
  }
  return 20 * Math.log10(Math.sqrt(sum / n) + 1e-12);
};
const tap = (id) => { ex.web_button(id, 1); render(30); ex.web_button(id, 0); render(30); };
const PLAY = 12;

const quiet = render(300);
check(quiet < -90, `boot: silent (${quiet.toFixed(1)} dBFS)`);
ex.web_keys(1 << 7);                             // C4
const note = render(500);
check(note > -30, `C4: sounds (${note.toFixed(1)} dBFS)`);
const fb = new Uint16Array(ex.memory.buffer, ex.web_screen(), 240 * 240);
let gold = 0, strip = 0;
for (let i = 0; i < 240 * 168; i++) {            // gold: red and green well above blue (RGB565)
  const c = fb[i], r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  if (r > 18 && g > 30 && b < r - 6) gold++;
}
for (let i = 240 * 168; i < 240 * 240; i++) if (fb[i] !== fb[240 * 239]) strip++;
check(gold > 500, `screen: the sun in gold (${gold} px)`);
check(strip > 500, `screen: the strip drawn (${strip} px)`);
tap(PLAY);
check((ex.web_leds(0) >>> PLAY & 1) === 1, "HOLD on: the PLAY LED lit");
ex.web_keys(0);
render(600);
const held = render(300);
check(held > -30, `HOLD: C4 sounds on after the key is let go (${held.toFixed(1)} dBFS)`);
tap(PLAY);
check((ex.web_leds(0) >>> PLAY & 1) === 0, "HOLD off: the PLAY LED out");
render(2500);
const after = render(300);                       // (the echo's tail decays; the voice is gone)
check(after < held - 20, `HOLD off: the voice gone (${after.toFixed(1)} dBFS)`);
// presets: SEL held, PRESETS one step, SAVE: the bank (blob 0) written for the page to keep
const SEL = 3, SAVE = 9, ENC_PRESETS = 6;
ex.web_button(SEL, 1); render(30);
ex.web_enc(ENC_PRESETS, 1); render(30);
tap(SAVE);
ex.web_button(SEL, 0); render(30);
check(ex.web_blob_writes() === 1 && ex.web_blob_len(0) > 0, `presets: SEL + PRESETS + SAVE writes the bank (${ex.web_blob_len(0)} B)`);
// Start a fresh module for each power cycle, restoring only the settings from flash.
function homeDevice(settings) {
  const e = new WebAssembly.Instance(module).exports;
  if (settings) {
    new Uint8Array(e.memory.buffer, e.web_settings(), settings.length).set(settings);
    e.web_settings_set_len(settings.length);
  }
  const run = ms => {
    const start = e.web_now_ms();
    while (e.web_now_ms() - start < ms) e.web_render(128);
  };
  const press = id => { e.web_button(id, 1); run(60); e.web_button(id, 0); run(60); };
  e.web_boot();
  run(400);
  return {
    stage: Buffer.from(new Uint8Array(e.memory.buffer, e.web_screen() + 240 * 24 * 2, 240 * 120 * 2)),
    save(steps, changePreset = false) {
      press(7); // GLOBAL
      e.web_enc(5, steps);
      run(100);
      press(8); // HOME
      if (changePreset) e.web_midi(0xc0, 1, 0);
      run(2500);
      return Array.from(new Uint8Array(e.memory.buffer, e.web_settings(), e.web_settings_len()));
    }
  };
}
const original = homeDevice().stage;
const stages = [];
for (let i = 0; i < 4; i++) {
  const saved = homeDevice().save(i, true);
  check(saved.length === 25 && saved[2] === 10 && saved[13] === 1 && saved[24] === i,
        `HOME ${i}: GLOBAL K4 survives program change and autosave`);
  const booted = homeDevice(saved);
  stages.push(booted.stage);
  check(booted.save(i ? -1 : 1)[24] === (i ? i - 1 : 1), `HOME ${i}: K4 resumes at the saved position`);
}
check(stages.every((s, i) => stages.findIndex(t => t.equals(s)) === i), "HOME: four different pictures after reboot");
const v9 = [0, 0, 9, 0, 132, 0, 0, 0, 60, 2, 0, 0, 0, 0, 0, 0, 3, 1, 50, 1, 73, 4, 33, 99];
const upgraded = homeDevice(v9);
const migrated = upgraded.save(1);
check(upgraded.stage.equals(original) && migrated[24] === 1 &&
      v9.every((v, i) => i === 2 || migrated[i] === v), "HOME: v9 starts on ORIGINAL and retains settings");
check(homeDevice([...v9.slice(0, 2), 10, ...v9.slice(3), 255]).stage.equals(original),
      "HOME: invalid setting falls back to ORIGINAL");
console.log("emu: " + (fail ? "FAIL" : "ok"));
process.exit(fail ? 1 : 0);
