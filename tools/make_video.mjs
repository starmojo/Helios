// SPDX-License-Identifier: GPL-3.0-only
// Helios's video (web/video/): the performance in web/video/score.js, played on the emulator's firmware.
//   sh web/emu/build.sh                   first: build/emu/helios.wasm
//   npm i --prefix build/video/mux --ignore-scripts mediabunny@1.66.8     once: writes the mp4 (MPL-2.0)
//   node tools/make_video.mjs             both films: build/video/helios.mp4 (16:9), helios-portrait.mp4 (9:16)
//   node tools/make_video.mjs landscape   or portrait: the one
//   node tools/make_video.mjs --stills [landscape | portrait]     a sheet of frames instead: build/video/stills*.png
//   node tools/make_video.mjs --audio     the sound alone: build/video/helios.wav
// The page web/video/index.html draws and encodes in a headless Edge or Chrome (BROWSER names another), frame by frame
// from the firmware's own clock: the same film every time, however slow the computer.
import { spawn } from "node:child_process";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { basename, extname, join, resolve, sep } from "node:path";
import { Performer, CHUNK, CHUNKS, FS, MASTER, SECONDS } from "../web/video/score.js";

process.chdir(new URL("..", import.meta.url).pathname.replace(/^\/(\w:)/, "$1"));
mkdirSync("build/video", { recursive: true });
const module = new WebAssembly.Module(readFileSync("build/emu/helios.wasm"));

function audio() {
  const n = CHUNKS * CHUNK, wav = Buffer.alloc(44 + n * 4), p = new Performer(module);
  wav.write("RIFF"); wav.writeUInt32LE(36 + n * 4, 4); wav.write("WAVEfmt ", 8); wav.writeUInt32LE(16, 16);
  wav.writeUInt16LE(1, 20); wav.writeUInt16LE(2, 22); wav.writeUInt32LE(FS, 24); wav.writeUInt32LE(FS * 4, 28);
  wav.writeUInt16LE(4, 32); wav.writeUInt16LE(16, 34); wav.write("data", 36); wav.writeUInt32LE(n * 4, 40);
  let peak = 0;
  for (let c = 0, o = 44; c < CHUNKS; c++) {
    const [l, r] = p.step();
    for (let i = 0; i < CHUNK; i++, o += 4) {
      peak = Math.max(peak, Math.abs(l[i]), Math.abs(r[i]));
      wav.writeInt16LE(Math.round(l[i] * 32767), o); wav.writeInt16LE(Math.round(r[i] * 32767), o + 2);
    }
  }
  writeFileSync("build/video/helios.wav", wav);
  console.log(`build/video/helios.wav: ${n / FS} s, peak ${(20 * Math.log10(peak)).toFixed(1)} dBFS (MASTER ${MASTER})`);
}

const TYPE = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm", ".h": "text/plain" };
function serve() {                              // the repository to the page, what it makes back into build/video
  const root = resolve(".");
  const server = createServer((q, a) => {
    const path = decodeURIComponent(new URL(q.url, "http://x").pathname);
    if (q.method === "POST" && path.startsWith("/out/")) {
      const parts = [];
      q.on("data", (d) => parts.push(d)).on("end", () => { writeFileSync(join("build/video", basename(path)), Buffer.concat(parts)); a.end(); });
      return;
    }
    const file = resolve("." + path);
    if (!file.startsWith(root + sep) || !TYPE[extname(file)] || !existsSync(file)) { a.writeHead(404).end(); return; }
    a.writeHead(200, { "content-type": TYPE[extname(file)] }).end(readFileSync(file));
  });
  return new Promise((r) => server.listen(0, "127.0.0.1", () => r(server)));
}
const BROWSERS = [process.env.BROWSER, "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", "C:/Program Files/Google/Chrome/Application/chrome.exe",
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/google-chrome", "/usr/bin/chromium"];
async function page(url, code) {                // the page opened, code run in it, its result
  const exe = BROWSERS.find((b) => b && existsSync(b));
  if (!exe) throw new Error("no Edge or Chrome found: set BROWSER");
  const dir = mkdtempSync(join(tmpdir(), "helios-video-"));
  const proc = spawn(exe, ["--headless=new", "--remote-debugging-port=0", "--user-data-dir=" + dir, "--no-first-run", "--disable-background-timer-throttling", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
  const port = await new Promise((r, j) => { let s = ""; proc.stderr.on("data", (d) => { const m = /ws:\/\/127\.0\.0\.1:(\d+)/.exec(s += d); if (m) r(m[1]); }); proc.on("exit", () => j(new Error("the browser quit"))); });
  const tab = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((x) => x.type === "page");
  const ws = new WebSocket(tab.webSocketDebuggerUrl), wait = new Map();
  await new Promise((r) => { ws.onopen = r; });
  ws.onmessage = (e) => { const m = JSON.parse(e.data); wait.get(m.id)?.(m); wait.delete(m.id); };
  let id = 0;
  const call = (method, params = {}) => new Promise((r) => { wait.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const run = async (expression) => {
    const { result } = await call("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.exception?.description || result.exceptionDetails.text);
    return result.result.value;
  };
  try {
    await call("Page.navigate", { url });
    for (let i = 0; !(await run("window.ready === true")); i++) { if (i > 100) throw new Error("the page did not start"); await new Promise((r) => setTimeout(r, 200)); }
    return await run(code);
  } finally {
    const gone = new Promise((r) => proc.on("exit", r));
    call("Browser.close"); await gone;
    rmSync(dir, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
  }
}

const arg = process.argv.slice(2), layouts = ["landscape", "portrait"].filter((l) => arg.includes(l) || !arg.some((a) => a === "landscape" || a === "portrait"));
if (arg.includes("--audio")) audio();
else {
  const server = await serve(), url = (l) => `http://127.0.0.1:${server.address().port}/web/video/index.html?layout=${l}`;
  const at = arg.includes("--frame") ? +arg[arg.indexOf("--frame") + 1] : null;
  try {
    await Promise.all(layouts.map(async (l) => {
      const name = l === "portrait" ? "helios-portrait" : "helios";
      if (at !== null) await page(url(l), `frame(${at}, "${name}-frame.png")`);
      else if (arg.includes("--stills")) await page(url(l), `stills(${JSON.stringify(Array.from({ length: 42 }, (_, i) => +(2 + i * (SECONDS - 3) / 41).toFixed(2)))})`);
      else console.log(`build/video/${name}.mp4:`, await page(url(l), `movie("${name}.mp4", 2900000)`));
    }));
  } finally { server.close(); }
}
