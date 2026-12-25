// SPDX-License-Identifier: GPL-3.0-only
// Helios's video: the performance. Two minutes, a drone and a heavy riff at 120 BPM that
// speed up into a dance at 150, played on the firmware itself (build/emu/helios.wasm) by its
// panel only: keys, buttons, encoder detents. The same code runs in Node (tools/make_video.mjs --audio) and in the page
// that draws the picture (index.html), a chunk of audio at a time, so the sound, the screen and the hands share a clock.
// The score is written in beats of its part's tempo and kept in seconds.

export const FS = 44100, FPS = 30, CHUNK = 147, SECONDS = 120;   // ten chunks a video frame
export const CHUNKS = SECONDS * FS / CHUNK;
const JAM = 22032 / FS, DANCE = 17664 / FS;     // a beat at 120 and at 150 BPM, as the firmware rounds it (kit_clock.h)
export const JAM_BEATS = 124, DROP = JAM_BEATS * JAM;   // where the dance starts
export const beatAt = (sec) => sec < DROP ? sec / JAM : JAM_BEATS + (sec - DROP) / DANCE;
export const BTN = { "OCT-": 0, "OCT+": 1, FX: 2, SEL: 3, ENV: 4, LFO: 5, EDIT: 6, GLO: 7, HOME: 8, SAVE: 9, ARP: 10, SEQ: 11, PLAY: 12, REC: 13 };
export const ENC = { SELECT: 0, ALGORITHM: 1, KNOB1: 2, KNOB2: 3, KNOB3: 4, KNOB4: 5, PRESETS: 6 };

// The patch: HeliOS with these bytes changed (the indexes: helios_voice.h's CP_*).
const CP = { O1_WAVE: 0, O1_FOOT: 1, O2_WAVE: 3, O2_FOOT: 4, O2_FINE: 6, XMOD: 8, MIX: 9, DRIVE: 11, FTYPE: 12, CUTOFF: 13, RESO: 14,
  FENV: 15, FD: 18, FS: 19, AA: 21, AD: 22, AS: 23, AR: 24, GLIDE2: 30, LFO_RATE: 28, LFO_DEPTH: 29, LFO_DEST: 31, VINTAGE: 36, VOLUME: 37,
  DLY_TIME: 38, DLY_FB: 39, DLY_TONE: 40, DLY_MIX: 41, REV_SIZE: 42, REV_MIX: 44, SUB: 45, FEEDBACK: 46, PHS_RATE: 47, PHS_AMT: 48,
  TRM_RATE: 50, TRM_DEPTH: 51, ENV_TRIG: 56, BIAS: 57, ROT_SPEED: 60, ROT_AMT: 61 };
export const PATCH = { O1_WAVE: 1, O1_FOOT: 1, O2_WAVE: 1, O2_FOOT: 2, O2_FINE: 70, XMOD: 0, MIX: 60, DRIVE: 52, BIAS: 0, FTYPE: 0, CUTOFF: 54,
  RESO: 45, FENV: 64, FD: 50, FS: 24, AA: 4, AD: 60, AS: 127, AR: 40, GLIDE2: 22, LFO_RATE: 82, LFO_DEPTH: 0, LFO_DEST: 1, VINTAGE: 34,
  VOLUME: 112, DLY_TIME: 63, DLY_FB: 56, DLY_TONE: 80, DLY_MIX: 34, REV_SIZE: 70, REV_MIX: 30, SUB: 34, FEEDBACK: 0, PHS_RATE: 62, PHS_AMT: 0,
  TRM_RATE: 61, TRM_DEPTH: 0, ENV_TRIG: 1, ROT_SPEED: 112, ROT_AMT: 0 };
const NAME = "HELIOS SUN", SLOT = 15;           // preset 16, empty from the factory
const R = 255;                                  // the riff, C Phrygian, in fifths
const RIFF = [48, 48, R, 48, 49, R, 48, 48, R, 48, 51, R, 49, R, 46, R], FIFTHS = RIFF.map((n) => n === R ? R : n + 7);
const SETTINGS = [255, 0, 10, 0, 120, 0, 0, 0, 45, 0, 0, 0, 0, SLOT, 0, 2, 1, 1, 70, 0, 64, 28, 18, 127, 0];   // set_t: octave -1, ARP UP+DN 1/8
export const MASTER = 800;

// ---- the score
const KEY0 = 41;                                // key 0 at octave -1: F2
export const events = [];                       // {t, type: key | button | enc | load, ...}, sorted below
export const lanes = [];                        // {enc, p, pts: [[second, value]...]}: a knob ridden along a curve
let sec = (b) => b * JAM;                       // the part's beat as seconds
const key = (note, b, len) => { for (const down of [1, 0]) events.push({ t: sec(down ? b : b + len), type: "key", k: note - KEY0, down, note }); };
const chord = (b, ...notes) => { for (const n of notes) key(n, b, .5); };
const press = (id, b, len = .16) => { for (const down of [1, 0]) events.push({ t: sec(down ? b : b + len), type: "button", id, down }); };
const click = (enc, n, b, len = 0) => { for (let i = 0, m = Math.abs(n); i < m; i++) events.push({ t: sec(b + len * i / m), type: "enc", enc, n: Math.sign(n) }); };
const ride = (enc, p, ...pts) => lanes.push({ enc, p, pts: pts.map(([b, v]) => [sec(b), v]) });
const melody = (notes) => { for (const [b, n, len] of notes) key(n, b, len); };
const load = (b, len) => {                      // the patch back from its preset: SEL held, two down and up again
  press("SEL", b, len);
  click("PRESETS", -2, b + len * .2, len * .3); click("PRESETS", 2, b + len * .55, len * .3);
  events.push({ t: sec(b + len) + .01, type: "load" });
};

// ---- the drone and the riff, 120 BPM
// C struck, HOLD takes it, the hand lets go
key(48, 0, 2); press("PLAY", 1);
ride("KNOB1", "CUTOFF", [2.5, 54], [7.5, 68]);
press("OCT-", 8, .4); press("OCT+", 8.05, .35);   // the scale guide on C PHRYGIAN
click("KNOB1", 1, 8.9); click("KNOB3", 7, 9.4, 1.2);
press("HOME", 11.4);
melody([[12, 67, 1.3], [13.5, 65, .4], [14, 63, .8], [15, 61, .8], [16, 60, 1.3], [17.5, 58, .4], [18, 61, .8], [19, 63, .8]]);
// the resonance up, long sweeps over the drone
melody([[20, 60, 3], [24, 61, 1.5], [26, 63, 1.5], [28, 65, .8], [29, 63, .8], [30, 61, 1.5], [32, 60, 1.5], [34, 58, 1.5], [36, 60, 3]]);
ride("KNOB2", "RESO", [20, 45], [24, 104], [29, 104], [32, 72]);
ride("KNOB1", "CUTOFF", [20, 68], [22.5, 46], [27, 94], [32, 60]);
["EDIT", "EDIT", "EDIT", "EDIT"].forEach((id, i) => press(id, 33 + i * .22, .12));   // HARMONICS: the fuzz
ride("KNOB1", "DRIVE", [34.4, 52], [38.8, 118]); ride("KNOB2", "BIAS", [34.8, 0], [38.8, 44]);
click("ALGORITHM", -1, 39);                     // (OSC2 down to 16')
press("SEQ", 39.3); press("PLAY", 40);

press("HOME", 46);
ride("KNOB2", "RESO", [47.5, 72], [53, 96], [80, 100], [85.5, 60]);
ride("KNOB1", "CUTOFF", [47.5, 60], [54, 98], [59, 58], [65, 104], [70, 60], [77, 108], [81, 62], [87, 112]);
press("PLAY", 46.5);                              // (HOLD off, unheard under the sequencer)
press("REC", 62, 2); press("REC", 70, 2);
press("REC", 78, 9.9);
press("SEQ", 87.4, .12); press("PLAY", 88); press("HOME", 88.3);
press("FX", 88.5, 1.1); press("REC", 88.7, .2); press("REC", 89.2, .2);
// C and G held by the hall, the Phrygian second over them
key(48, 90, 2); key(67, 90, 2); press("REC", 90.05, 11.85);
melody([[93, 61, 1.6], [95, 60, .9], [96, 61, .3], [96.4, 63, 1.4], [98, 61, .4], [98.5, 60, .4], [99, 58, .8], [100, 60, 1.4]]);
ride("KNOB1", "CUTOFF", [90.5, 112], [94, 62], [98, 82], [101.7, 58]);
load(102.2, 3.4);
press("FX", 106.1, .7); press("REC", 106.3, .2);   // (REC back on the throw)
press("PLAY", 107); press("ARP", 107.4);
// the arpeggio slow at first; the tempo climbs to 150
chord(108, 48, 60, 61, 63, 65); chord(116, 48, 61, 63, 65, 67); chord(120, 48, 60, 61, 63, 65);
press("GLO", 111.5); click("KNOB3", 30, 112.3, 10);
const again = (b, rate) => {                    // the arpeggio from the top at b, RATE turned: HOLD off and on
  press("PLAY", b - .5, .08); press("ARP", b - .4, .08); click("KNOB2", rate, b - .3, .1); press("PLAY", b - .16, .08);
  press("HOME", b + .4);
};
again(JAM_BEATS, 1);                            // 1/8 triplets: a low C every two beats, a trill over it

// ---- the dance, 150 BPM
sec = (b) => DROP + b * DANCE;

chord(0, 48, 60, 61, 63); chord(8, 48, 61, 63, 65); chord(12, 48, 58, 60, 61);
ride("KNOB2", "RESO", [1, 45], [6, 96], [11, 96], [15.2, 62]);
ride("KNOB1", "CUTOFF", [1, 54], [7, 100], [11, 62], [15.4, 90]);
press("REC", 12, 2);
// three pages, sixteen beats each: time to hear each
export const TOUR = [
  { page: "SUB FEEDBACK", line: "The filter returns into the drive", btn: ["EDIT", "EDIT", "EDIT", "EDIT", "EDIT"], enc: "KNOB2", p: "FEEDBACK", to: 90 },
  { page: "PHASER", line: "Two stages or four", btn: ["LFO", "LFO", "LFO"], enc: "KNOB4", p: "PHS_AMT", to: 120 },
  { page: "HALL REVERB", line: "A tail of up to nine seconds", btn: ["FX", "FX"], enc: "KNOB4", p: "REV_MIX", to: 104, keep: 1 },
];
TOUR.forEach((s, i) => {
  const b = 16 + 16 * i + .1;
  s.t = sec(16 + 16 * i); s.end = sec(32 + 16 * i);
  s.btn.forEach((id, j) => press(id, b + .25 * j, .13));
  chord(16 + 16 * i, 48, ...[[60, 61, 63], [61, 63, 65], [58, 60, 61]][i]); chord(24 + 16 * i, 48, ...[[61, 63, 65], [60, 61, 63], [60, 61, 63]][i]);
  ride(s.enc, s.p, [b + 2, PATCH[s.p]], [b + 9, s.to], ...(s.keep ? [] : [[b + 12, s.to], [b + 15, PATCH[s.p]]]));
});
press("HOME", 64); load(64.3, 2.8);

again(68, 0);
chord(68, 48, 60, 61, 63); chord(76, 48, 61, 63, 65); chord(84, 48, 63, 65, 67); chord(88, 48, 60, 61, 63); chord(92, 48, 58, 60, 61); chord(96, 48, 61, 63, 65);
ride("KNOB2", "RESO", [69, 45], [76, 98], [89, 102]);
ride("KNOB1", "CUTOFF", [69, 54], [76, 100], [81, 62], [89, 104]);
press("REC", 83, 2);
// the peak: the tremolo, then the rotary, then the filter over both
chord(100, 48, 60, 61, 63); chord(108, 48, 61, 63, 65); chord(112, 48, 60, 61, 63); chord(116, 48, 60, 61, 67);
[0, .25, .5, .75].forEach((d) => press("LFO", 90 + d, .13));   // LFO, CHORUS, PHASER, TREMOLO
ride("KNOB4", "TRM_DEPTH", [91.5, 0], [96.5, 72]);
press("LFO", 98.5, .16);
ride("KNOB4", "ROT_AMT", [99.4, 0], [105, 96]);
for (let i = 1; i <= 20; i++) events.push({ t: sec(99.4 + i * .28), type: "master", v: MASTER + i * 10 });   // (the rotary is quieter)
press("HOME", 107.2);
ride("KNOB2", "RESO", [108, 102], [112, 104], [119, 70]);
ride("KNOB1", "CUTOFF", [107.8, 104], [112, 68], [119, 120]);
press("REC", 112, 7.4);   // the last throw: TIME far up, then all the way down, the repeats
ride("KNOB4", "DLY_TIME", [112.2, 63], [113.8, 106], [114.4, 106], [119, 18]);   // closing in and rising in pitch
press("PLAY", 119.55, .08); press("ARP", 119.65, .08); press("ARP", 119.8, .08); press("HOME", 119.9, .16);
for (let i = 1; i <= 20; i++) events.push({ t: sec(119 + i * .05), type: "master", v: MASTER + 200 - i * 10 });
// the last C
key(48, 120, 15); key(67, 120, 15);
ride("KNOB1", "CUTOFF", [120.5, 120], [124, 70], [132, 44]);

// ---- what the picture says: [from, to, a title, a line], seconds. Few words, and then none: the screen speaks
const D = (b) => DROP + b * DANCE;
export const CAPTIONS = [
  [1.4, 3.7, "HELIOS", "A paraphonic synth for the M-VAVE FM-1"],
  [4.3, 5.6, "C PHRYGIAN", "The guide lights the scale's keys"],
  [6.4, 10, "PARAPHONY", "OSC1 holds the bass, OSC2 plays the line"],
  [11.2, 15.6, "LADDER FILTER", "24 dB, resonance up to its own voice"],
  [17, 19.3, "SATURATION", "Both oscillators in one drive stage"],
  [20, 22.9, "SEQUENCER", "Sixteen steps, one note or two in each"],
  [30.8, 36.4, "DELAY THROW", "REC opens the echo while it is held"],
  [45.4, 50.4, "FREEZE", "The hall holds the chord, new notes stay dry"],
  [51.2, 52.7, "32 PRESETS", "Each holds the whole sound"],
  [54.2, 60.8, "ARPEGGIATOR", "HOLD keeps the chord, the tempo climbs"],
  ...TOUR.map((s) => [s.t + .7, s.end - .3, s.page, s.line]),
  [D(91.2), D(98.2), "TREMOLO", "A pulse on each eighth"],
  [D(99.2), D(106.8), "ROTARY", "A horn and a drum, turning"],
  [D(112.6), D(119), "ECHO TIME", "Turned down, the repeats rise in pitch"],
  [112.6, 119.2, "HELIOS", "Free and open source, on the Firmware Hub"],
];
const PAGES = ["SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "ARP", "SEQ", "FX"];
// the pages a hand only passes, [from, to]: the picture waits for the one it stays on
export const PASSED = (() => {
  const t = events.filter((e) => e.type === "button" && e.down && PAGES.includes(e.id)).map((e) => e.t).sort((a, b) => a - b);
  return t.slice(1).map((b, i) => [t[i], b]).filter(([a, b]) => b - a < .9);
})();

events.sort((a, b) => a.t - b.t);

const at = (pts, t) => {                        // the curve: eased between its points
  if (t <= pts[0][0]) return pts[0][1];
  for (let i = 1; i < pts.length; i++) if (t < pts[i][0]) {
    const [t0, v0] = pts[i - 1], [t1, v1] = pts[i], x = (t - t0) / (t1 - t0);
    return v0 + (v1 - v0) * (x * x * (3 - 2 * x));
  }
  return pts[pts.length - 1][1];
};

// ---- the player
const bytes = (ex, p, n) => new Uint8Array(ex.memory.buffer, p, n);
function bank(module) {                         // the factory bank with the patch in SLOT: SAVE on a fresh device writes it
  const ex = new WebAssembly.Instance(module).exports, run = () => { for (let i = 0; i < 20; i++) ex.web_render(128); };
  ex.web_boot(); run();
  ex.web_button(BTN.SEL, 1); run(); ex.web_button(BTN.SAVE, 1); run(); ex.web_button(BTN.SAVE, 0); run();
  const n = ex.web_blob_len(0);
  if (n !== 8 + 32 * 76) throw new Error("the preset bank's format changed: " + n);
  const b = bytes(ex, ex.web_blob(0), n).slice(), o = 8 + SLOT * 76;
  b.copyWithin(o, 8, 8 + 76);
  for (const [k, v] of Object.entries(PATCH)) b[o + CP[k]] = k === "SUB" || k === "FEEDBACK" ? (v ? 127 + v : 0) : k === "GLIDE2" ? v + 1 : v;
  b.fill(0, o + 64, o + 76);
  for (let i = 0; i < NAME.length; i++) b[o + 64 + i] = NAME.charCodeAt(i);
  return b;
}
export class Performer {
  constructor(module) {
    const ex = this.ex = new WebAssembly.Instance(module).exports;
    const blob = (i, b) => { bytes(ex, ex.web_blob(i), b.length).set(b); ex.web_blob_set_len(i, b.length); };
    blob(0, bank(module));
    blob(1, [0x53, 0x45, 0x51, 0x31, 16, 62, 3, 0, ...RIFF, ...FIFTHS]);
    if (new TextDecoder().decode(bytes(ex, ex.web_blob(1), 4)) !== "SEQ1") throw new Error("SEQ1");
    bytes(ex, ex.web_settings(), SETTINGS.length).set(SETTINGS);
    ex.web_settings_set_len(SETTINGS.length);
    ex.web_master(MASTER);
    ex.web_boot();
    for (let i = 0; i < 100; i++) ex.web_render(CHUNK);   // the first frames drawn, before the music
    this.chunk = 0; this.ev = 0; this.master = MASTER; this.keys = 0;
    this.val = { ...PATCH };                    // where the ridden knobs stand
    this.angle = {}; this.down = {}; this.since = {};       // for the picture: detents turned, what is held and since when
    this.accel = {}; this.param = {};       // param: what a knob last rode
    this.ms = ex.web_now_ms();
  }
  get time() { return this.chunk * CHUNK / FS; }
  detent(enc, n) { this.ex.web_enc(ENC[enc], n); this.angle[enc] = (this.angle[enc] || 0) + n; this.since[enc] = this.time; }
  gain(enc, now) {                              // what the next detent would move: helios.c's knob_accel
    const a = this.accel[enc] || { last: 0, rate: 0 }, dt = now - a.last;
    const rate = !a.last || dt > 250 ? 0 : Math.trunc((a.rate + Math.trunc(1000 / (dt || 1))) / 2);
    return { by: rate > 30 ? 4 : rate > 15 ? 2 : 1, next: { last: now | 1, rate } };
  }
  step() {                                      // a chunk of audio: [left, right], views valid until the next
    const ex = this.ex, t = this.time, now = ex.web_now_ms();
    for (; this.ev < events.length && events[this.ev].t <= t + 1e-9; this.ev++) {
      const e = events[this.ev];
      if (e.type === "key") {
        this.keys = e.down ? this.keys | 1 << e.k : this.keys & ~(1 << e.k);
        ex.web_keys(this.keys);
        this.down["key" + e.k] = !!e.down; this.since["key" + e.k] = t;
      } else if (e.type === "button") { ex.web_button(BTN[e.id], e.down); this.down[e.id] = !!e.down; this.since[e.id] = t; if (e.down && PAGES.includes(e.id)) this.since.page = t; }
      else if (e.type === "enc") this.detent(e.enc, e.n);
      else if (e.type === "master") { ex.web_master(e.v); this.master = e.v; this.since.MASTER = t; }
      else this.val = { ...PATCH };
    }
    if (now !== this.ms) {                      // (the firmware reads the knobs when its clock moves: once a block)
      this.ms = now;
      for (const l of lanes) {
        if (t < l.pts[0][0] || t > l.pts[l.pts.length - 1][0] + .16) continue;
        const d = at(l.pts, t) - this.val[l.p], g = this.gain(l.enc, now + 1);
        if (Math.abs(d) < g.by * .75) continue;
        const v = Math.max(0, Math.min(127, this.val[l.p] + Math.sign(d) * g.by));
        this.detent(l.enc, Math.sign(d));
        this.param[l.enc] = l.p;
        this.accel[l.enc] = g.next;
        this.val[l.p] = v;
      }
    }
    ex.web_render(CHUNK);
    this.chunk++;
    return [new Float32Array(ex.memory.buffer, ex.web_out_l(), CHUNK), new Float32Array(ex.memory.buffer, ex.web_out_r(), CHUNK)];
  }
  screen() { return new Uint16Array(this.ex.memory.buffer, this.ex.web_screen(), 240 * 240); }
  leds() { const e = this.ex; return [e.web_leds(0) >>> 0, e.web_leds(1) >>> 0, e.web_backlight(0) >>> 0, e.web_backlight(1) >>> 0, e.web_backlight_ns() / 4000]; }
  stored() {                                    // the live sound as SAVE stores it (ends the performance: for checks)
    const ex = this.ex, run = (n) => { for (let i = 0; i < n; i++) ex.web_render(CHUNK); };
    ex.web_button(BTN.SAVE, 1); run(300); ex.web_button(BTN.SAVE, 0); run(10);
    const b = bytes(ex, ex.web_blob(0), 8 + 32 * 76), o = 8 + SLOT * 76, r = {};
    for (const k of Object.keys(PATCH)) { const v = b[o + CP[k]]; r[k] = k === "SUB" || k === "FEEDBACK" ? (v ? v - 127 : 0) : k === "GLIDE2" ? v - 1 : v; }
    return r;
  }
}
