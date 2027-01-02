/* The keymap editor: shows lily58.keymap, lets you pick another function for every
 * key and knob, and hands the changes to keymap_editor.py, which commits and pushes
 * them. Opened without that helper the page only shows the keymap. */
"use strict";

const layerTexts = [
  { name: "Basis", title: "Basis", hint: "Normales Tippen. Lower und Raise sind die beiden Daumentasten." },
  { name: "Lower", title: "Lower · Symbole und Ziffernblock", hint: "Aktiv, solange die linke Daumentaste Lower gehalten wird." },
  { name: "Raise", title: "Raise · Navigation und Kürzel", hint: "Aktiv, solange die rechte Daumentaste Raise gehalten wird." },
  { name: "Adjust", title: "Adjust · Bluetooth, Licht und Spiel", hint: "Aktiv, solange Lower und Raise gemeinsam gehalten werden." },
];
const layerName = index => layerTexts[index]?.name ?? `Ebene ${index}`;
const $ = id => document.getElementById(id);
let activeLayer = 0; /* the OLED preview reads it, too */

/* ---------- reading the keymap file ---------- */

function parseKeymap(text) {
  const plain = text.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, found => found.replace(/[^\n]/g, " "));
  const bodyAt = start => {
    for (let at = start, depth = 1; at < plain.length; at++) {
      if (plain[at] === "{") depth++;
      if (plain[at] === "}" && --depth === 0) return plain.slice(start, at);
    }
    return "";
  };
  const node = [...plain.matchAll(/\bkeymap\s*\{/g)].map(m => bodyAt(m.index + m[0].length))
    .find(body => body.includes("zmk,keymap"));
  const cells = (body, name) => {
    const found = new RegExp(`(?<![\\w-])${name}\\s*=\\s*<([^>]*)>`).exec(body);
    return found ? (found[1].match(/&[^&]+/g) ?? []).map(one => one.trim().replace(/\s+/g, " ")) : [];
  };
  return [...(node ?? "").matchAll(/[\w,.+-]+\s*\{([^}]*)\}/g)]
    .map(m => ({ key: cells(m[1], "bindings"), knob: cells(m[1], "sensor-bindings") }))
    .filter(layer => layer.key.length);
}

/* ---------- understanding bindings ---------- */

const keyAlias = new Map(), keySame = new Map(), keyInfo = new Map();
for (const line of zmkKeyTable.trim().split("\n")) {
  const [name, others, same, info] = line.split("|");
  for (const one of [name, ...others.split(" ")]) if (one) keyAlias.set(one, name);
  if (same) keySame.set(name, same);
  keyInfo.set(name, info);
}
const MODS = { LC: "Strg", LS: "Umschalt", LA: "Alt", LG: "Win", RC: "Strg rechts", RS: "Umschalt rechts", RA: "AltGr", RG: "Win rechts" };

/* LS(RA(Q)) -> the modifiers and the key, whatever names were used */
function splitKey(expression) {
  const mods = new Set();
  let found;
  while ((found = /^([LR][SCAG])\((.*)\)$/.exec(expression))) {
    mods.add(found[1]);
    expression = found[2];
  }
  let name = keyAlias.get(expression) ?? expression;
  if (keySame.has(name)) {
    const plain = splitKey(keySame.get(name));
    plain.mods.forEach(mod => mods.add(mod));
    name = plain.name;
  }
  return { mods, name };
}
const joinKey = ({ mods, name }) =>
  Object.keys(MODS).filter(mod => mods.has(mod)).reduceRight((inner, mod) => `${mod}(${inner})`, name);

/* one spelling per function, to compare bindings */
function canonical(binding) {
  const [behavior, ...rest] = binding.trim().split(/\s+/);
  return ["&kp", "&sk", "&kt", "&rot_kp"].includes(behavior)
    ? [behavior, ...rest.map(key => joinKey(splitKey(key)))].join(" ") : [behavior, ...rest].join(" ");
}

const entries = keyCatalog.flatMap(tab => tab.entries.map(([label, binding, info, words]) =>
  ({ tab: tab.id, label, binding, info: info ?? "", words: words ?? "" })));
const known = new Map();
for (const entry of entries) if (!known.has(canonical(entry.binding))) known.set(canonical(entry.binding), entry);
/* everything else ZMK can send, for the last tab */
for (const [name, info] of keyInfo) {
  const binding = `&kp ${name}`;
  if (!known.has(canonical(binding))) {
    const entry = { tab: "all", label: name.replaceAll("_", " "), binding, info, words: name };
    entries.push(entry);
    known.set(canonical(binding), entry);
  }
}
const tabs = [...keyCatalog.map(({ id, title }) => ({ id, title })), { id: "all", title: "Alle weiteren Codes" }];
const knobEntries = knobCatalog.map(([label, binding, info]) => ({ label, binding, info, words: "" }));
const knownKnobs = new Map(knobEntries.map(entry => [canonical(entry.binding), entry]));

/* where long words may break, and what has to be shorter on a key cap */
const capNames = { "Linksklick": "Klick L", "Rechtsklick": "Klick R", "Wiederherstellen": "Wieder\u00ADher\u00ADstellen",
  "Überraschung": "Über\u00ADraschung", "Feststelltaste": "Fest\u00ADstell\u00ADtaste", "Ausschneiden": "Aus\u00ADschneiden",
  "Play/Pause": "Play/\u200BPause", "Wiederholen": "Wieder\u00ADholen", "Tastatur-Neustart": "Neustart", "Unterstrichen": "Unter\u00ADstrichen" };

/* what to print on a key; small, because there is not much room */
function describe(binding) {
  const entry = known.get(canonical(binding));
  if (entry) {
    const small = { shortcuts: entry.info, numbers: entry.binding.includes("KP_") ? "Ziffernblock" : "", game: "Spiel",
      layers: /^&(mo|tog|to|sl) /.test(entry.binding) ? "Ebene" : entry.info.startsWith("rechts") ? "rechts" : "",
      system: { "&bt": "Bluetooth", "&rgb_ug": "Licht", "&out": "Ausgabe" }[entry.binding.split(" ")[0]] ?? entry.info, all: entry.info, signs: entry.label.endsWith("…") ? "tote Taste" : "" };
    const main = capNames[entry.label] ?? entry.label;
    return { main, sub: small[entry.tab] ?? "", info: entry.info, tab: entry.tab, empty: binding === "&trans" };
  }
  const [behavior, ...rest] = binding.split(" ");
  if (behavior === "&kp" && rest.length === 1) {
    const { mods, name } = splitKey(rest[0]);
    const plain = known.get(`&kp ${name}`);
    const held = Object.keys(MODS).filter(mod => mods.has(mod)).map(mod => MODS[mod]).join("+");
    return { main: plain?.label ?? name, sub: held, tab: "shortcuts" };
  }
  if (["&mo", "&to", "&tog", "&sl"].includes(behavior)) return { main: layerName(Number(rest[0])), sub: "Ebene", tab: "layers" };
  return { main: behavior.slice(1), sub: rest.join(" "), tab: "other" };
}
function describeKnob(binding) {
  const entry = knownKnobs.get(canonical(binding));
  if (entry) return { main: entry.label, sub: entry.info };
  const pair = binding.split(" ").slice(1);
  return pair.length === 2 && binding.startsWith("&rot_kp ")
    ? { main: pair.map(key => full(`&kp ${key}`)).join(" / "), sub: "rechts / links drehen" } : { main: binding, sub: "" };
}
function full(binding) {
  const { main, sub, tab } = describe(binding);
  return tab === "shortcuts" && !known.has(canonical(binding)) && sub ? `${sub}+${main}` : main;
}

/* ---------- saved keymap and changes ---------- */

let saved = parseKeymap(keymapSource);
let helper = null; /* what keymap_editor.py told us, or null without it */
const draft = new Map(); /* "layer key index" -> binding */
const idOf = ({ layer, kind, index }) => `${layer} ${kind} ${index}`;
const targetOf = id => {
  const [layer, kind, index] = id.split(" ");
  return { layer: Number(layer), kind, index: Number(index) };
};
const before = ({ layer, kind, index }) => saved[layer]?.[kind][index];
const now = target => draft.get(idOf(target)) ?? before(target);

function keepDraft() {
  try {
    localStorage.setItem("lily58-draft", JSON.stringify([...draft]));
  } catch { /* private window: then only until the page is closed */ }
}
function dropSettled() { /* forget changes that the file already contains */
  for (const [id, binding] of draft) {
    const old = before(targetOf(id));
    if (old === undefined || canonical(old) === canonical(binding)) draft.delete(id);
  }
}
function assign(target, binding) {
  draft.set(idOf(target), binding);
  dropSettled();
  keepDraft();
  renderLayer(activeLayer);
}

/* the key cap is what the base layer has there */
function placeName({ kind, index }) {
  if (kind === "knob") return index ? "Drehregler rechts" : "Drehregler links";
  if (index === 42 || index === 43) return `Mitteltaste ${index === 42 ? "links" : "rechts"}`;
  const { main } = describe(saved[0].key[index]);
  const row = index < 36 ? Math.floor(index / 12) : index < 50 ? 3 : 4;
  const left = index < 36 ? index % 12 < 6 : index < 50 ? index < 42 : index < 54;
  return `${main} (${left ? "links" : "rechts"}, ${row === 4 ? "Daumen" : `Reihe ${row + 1}`})`;
}

/* things that would lock you out of a layer */
function warnings() {
  const at = (layer, index) => now({ layer, kind: "key", index }), found = [];
  const places = (layer, target) => saved[layer].key.map((_, i) => i)
    .filter(i => [`&mo ${target}`, `&tog ${target}`, `&to ${target}`, `&sl ${target}`].includes(at(layer, i)));
  if (saved.length < 4) return found;
  const lower = places(0, 1), raise = places(0, 2);
  if (!lower.length) found.push("Auf Basis führt keine Taste mehr zu Lower.");
  if (!raise.length) found.push("Auf Basis führt keine Taste mehr zu Raise.");
  const open = (layer, spots, target) => spots.some(i => ["&trans", `&mo ${target}`].includes(at(layer, i)));
  const direct = [0, 1, 2].some(layer => places(layer, 3).length);
  if (lower.length && raise.length && !direct && !open(1, raise, 2) && !open(2, lower, 1)) {
    found.push("Adjust ist nicht mehr erreichbar: Lower und Raise müssen auf der jeweils anderen Ebene frei (—) bleiben.");
  }
  return found;
}

/* ---------- the keyboard ---------- */

function keyButton(target) {
  const binding = now(target) ?? "&none", button = document.createElement("button");
  const { main, sub, info, tab, empty } = target.kind === "knob" ? { ...describeKnob(binding), tab: "knob" } : describe(binding);
  const changed = draft.has(idOf(target));
  button.type = "button";
  button.className = [target.kind, empty && "empty", ["layers", "system", "other"].includes(tab) && !empty && "special",
    tab === "game" && "game", main.length > 8 && "long", changed && "changed"].filter(Boolean).join(" ");
  button.title = `${main}${info || sub ? ` · ${info || sub}` : ""}\n${binding}`;
  button.setAttribute("aria-label", `${placeName(target)}: ${main}${sub ? `, ${sub}` : ""}${changed ? ", geändert" : ""}`);
  for (const [name, text] of [["main", main], ["sub", sub]]) {
    const part = document.createElement("span");
    part.className = name;
    part.textContent = text;
    button.append(part);
  }
  if (target.kind === "knob") button.prepend(Object.assign(document.createElement("span"), { className: "where", textContent: placeName(target) }));
  button.addEventListener("click", () => openPicker(target));
  return button;
}

function renderLayer(index) {
  activeLayer = index;
  $("layer-name").textContent = layerTexts[index]?.title ?? layerName(index);
  $("layer-hint").textContent = layerTexts[index]?.hint ?? "";
  const buttons = list => list.map(i => keyButton({ layer: index, kind: "key", index: i }));
  const six = from => Array.from({ length: 6 }, (_, i) => from + i);
  for (const [id, starts] of [["left-keys", [0, 12, 24, 36]], ["right-keys", [6, 18, 30, 44]]]) {
    $(id).replaceChildren(...starts.map((from, rowIndex) => {
      const row = document.createElement("div");
      row.className = "key-row";
      row.style.marginLeft = ["8px", "0", "4px", "8px"][rowIndex];
      row.style.marginRight = ["0", "8px", "4px", "0"][rowIndex];
      row.append(...buttons(six(from)));
      return row;
    }));
  }
  $("center-keys").replaceChildren(...buttons([42, 43]));
  $("left-thumbs").replaceChildren(...buttons([50, 51, 52, 53]));
  $("right-thumbs").replaceChildren(...buttons([54, 55, 56, 57]));
  $("knobs").replaceChildren(...saved[index].knob.map((_, i) => keyButton({ layer: index, kind: "knob", index: i })));
  document.documentElement.dataset.renderedKeys = String(document.querySelectorAll("#keymap-pane .key").length);
  document.documentElement.dataset.renderedLayer = String(index);
  document.querySelectorAll(".layer").forEach(button => {
    const layer = Number(button.dataset.layer), count = [...draft.keys()].filter(id => targetOf(id).layer === layer).length;
    button.setAttribute("aria-pressed", String(layer === index));
    button.textContent = layerName(layer) + (count ? ` · ${count}` : "");
  });
  renderChanges();
}

/* ---------- choosing a function ---------- */

const picker = $("picker");
let choosing = null; /* { target, slot, pair } */
let openTab = "letters";
const held = new Set();
const fold = text => text.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/ß/g, "ss");

function openPicker(target) {
  if (!helper) {
    $("offline").scrollIntoView({ block: "center", behavior: "smooth" });
    $("offline").classList.remove("blink");
    void $("offline").offsetWidth;
    $("offline").classList.add("blink");
    return;
  }
  const binding = now(target);
  const pair = target.kind === "knob" && binding.startsWith("&rot_kp ") ? binding.split(" ").slice(1) : [null, null];
  choosing = { target, slot: null, pair };
  held.clear();
  $("search").value = "";
  const tab = target.kind === "key" ? describe(binding).tab : null;
  openTab = tabs.some(one => one.id === tab) && binding !== "&trans" ? tab : openTab;
  renderPicker();
  picker.showModal();
  $("search").focus();
}

/* best match first: the sign itself, then words that begin with the text */
function search(list, text) {
  const exact = text.trim(), words = fold(exact).split(/\s+/).filter(Boolean);
  if (!words.length) return null;
  const sign = [...exact].length === 1;
  return list.map(entry => {
    const label = fold(entry.label), all = fold(`${entry.label} ${entry.info} ${entry.words} ${entry.binding.replace(/[&()_]/g, " ")}`);
    const parts = all.split(/[\s+:,-]+/), same = entry.label.toLowerCase() === exact.toLowerCase();
    const fits = sign ? same || label === fold(exact) || [...label].length === 3 && label.startsWith(exact) /* dead keys */
      : same || words.every(word => all.includes(word));
    const score = entry.label === exact ? 0 : same ? 1 : label === fold(exact) ? 2 : label.startsWith(fold(exact)) ? 3
      : words.every(word => parts.includes(word)) ? 4 : words.every(word => parts.some(one => one.startsWith(word))) ? 5 : 6;
    return { entry, score: score + (entry.tab === "all" ? 0.5 : 0), fits };
  }).filter(one => one.fits).sort((a, b) => a.score - b.score).slice(0, 120).map(one => one.entry);
}

const withHeld = binding => {
  if (!held.size || !binding.startsWith("&kp ")) return binding;
  const key = splitKey(binding.slice(4));
  held.forEach(mod => key.mods.add(mod));
  return `&kp ${joinKey(key)}`;
};

function choice(entry, current) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = `choice${canonical(withHeld(entry.binding)) === current ? " current" : ""}`;
  button.title = withHeld(entry.binding);
  for (const [name, text] of [["main", entry.label], ["sub", entry.info]]) {
    button.append(Object.assign(document.createElement("span"), { className: name, textContent: text }));
  }
  button.addEventListener("click", () => pick(withHeld(entry.binding)));
  return button;
}

function pick(binding) {
  const { target, slot } = choosing;
  if (slot === null) {
    assign(target, binding);
    picker.close();
    return;
  }
  choosing.pair[slot] = binding.slice(4); /* one direction of a knob */
  choosing.slot = null;
  held.clear();
  $("search").value = "";
  if (choosing.pair.every(Boolean)) {
    assign(target, `&rot_kp ${choosing.pair.join(" ")}`);
  }
  renderPicker();
}

function renderPicker() {
  const { target, slot, pair } = choosing, binding = now(target);
  const knob = target.kind === "knob" && slot === null;
  const shown = knob ? describeKnob(binding) : describe(binding);
  $("picker-title").textContent = `${layerName(target.layer)} · ${placeName(target)}`;
  $("picker-now").textContent = slot === null ? `Jetzt: ${shown.main}${shown.info || shown.sub ? ` · ${shown.info || shown.sub}` : ""}`
    : `Taste für ${slot ? "Linksdrehen" : "Rechtsdrehen"} wählen`;
  $("search").placeholder = knob ? "Suchen, z. B. Lautstärke" : "Suchen: ä, Klammer, Kopieren, Katze …";

  const pool = knob ? knobEntries : slot === null ? entries : entries.filter(entry => entry.binding.startsWith("&kp "));
  const found = search(pool, $("search").value);
  const current = slot === null ? canonical(binding) : "";

  $("picker-tabs").hidden = knob;
  $("picker-tabs").replaceChildren(...tabs.filter(tab => pool.some(entry => entry.tab === tab.id)).map(tab => {
    const button = Object.assign(document.createElement("button"), { type: "button", className: "picker-tab", textContent: tab.title });
    button.setAttribute("role", "tab");
    button.setAttribute("aria-selected", String(!found && tab.id === openTab));
    button.addEventListener("click", () => {
      openTab = tab.id;
      $("search").value = "";
      renderPicker();
      $("choices").scrollTop = 0;
    });
    return button;
  }));

  $("held-keys").replaceChildren(...["LS", "LC", "LA", "RA", "LG"].map(mod => {
    const button = Object.assign(document.createElement("button"), { type: "button", className: "chip", textContent: MODS[mod] });
    button.setAttribute("aria-pressed", String(held.has(mod)));
    button.addEventListener("click", () => {
      held.has(mod) ? held.delete(mod) : held.add(mod);
      renderPicker();
    });
    return button;
  }));

  $("directions").hidden = !knob;
  if (knob) {
    $("directions").replaceChildren(Object.assign(document.createElement("span"), { textContent: "Oder eigene Tasten:" }),
      ...[0, 1].map(side => {
        const button = Object.assign(document.createElement("button"), { type: "button", className: "chip",
          textContent: `${side ? "↺ links" : "↻ rechts"}: ${pair[side] ? full(`&kp ${pair[side]}`) : "wählen"}` });
        button.addEventListener("click", () => {
          choosing.slot = side;
          openTab = "editing";
          $("search").value = "";
          renderPicker();
          $("search").focus();
        });
        return button;
      }));
  }

  const host = $("choices"), list = found ?? (knob ? knobEntries : pool.filter(entry => entry.tab === openTab));
  $("held").hidden = knob || !list.some(entry => entry.binding.startsWith("&kp "));
  host.replaceChildren();
  if (found && !knob) { /* results from all tabs, the best tab first */
    const order = [...new Set(found.map(entry => entry.tab))];
    for (const id of order) {
      host.append(Object.assign(document.createElement("h3"), { textContent: tabs.find(tab => tab.id === id).title }),
        grid(found.filter(entry => entry.tab === id), current));
    }
  } else {
    host.append(grid(list, current));
  }
  if (!list.length) host.append(Object.assign(document.createElement("p"), { className: "hint", textContent: "Nichts gefunden. Versuch es mit einem anderen Wort oder dem Zeichen selbst." }));
  $("undo-key").hidden = !draft.has(idOf(target)) || slot !== null;
}
function grid(list, current) {
  const box = document.createElement("div");
  box.className = "choice-grid";
  box.append(...list.map(entry => choice(entry, current)));
  return box;
}

$("search").addEventListener("input", renderPicker);
$("search").addEventListener("keydown", event => {
  if (event.key === "Enter") {
    event.preventDefault();
    if ($("search").value.trim()) $("choices").querySelector(".choice")?.click();
  } else if (event.key === "Escape") { /* the browser would only empty the field */
    event.preventDefault();
    picker.close();
  } else if (event.key === "ArrowDown") {
    event.preventDefault();
    $("choices").querySelector(".choice")?.focus();
  }
});
$("undo-key").addEventListener("click", () => {
  draft.delete(idOf(choosing.target));
  keepDraft();
  renderLayer(activeLayer);
  picker.close();
});
$("picker-close").addEventListener("click", () => picker.close());
picker.addEventListener("click", event => { if (event.target === picker) picker.close(); });
/* typing into the picker must not feed the pets */
picker.addEventListener("keydown", event => event.stopPropagation());

/* ---------- changes and push ---------- */

let busy = false;

function renderChanges() {
  const list = [...draft].sort(([a], [b]) => a.localeCompare(b, "de", { numeric: true }));
  $("offline").hidden = helper !== null;
  $("changes").hidden = helper === null;
  $("change-count").textContent = list.length ? `${list.length} ${list.length === 1 ? "Änderung" : "Änderungen"}` : "Keine Änderungen";
  $("change-list").replaceChildren(...list.map(([id, binding]) => {
    const target = targetOf(id), name = target.kind === "knob" ? one => describeKnob(one).main : full;
    const item = document.createElement("li"), back = document.createElement("button");
    item.append(Object.assign(document.createElement("span"), { className: "where", textContent: `${layerName(target.layer)} · ${placeName(target)}` }),
      Object.assign(document.createElement("span"), { textContent: `${name(before(target))} → ` }),
      Object.assign(document.createElement("strong"), { textContent: name(binding) }));
    Object.assign(back, { type: "button", className: "chip", textContent: "Zurücknehmen", disabled: busy });
    back.addEventListener("click", () => {
      draft.delete(id);
      keepDraft();
      renderLayer(activeLayer);
    });
    item.append(back);
    return item;
  }));
  const trouble = warnings();
  $("warnings").hidden = !trouble.length;
  $("warnings").textContent = trouble.join(" ");
  const waiting = helper?.ahead ?? 0;
  $("push").disabled = busy || (!list.length && !waiting);
  $("push").textContent = busy ? "Wird gepusht …" : !list.length && waiting ? "Wartende Commits pushen" : "Zu GitHub pushen";
  $("discard").hidden = !list.length;
  $("discard").disabled = busy;
  $("extra").textContent = [
    waiting ? `${waiting} ${waiting === 1 ? "Commit liegt" : "Commits liegen"} noch nur auf diesem PC und ${waiting === 1 ? "geht" : "gehen"} mit.` : "",
    helper?.edited && list.length ? "Die Keymap-Datei hat außerdem Änderungen, die noch nicht im Git sind. Sie gehen mit." : "",
  ].filter(Boolean).join(" ");
}

function say(kind, text, link) {
  const box = $("push-state");
  box.hidden = false;
  box.className = `push-state ${kind}`;
  box.replaceChildren(text);
  if (link) box.append(" ", Object.assign(document.createElement("a"), { href: link[1], textContent: link[0], target: "_blank", rel: "noopener" }));
}

async function loadState() {
  const reply = await fetch("/api/state", { cache: "no-store" });
  const answer = await reply.json();
  if (!reply.ok) throw new Error(answer.error);
  helper = answer;
  saved = parseKeymap(answer.keymap);
  dropSettled();
  keepDraft();
}

async function push() {
  const changes = [...draft].map(([id, binding]) => ({ ...targetOf(id), binding }));
  const notes = changes.map(one => `${layerName(one.layer)}, ${placeName(one)}: ${before(one)} -> ${one.binding}`);
  busy = true;
  renderChanges();
  say("", "Die Änderungen werden gespeichert und hochgeladen …");
  try {
    const reply = await fetch("/api/push", { method: "POST",
      headers: { "Content-Type": "application/json", "X-Editor-Token": helper.token },
      body: JSON.stringify({ base: helper.base, changes, notes }) });
    const answer = await reply.json();
    if (!reply.ok) throw new Error(answer.error);
    await loadState();
    if (!answer.pushed) throw new Error(`Gespeichert, aber noch nicht auf GitHub. ${answer.error}`);
    say("", "Auf GitHub angekommen. Die Firmware wird gebaut, das dauert ein paar Minuten …");
    watchBuild(answer.commit);
  } catch (error) {
    if (!(error instanceof TypeError)) await loadState().catch(() => {}); /* the newest keymap, with the changes still open */
    say("bad", error instanceof TypeError ? "Der Helfer antwortet nicht. Läuft das Fenster „Lily58 Tastatur-Editor“ noch?" : error.message);
  } finally {
    busy = false;
    renderLayer(activeLayer);
  }
}

let watched = "";
async function watchBuild(commit) {
  watched = commit;
  for (let tries = 0; tries < 60 && watched === commit; tries++) {
    await new Promise(done => setTimeout(done, tries ? 20000 : 8000));
    let answer;
    try {
      answer = await (await fetch(`/api/build?commit=${commit}`)).json();
    } catch {
      continue;
    }
    if (watched !== commit) return;
    if (answer.status === "unknown") {
      say("good", "Auf GitHub angekommen. Der Stand des Builds lässt sich gerade nicht abfragen.", ["Auf GitHub ansehen", answer.url]);
      return;
    }
    if (answer.status === "completed") {
      if (answer.result === "success") say("good", "Die Firmware ist fertig. Wenn die rechte Hälfte schon auf dem letzten Stand ist, genügt es, die linke zu flashen.", ["Herunterladen (unten bei „Artifacts“)", answer.url]);
      else say("bad", "Der Build ist fehlgeschlagen. Deine Tastatur ist davon nicht betroffen.", ["Fehler ansehen", answer.url]);
      return;
    }
  }
}

$("push").addEventListener("click", push);
$("discard").addEventListener("click", () => {
  draft.clear();
  keepDraft();
  renderLayer(activeLayer);
});

/* ---------- start ---------- */

document.querySelectorAll(".layer").forEach(button => button.addEventListener("click", () => {
  renderLayer(Number(button.dataset.layer));
  updateOleds();
}));
document.querySelectorAll(".tab").forEach(tab => tab.addEventListener("click", () => {
  document.querySelectorAll(".tab").forEach(item => item.setAttribute("aria-selected", String(item === tab)));
  document.querySelectorAll(".pane").forEach(pane => { pane.hidden = pane.id !== tab.getAttribute("aria-controls"); });
}));

renderLayer(0);
if (location.protocol.startsWith("http")) {
  try {
    for (const [id, binding] of JSON.parse(localStorage.getItem("lily58-draft") ?? "[]")) draft.set(id, binding);
  } catch { /* nothing kept */ }
  loadState().catch(error => say("bad", error.message)).finally(() => renderLayer(activeLayer));
}
