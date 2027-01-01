/* OLED preview of the Lily58 pet. The pet is the firmware's own code
 * (src/lily58_pet.c) compiled to WebAssembly; this file is only the user
 * interface. Rebuild the module with: python config/build_oled_sim.py */
"use strict";

const TICK_MS = 100;
const modeNames = ["KATZE", "CAPY", "FROSCH", "HAMSTER", "BANANE", "TAMA", "CONFIG"];
const petLabels = ["CAT", "CAPY", "FROG", "HAM", "BAN", "TAMA"];
const petNames = ["Katze", "Capy", "Frosch", "Hamster", "Banane", "Tama"];
const actionNames = ["schaut sich um", "läuft", "rennt", "sitzt", "putzt sich", "schläft", "wacht auf",
  "gähnt", "springt", "freut sich", "frisst", "spielt", "tanzt", "tippt mit", "stupst", "lauert"];
const leftHand = new Set(["Escape", "Backquote", "Tab", "CapsLock", "ShiftLeft", "ControlLeft", "AltLeft",
  "MetaLeft", "Space", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "KeyQ", "KeyW", "KeyE", "KeyR",
  "KeyT", "KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyZ", "KeyX", "KeyC", "KeyV", "KeyB"]);
const FG = [233, 242, 238], BG = [5, 8, 11];

const canvases = [document.getElementById("left-oled"), document.getElementById("right-oled")];
const contexts = canvases.map(canvas => canvas.getContext("2d"));
const ui = Object.fromEntries(["host-online", "split-online", "charging", "auto-type", "battery-level",
  "battery-value", "pet-stats"].map(id => [id, document.getElementById(id)]));

let pet = null; /* wasm exports */
let mode = 0, species = 0, autoClock = 0, buttonSide = 0;
const pressed = { left: 0, right: 0, enter: 0, back: 0 };

function step() {
  if (ui["auto-type"].checked) {
    autoClock++;
    if (autoClock % 3 === 0) pressed.left++;
    if (autoClock % 4 === 0) pressed.right++;
  }
  pet.sim_tick(species, Math.min(pressed.left, 15), Math.min(pressed.right, 15), Math.min(pressed.enter, 15),
    Math.min(pressed.back, 15), Number(ui["split-online"].checked), Number(ui["host-online"].checked),
    Number(ui.charging.checked), Number(ui["battery-level"].value));
  pressed.left = pressed.right = pressed.enter = pressed.back = 0;
}

function drawFrame(side) {
  const pixels = new Uint8Array(pet.memory.buffer, pet.sim_frame(side), 32 * 128);
  const image = contexts[side].createImageData(32, 128);
  for (let i = 0; i < pixels.length; i++) {
    const color = pixels[i] ? FG : BG;
    image.data.set([color[0], color[1], color[2], 255], i * 4);
  }
  contexts[side].putImageData(image, 0, 0);
}

/* the status page is drawn by LVGL on the keyboard; this is an approximation */
function drawConfig(side) {
  const ctx = contexts[side], battery = Number(ui["battery-level"].value);
  const text = (value, y) => ctx.fillText(value, 0, y);
  const bar = (y, value) => {
    ctx.fillRect(1, y, 30, 6);
    ctx.clearRect(2, y + 1, 28, 4);
    ctx.fillRect(2, y + 1, Math.floor(28 * value / 100), 4);
  };
  const level = battery ? String(battery).padStart(2, "0") : "--";
  const split = ui["split-online"].checked;
  const lines = side === 0
    ? [ui["host-online"].checked ? "USB" : "BT1-", ["BASE", "LOW", "UPR", "ADJ"][activeLayer], `L${level}`, `R${split ? level : "--"}`]
    : ["RGT", split ? "LINK" : "WAIT", `B${level}`, ui.charging.checked ? "CHRG" : "BATT"];
  ctx.fillStyle = `rgb(${BG})`;
  ctx.fillRect(0, 0, 32, 128);
  ctx.fillStyle = `rgb(${FG})`;
  ctx.font = "8px monospace";
  ctx.textBaseline = "top";
  text("CFG", 1);
  ctx.fillRect(1, 12, 30, 1);
  lines.forEach((line, i) => text(line, 16 + i * 11));
  ctx.fillRect(1, 61, 30, 1);
  text("PET", 65);
  text(petLabels[species], 76);
  text("MOOD", 88);
  bar(99, pet.sim_mood());
  text("ENRG", 108);
  bar(119, pet.sim_energy());
}

function updateOleds() {
  if (!pet) return;
  for (const side of [0, 1]) {
    if (mode === 6) drawConfig(side);
    else drawFrame(side);
    const here = Math.floor(pet.sim_x(side) / 32) === side;
    document.getElementById(side ? "right-caption" : "left-caption").textContent = mode === 6
      ? "Status" : here ? `${petNames[species]} ${actionNames[pet.sim_action(side)]}` : "nebenan";
  }
  ui["pet-stats"].textContent = `Stimmung ${pet.sim_mood()} · Energie ${pet.sim_energy()} · `
    + (ui["split-online"].checked ? "eine gemeinsame Welt" : "Split-Link getrennt, jede Hälfte hat ihr eigenes Tier");
  document.documentElement.dataset.oledMode = String(mode);
}

function chooseMode(next) {
  mode = next;
  if (next < 6) species = next;
  document.querySelectorAll(".mode").forEach(button =>
    button.setAttribute("aria-pressed", String(Number(button.dataset.mode) === mode)));
  updateOleds();
}

function reset() {
  ui["host-online"].checked = ui["split-online"].checked = true;
  ui.charging.checked = ui["auto-type"].checked = false;
  ui["battery-level"].value = "78";
  ui["battery-value"].value = "78%";
  pet.sim_init((Date.now() & 0x7fffffff) | 1);
  chooseMode(0);
  step();
  updateOleds();
}

modeNames.forEach((name, index) => {
  const button = document.createElement("button");
  button.type = "button";
  button.className = "mode";
  button.dataset.mode = index;
  button.textContent = name;
  button.addEventListener("click", () => chooseMode(index));
  document.getElementById("mode-tabs").append(button);
});

document.getElementById("type-step").addEventListener("click", () => {
  buttonSide ^= 1;
  pressed[buttonSide ? "left" : "right"]++;
});
document.getElementById("reset-step").addEventListener("click", reset);
ui["battery-level"].addEventListener("input", () => {
  ui["battery-value"].value = `${ui["battery-level"].value}%`;
});
document.addEventListener("keydown", event => {
  if (event.repeat || document.getElementById("oled-pane").hidden) return;
  if (event.code === "Space" && event.target.tagName !== "BUTTON") event.preventDefault();
  if (event.key === "Enter") pressed.enter++;
  if (event.key === "Backspace") pressed.back++;
  pressed[leftHand.has(event.code) ? "left" : "right"]++;
});

/* ?selftest=1 sets data-selftest on <html>; used to check the page headlessly */
function selfTest() {
  const counts = [...document.querySelectorAll(".layer")].map(button => {
    button.click();
    return Number(document.documentElement.dataset.renderedKeys);
  });
  document.querySelector('[data-layer="0"]').click();
  const lit = side => new Uint8Array(pet.memory.buffer, pet.sim_frame(side), 32 * 128).reduce((a, v) => a + v, 0);
  const seen = [false, false];
  let slept = false, woke = false, frames = true;
  for (let kind = 0; kind < 6; kind++) {
    species = kind;
    for (let t = 0; t < 1500; t++) {
      step();
      seen[pet.sim_x(0) >= 32 ? 1 : 0] = true;
      slept = slept || pet.sim_action(0) === 5;
      frames = frames && lit(0) > 20 && lit(1) > 20;
    }
  }
  pressed.left = 1;
  step();
  woke = pet.sim_action(0) !== 5;
  const ok = counts.every(n => n === 58) && document.querySelectorAll(".mode").length === 7
    && seen[0] && seen[1] && slept && woke && frames;
  document.documentElement.dataset.selftest = ok ? "passed" : JSON.stringify({ counts, seen, slept, woke, frames });
  reset();
}

const query = new URLSearchParams(location.search);
if (query.get("view") === "oled") document.getElementById("tab-oled").click();
if (query.has("layer")) document.querySelector(`.layer[data-layer="${Number(query.get("layer"))}"]`)?.click();

WebAssembly.instantiate(Uint8Array.from(atob(petWasm), c => c.charCodeAt(0))).then(({ instance }) => {
  pet = instance.exports;
  reset();
  if (query.has("mode")) chooseMode(Number(query.get("mode")));
  /* ?ticks=N fast-forwards, handy for screenshots */
  for (let i = Number(query.get("ticks")) || 0; i > 0; i--) step();
  if (query.get("selftest") === "1") selfTest();
  updateOleds();
  window.setInterval(() => {
    step();
    updateOleds();
  }, TICK_MS);
}).catch(error => {
  document.documentElement.dataset.selftest = `error:${error.message}`;
  ui["pet-stats"].textContent = `Vorschau konnte nicht starten: ${error.message}`;
});
