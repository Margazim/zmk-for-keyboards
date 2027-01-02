/* OLED preview of the Lily58 pets. The pets are the firmware's own code
 * (src/lily58_pet*.c) compiled to WebAssembly; this file is only the user
 * interface. Rebuild the module with: python config/build_oled_sim.py */
"use strict";

const TICK_MS = 100;
const petNames = ["Katze", "Capy", "Frosch", "Hamster", "Banane", "Tama", "Hund", "Hase", "Pinguin", "Axolotl",
  "Papagei", "Betta"];
const petLabels = ["CAT", "CAPY", "FROG", "HAM", "BAN", "TAMA", "DOG", "BUN", "PING", "AXO", "ARA", "FISH"];
/* the parameters of &oled_action, see enum lp_command */
const petCommands = [0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 22, 23];
const STATUS = 6;
const playCommands = [["Füttern", 11], ["Streicheln", 12], ["Ball", 13], ["Spielen", 14], ["Rufen", 15],
  ["Party", 16], ["Überraschung", 24], ["Verstecken", 25], ["Festhalten", 26], ["Schlafen/Wecken", 17],
  ["Status", STATUS]];
const STROKE = 12;
/* what the pets notice of your work, see enum lp_work */
const workCommands = [["Strg+S", 0], ["Strg+Z", 1], ["Strg+C", 2], ["Strg+X", 3], ["Strg+V", 4], ["Druck", 5],
  ["Lauter", 6], ["Leiser", 7], ["Stumm", 8], ["Musik", 9], ["Feststelltaste", 10], ["Strg+Y", 11], ["Strg+F", 12],
  ["Strg+A", 13], ["Strg+N", 14], ["Strg+W", 15], ["Strg+P", 16], ["Strg+Enter", 17], ["Alt+Tab", 18], ["Win+L", 19],
  ["Win+D", 20], ["Strg +", 21], ["Strg −", 22], ["Esc", 23]];
const natureCommands = [["Blitzschlag", 0], ["Erdbeben", 1], ["Sternschnuppen", 2], ["Polarlicht", 3], ["Wirbelwind", 4]];
/* what the keyboard would send for a key of this PC: HID code and modifiers */
const hidSigns = { " ": [0x2C], ".": [0x37], ",": [0x36], "-": [0x2D], "!": [0x1E, 2], "?": [0x38, 2], ":": [0x33, 2], ";": [0x33],
  "(": [0x26, 2], ")": [0x27, 2], "<": [0x36, 2], "ä": [0x14, 0x40], "ö": [0x13, 0x40], "ü": [0x1C, 0x40], "ß": [0x16, 0x40] };
const hidKeys = { Enter: 0x28, Escape: 0x29, Backspace: 0x2A, Tab: 0x2B, CapsLock: 0x39, F4: 0x3D, PrintScreen: 0x46, Delete: 0x4C };
function hid(event) {
  const held = (event.ctrlKey && !event.getModifierState("AltGraph") ? 1 : 0) | (event.altKey && !event.ctrlKey ? 4 : 0) | (event.metaKey ? 8 : 0);
  const key = event.key.toLowerCase(), shift = event.shiftKey ? 2 : 0;
  if (event.key in hidKeys) return [hidKeys[event.key], held | shift];
  if (key in hidSigns) return [hidSigns[key][0], held | (hidSigns[key][1] ?? 0)];
  if (/^[a-z]$/.test(key)) return [0x04 + key.charCodeAt(0) - 97, held | shift];
  if (/^[0-9]$/.test(key)) return [key === "0" ? 0x27 : 0x1D + Number(key), held];
  return null;
}
const laserCommands = [["◀", 20], ["▲", 18], ["▼", 19], ["▶", 21]];
const laserKeys = { ArrowUp: 18, ArrowDown: 19, ArrowLeft: 20, ArrowRight: 21 };
const actionNames = ["schaut", "läuft", "rennt", "sitzt", "putzt sich", "schläft", "wacht auf", "gähnt",
  "springt", "freut sich", "frisst", "spielt", "tanzt", "tippt mit", "stupst", "lauert", "genießt", "faulenzt",
  "macht ein Nickerchen", "rutscht", "buddelt", "schüttelt sich", "winkt", "posiert", "hält sich die Ohren zu",
  "streckt sich", "versteckt sich", "schaut nach oben", "ruft", "macht Blasen"];
const places = ["Wiese", "Strand", "Wald", "Wohnzimmer"];
/* the betta's tank by the position of the camera */
const waterAt = cam => cam < 64 ? "Wasserpflanzen" : cam < 128 ? "Riff" : "Wrack";
const weathers = ["klar", "Regen", "Schnee", "Wind", "Gewitter", "Regenbogen", "Nebel"];
const visitors = ["", "Igel", "Entenfamilie", "Maulwurf", "Gespenst", "UFO", "Schnecke", "Sternschnuppe",
  "Heißluftballon", "Vogelschwarm", "Eisenbahn", "Fischschwarm", "Schildkröte", "U-Boot", "Papierflieger", "Wirbelwind"];
const SLEEPING = 5, TYPING = 13;
const leftHand = new Set(["Escape", "Backquote", "Tab", "CapsLock", "ShiftLeft", "ControlLeft", "AltLeft",
  "MetaLeft", "Space", "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "KeyQ", "KeyW", "KeyE", "KeyR",
  "KeyT", "KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyZ", "KeyX", "KeyC", "KeyV", "KeyB"]);
const FG = [233, 242, 238], BG = [5, 8, 11];

const canvases = [document.getElementById("left-oled"), document.getElementById("right-oled")];
const contexts = canvases.map(canvas => canvas.getContext("2d"));
const ui = Object.fromEntries(["host-online", "profile", "split-online", "charging", "auto-type",
  "battery-level", "battery-value", "pet-stats"].map(id => [id, document.getElementById(id)]));

let pet = null; /* wasm exports */
let autoClock = 0, buttonSide = 0, steer = 0, stroking = false;
const pressed = { left: 0, right: 0, enter: 0, back: 0 };

function step() {
  if (ui["auto-type"].checked) {
    autoClock++;
    if (autoClock % 3 === 0) pressed.left++;
    if (autoClock % 4 === 0) pressed.right++;
  }
  const usb = ui.charging.checked;
  const flags = (ui["split-online"].checked ? 1 : 0) | (usb || ui["host-online"].checked ? 2 : 0)
    | (usb ? 4 | 8 : 0) | (stroking ? 16 : 0);
  pet.sim_tick(Math.min(pressed.left, 15), Math.min(pressed.right, 15), Math.min(pressed.enter, 15),
    Math.min(pressed.back, 15), steer, flags, Number(ui.profile.value), Number(ui["battery-level"].value));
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

function petsOn(side) {
  const present = pet.sim_present(side);
  return [0, 1, 2].filter(slot => present & (1 << slot));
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
  const output = ui.charging.checked ? "USB" : `BT${Number(ui.profile.value) + 1}${ui["host-online"].checked ? "+" : "-"}`;
  const lines = side === 0
    ? [output, ["BASE", "LOW", "UPR", "ADJ"][activeLayer], `L${level}`, `R${split ? level : "--"}`]
    : ["RGT", split ? "LINK" : "WAIT", `B${level}`, ui.charging.checked ? "CHRG" : "BATT"];
  ctx.fillStyle = `rgb(${BG})`;
  ctx.fillRect(0, 0, 32, 128);
  ctx.fillStyle = `rgb(${FG})`;
  ctx.font = "8px monospace";
  ctx.textBaseline = "top";
  text(`LV${String(pet.sim_back(side, 3)).padStart(2, "0")}`, 1);
  if (pet.sim_hold()) ctx.fillRect(27, 3, 4, 4);
  ctx.fillRect(1, 12, 30, 1);
  lines.forEach((line, i) => text(line, 16 + i * 11));
  ctx.fillRect(1, 61, 30, 1);
  petsOn(side).forEach((slot, i) => text(petLabels[pet.sim_species(side, slot)], 64 + i * 9));
  text("MOOD", 92);
  bar(101, pet.sim_mood());
  text("ENRG", 109);
  bar(119, pet.sim_energy());
}

function updateOleds() {
  if (!pet) return;
  for (const side of [0, 1]) {
    if (pet.sim_status(side)) drawConfig(side);
    else drawFrame(side);
    const here = petsOn(side).filter(slot => Math.floor(pet.sim_x(side, slot) / 32) === side)
      .map(slot => `${petNames[pet.sim_species(side, slot)]} ${actionNames[pet.sim_action(side, slot)]}`);
    document.getElementById(side ? "right-caption" : "left-caption").textContent =
      pet.sim_status(side) ? "Status" : here.join(" · ") || "nebenan";
  }
  const home = petsOn(0).map(slot => pet.sim_species(0, slot));
  document.querySelectorAll(".mode").forEach(button =>
    button.setAttribute("aria-pressed", String(home.includes(Number(button.dataset.species)))));
  const [place, weather, hour, garden, visitor] = [0, 1, 2, 3, 4].map(what => pet.sim_back(0, what));
  const time = hour < 4 ? "Morgen" : hour < 38 ? "Tag" : hour < 42 ? "Abend" : "Nacht";
  const wet = home.includes(11);
  ui["pet-stats"].textContent = `${wet ? waterAt(pet.sim_cam(0)) : places[place]}${pet.sim_trip(-1) ? " (auf Ausflug)" : ""} · ${time} · ${weathers[weather]}`
    + (visitor ? ` · zu Besuch: ${visitors[visitor]}` : "") + ` · Garten Stufe ${garden}`
    + ` · Stimmung ${pet.sim_mood()} · Energie ${pet.sim_energy()} · ${pet.sim_hold() ? "Gruppe festgehalten" : "Tiere kommen und gehen"} · `
    + (ui["split-online"].checked ? "eine gemeinsame Welt" : "Split-Link getrennt, jede Hälfte hat ihre eigene Welt");
}

function command(value) {
  pet.sim_command(value);
  step();
  updateOleds();
}

function reset() {
  ui["host-online"].checked = ui["split-online"].checked = true;
  ui.charging.checked = ui["auto-type"].checked = false;
  ui.profile.value = "0";
  ui["battery-level"].value = "78";
  ui["battery-value"].value = "78%";
  steer = 0;
  pet.sim_init((Date.now() & 0x7fffffff) | 1);
  step();
  updateOleds();
}

function addButton(host, label, className) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = className;
  button.textContent = label;
  document.getElementById(host).append(button);
  return button;
}

petNames.forEach((name, index) => {
  const button = addButton("mode-tabs", name, "mode");
  button.dataset.species = index;
  button.addEventListener("click", () => command(petCommands[index]));
});
playCommands.forEach(([label, value]) => {
  const button = addButton("pet-actions", label, "action");
  if (value !== STROKE) {
    button.addEventListener("click", () => command(value));
    return;
  }
  /* keep it pressed for a long cuddle */
  button.addEventListener("pointerdown", () => { stroking = true; command(value); });
  ["pointerup", "pointerleave", "pointercancel"].forEach(type =>
    button.addEventListener(type, () => { stroking = false; }));
});
workCommands.forEach(([label, bit]) => {
  addButton("work-actions", label, "action").addEventListener("click", () => {
    pet.sim_work(1 << bit);
    step();
    updateOleds();
  });
});
natureCommands.forEach(([label, what]) => {
  addButton("nature-actions", label, "action").addEventListener("click", () => {
    pet.sim_nature(what);
    step();
    updateOleds();
  });
});
document.getElementById("garden-level").addEventListener("change", event => {
  pet.sim_typed(Number(event.target.value));
});
document.getElementById("world-place").addEventListener("change", setWorld);
document.getElementById("world-weather").addEventListener("change", setWorld);
document.getElementById("world-hour").addEventListener("change", setWorld);
function setWorld() {
  pet.sim_scene(...["world-place", "world-weather", "world-hour"].map(id => Number(document.getElementById(id).value)));
  step();
  updateOleds();
}
laserCommands.forEach(([label, value]) => {
  const button = addButton("pet-actions", label, "action laser");
  const bit = 1 << (value - 18);
  button.setAttribute("aria-label", `Laserpointer ${label}`);
  button.addEventListener("pointerdown", () => { steer |= bit; command(value); });
  ["pointerup", "pointerleave", "pointercancel"].forEach(type =>
    button.addEventListener(type, () => { steer &= ~bit; }));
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
  if (event.target.tagName === "SELECT" || event.target.type === "range") return;
  if (event.code in laserKeys) {
    event.preventDefault();
    steer |= 1 << (laserKeys[event.code] - 18);
    command(laserKeys[event.code]);
    return;
  }
  if (event.code === "Space" && event.target.tagName !== "BUTTON") event.preventDefault();
  const sent = hid(event);
  if (sent) pet.sim_key(7, ...sent);
  if (event.key === "Enter") pressed.enter++;
  if (event.key === "Backspace") pressed.back++;
  pressed[leftHand.has(event.code) ? "left" : "right"]++;
});
document.addEventListener("keyup", event => {
  if (event.code in laserKeys) steer &= ~(1 << (laserKeys[event.code] - 18));
});

/* ?selftest=1 sets data-selftest on <html>; used to check the page headlessly */
function selfTest() {
  const counts = [...document.querySelectorAll(".layer")].map(button => {
    button.click();
    return Number(document.documentElement.dataset.renderedKeys);
  });
  document.querySelector('[data-layer="0"]').click();
  const lit = side => new Uint8Array(pet.memory.buffer, pet.sim_frame(side), 32 * 128).reduce((a, v) => a + v, 0);
  const run = (ticks, each) => {
    for (let t = 0; t < ticks; t++) {
      step();
      each?.(t);
    }
  };
  const seen = [false, false];
  let frames = true, games = 0, crowd = 0, mirrored = true;
  for (const value of petCommands) {
    pet.sim_command(value);
    run(700, () => {
      for (const slot of petsOn(0)) seen[pet.sim_x(0, slot) >= 32 ? 1 : 0] = true;
      if (pet.sim_game()) games++;
      frames = frames && lit(0) > 20 && lit(1) > 20;
      mirrored = mirrored && pet.sim_present(0) === pet.sim_present(1);
    });
    crowd = Math.max(crowd, petsOn(0).length);
  }
  run(3200);
  const slept = petsOn(0).every(slot => pet.sim_action(0, slot) === SLEEPING);
  ui["auto-type"].checked = true;
  let early = 0, late = 0;
  run(900, t => {
    const typing = petsOn(0).some(slot => pet.sim_action(0, slot) === TYPING);
    if (typing) t < 320 ? early++ : late++;
  });
  ui["auto-type"].checked = false;
  /* every place in every weather, with every visitor */
  let worlds = true, trips = 0;
  for (let i = 0; i < 24; i++) {
    pet.sim_scene(i % 4, i % 6, (i * 11) % 64);
    pet.sim_visit(1 + i % 13, i % 4);
    pet.sim_work(1 << (i % 11));
    run(60);
    worlds = worlds && lit(0) > 20 && lit(1) > 20 && pet.sim_back(0, 0) === i % 4 && pet.sim_back(1, 0) === i % 4;
  }
  /* every word and every natural event */
  for (let i = 0; i < 5; i++) {
    pet.sim_nature(i);
    run(40);
  }
  for (let i = 0; pet.sim_letter(i, 0) > 0; i++) {
    pet.sim_word(i);
    run(3);
  }
  run(200);
  /* an outing through the whole map, and a swim through the tank */
  const wetNow = petsOn(0).some(slot => pet.sim_species(0, slot) === 11);
  if (wetNow) pet.sim_command(23);
  pet.sim_scene(3, 0, 20);
  run(20);
  if (pet.sim_trip(1)) trips++;
  run(500, () => { worlds = worlds && pet.sim_cam(0) === pet.sim_cam(1) && lit(0) > 20 && lit(1) > 20; });
  worlds = worlds && trips === 1 && pet.sim_cam(0) === 288 && pet.sim_trip(-1) === 0;
  const ok = counts.every(n => n === 58) && document.querySelectorAll(".mode").length === 12
    && seen[0] && seen[1] && frames && mirrored && crowd === 3 && games > 100 && slept && early > 150 && late === 0 && worlds;
  document.documentElement.dataset.selftest = ok ? "passed"
    : JSON.stringify({ counts, seen, frames, mirrored, crowd, games, slept, early, late, worlds });
  reset();
}

const query = new URLSearchParams(location.search);
if (query.get("view") === "oled") document.getElementById("tab-oled").click();
if (query.has("layer")) document.querySelector(`.layer[data-layer="${Number(query.get("layer"))}"]`)?.click();

WebAssembly.instantiate(Uint8Array.from(atob(petWasm), c => c.charCodeAt(0))).then(({ instance }) => {
  pet = instance.exports;
  reset();
  /* ?cmd=7,8&ticks=N presses keys and fast-forwards, handy for screenshots */
  (query.get("cmd") || "").split(",").filter(Boolean).forEach(value => pet.sim_command(Number(value)));
  for (let i = Number(query.get("ticks")) || 0; i > 0; i--) step();
  if (query.get("selftest") === "1") selfTest();
  step();
  updateOleds();
  window.setInterval(() => {
    step();
    updateOleds();
  }, TICK_MS);
}).catch(error => {
  document.documentElement.dataset.selftest = `error:${error.message}`;
  ui["pet-stats"].textContent = `Vorschau konnte nicht starten: ${error.message}`;
});
