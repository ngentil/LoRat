// SPDX-License-Identifier: AGPL-3.0-or-later
// Puts LoRat's firmware on an ESP32-S3 N16R8 from the browser. The same checks and choices as tools/downloads/flasher/flash.py.
import { ESPLoader, Transport, WebUSBSerialPort } from "./esptool.js";

const APP_AT = 0x10000, TABLE_AT = 0x8000, TABLE_LEN = 0xc00, ESPRESSIF = 0x303a, SLOT_AT = 0xe000, TABLE_END = 0x9000;
// The layout before there was room for two firmwares (up to 0.1.59). Those boards can be updated too
const OLD_TABLE = "e5e0d1c1be36ce41f2aa056dc1057217f85757b2b637930aab238679029cb17b";
const $ = (id) => document.getElementById(id);
const log = (s) => { $("log").textContent += s + "\n"; };
const show = (id) => { for (const s of ["start", "choose", "work", "end"]) $(s).hidden = s !== id; };
let loader, transport, firmware, writing = false;

// A phone's Chrome only reaches a board by WebUSB. A computer's uses Web Serial
const phone = /Android/i.test(navigator.userAgent);
const useUsb = "usb" in navigator && (phone || !("serial" in navigator));
const supported = useUsb || "serial" in navigator;

class Plain extends Error {}           // a message meant for the reader

async function getFirmware() {
  if (firmware) return firmware;
  const get = async (name) => {
    const r = await fetch("firmware/" + name, { cache: "no-cache" });
    if (!r.ok) throw new Plain("The firmware couldn't be downloaded. Check your connection, then try again.");
    return new Uint8Array(await r.arrayBuffer());
  };
  const [full, app, sums] = await Promise.all([get("lorat-esp32s3-n16r8.bin"), get("lorat.bin"), get("SHA256SUMS")]);
  const want = Object.fromEntries(new TextDecoder().decode(sums).trim().split("\n").map((l) => l.trim().split(/\s+\*?/).reverse()));
  for (const [name, data] of [["lorat-esp32s3-n16r8.bin", full], ["lorat.bin", app]]) {
    const got = await sha256(data);
    if (got !== want[name]) throw new Plain("The firmware was damaged on the way. Reload the page and try again.");
  }
  return (firmware = { full, app });
}

const sha256 = async (data) => [...new Uint8Array(await crypto.subtle.digest("SHA-256", data))].map((b) => b.toString(16).padStart(2, "0")).join("");
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

// LoRat's layout is on it already, so the app can be swapped and the settings left alone
async function hasLorat({ full, app }) {
  const table = await loader.readFlash(TABLE_AT, TABLE_LEN);
  if (!same(table, full.slice(TABLE_AT, TABLE_AT + TABLE_LEN)) && (await sha256(table)) !== OLD_TABLE) return false;
  const head = await loader.readFlash(APP_AT, 0x100);
  return same(head.slice(0x30, 0x70), app.slice(0x30, 0x70));
}

// An update, in an order that leaves a board that starts if the power goes between two parts: the firmware, then which firmware to start, then the
// layout and the startup program. The settings are between them and aren't touched
const parts = ({ full, app }) => [
  { data: app, address: APP_AT }, { data: full.slice(SLOT_AT, APP_AT), address: SLOT_AT },
  { data: full.slice(TABLE_AT, TABLE_END), address: TABLE_AT }, { data: full.slice(0, TABLE_AT), address: 0 },
];

async function disconnect(restart = false) {             // restart: or the board sits waiting for a flasher, with its light off
  if (restart) try { await loader?.after("hard_reset"); } catch (e) { log(String(e)); }     // it drops off USB as it restarts
  try { await transport?.disconnect(); } catch (e) { log(String(e)); }
  loader = transport = undefined;
}

function finish(ok, text, next = "") {
  writing = false;
  $("result").textContent = text;
  $("result").className = ok ? "good" : "bad";
  $("next").textContent = next;
  $("again").textContent = ok ? "Do another board" : "Try again";
  show("end");
}

async function failed(e) {
  log(e?.stack || String(e));
  const wasWriting = writing;
  await disconnect(e instanceof Plain);
  if (e instanceof Plain) return finish(false, e.message);
  if (wasWriting) return finish(false, "The install didn't finish.", "The board may not start until it does. Hold BOOT, tap RST, let go of BOOT, then try again.");
  finish(false, "Couldn't talk to the board.", "Close anything else that's using it. Or hold BOOT, tap RST, let go of BOOT, then try again.");
}

async function connect() {
  let port;
  try {
    port = useUsb ? await WebUSBSerialPort.requestPort() : await navigator.serial.requestPort({ filters: [{ usbVendorId: ESPRESSIF }] });
  } catch (e) {
    if (e.name === "NotFoundError") return;              // they closed the list without picking one
    return failed(e);
  }
  $("doing").textContent = "Looking at the board...";
  $("bar").removeAttribute("value");
  show("work");
  try {
    const fw = await getFirmware();
    transport = new Transport(useUsb ? port.asSerialPort() : port, false);
    loader = new ESPLoader({ transport, baudrate: 115200, romBaudrate: 115200, terminal: { clean() {}, writeLine: log, write: log } });
    await loader.main();
    if (loader.chip.CHIP_NAME !== "ESP32-S3") throw new Plain("This isn't an ESP32-S3. LoRat needs an ESP32-S3 N16R8.");
    const flash = await loader.detectFlashSize();
    if (flash !== "16MB") throw new Plain(`This board has ${flash || "an unknown amount"} of flash. LoRat needs an ESP32-S3 N16R8, with 16 MB.`);
    const features = String(await loader.chip.getChipFeatures(loader));
    if (!/PSRAM 8MB/.test(features)) throw new Plain("This board doesn't show 8 MB of PSRAM. LoRat needs an ESP32-S3 N16R8.");
    const lorat = await hasLorat(fw);
    $("found").textContent = lorat ? "This board already has LoRat on it." : "Found an ESP32-S3 N16R8. It doesn't have LoRat on it yet.";
    $("canUpdate").hidden = !lorat;
    $("sure").checked = false;
    $("fresh").disabled = true;
    show("choose");
  } catch (e) { await failed(e); }
}

async function install(fresh) {
  $("doing").textContent = fresh ? "Wiping the board. This can take a minute..." : "Updating...";
  $("bar").removeAttribute("value");
  show("work");
  writing = true;
  try {
    const fw = await getFirmware(), list = fresh ? [{ data: fw.full, address: 0 }] : parts(fw);
    const size = list.reduce((n, p) => n + p.data.length, 0), before = (i) => list.slice(0, i).reduce((n, p) => n + p.data.length, 0);
    await loader.writeFlash({
      fileArray: list,
      flashMode: "keep", flashFreq: "keep", flashSize: "keep", eraseAll: fresh, compress: true,
      reportProgress: (i, done, total) => { $("doing").textContent = done < total ? "Installing..." : "Checking it..."; $("bar").value = (100 * (before(i) + (list[i].data.length * done) / total)) / size; },
    });                                                  // it reads the flash back and compares: it throws if they differ
  } catch (e) { return failed(e); }
  writing = false;
  await disconnect(true);
  finish(true, fresh ? "Installed and checked." : "Updated and checked. Its settings are still there.",
    "If the board's light stays off, press RST." + (fresh ? " Then set it up with the LoRat app." : ""));
}

$("unsupported").hidden = supported;
$("start").hidden = !supported;
$("connect").onclick = connect;
$("update").onclick = () => install(false);
$("fresh").onclick = () => install(true);
$("sure").onchange = () => { $("fresh").disabled = !$("sure").checked; };
$("stop").onclick = async () => { await disconnect(true); show("start"); };
$("again").onclick = () => show("start");
addEventListener("beforeunload", (e) => { if (writing) e.preventDefault(); });
fetch("firmware/VERSION", { cache: "no-cache" }).then((r) => (r.ok ? r.text() : "")).then((v) => { if (v) $("version").textContent = `Firmware ${v.trim()}.`; }).catch(() => {});
