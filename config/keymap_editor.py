#!/usr/bin/env python3
"""Local helper of the keymap editor (lily58-guide.html).

Serves the page on this computer only, reads config/lily58.keymap and, when the
button on the page is pressed, writes the changed keys, commits exactly that and
pushes it with the git login that is already set up. Start it by double clicking
Tastatur-Editor.cmd, or with: python config/keymap_editor.py
"""

import argparse
import hashlib
import http.server
import json
import pathlib
import re
import secrets
import subprocess
import sys
import threading
import urllib.error
import urllib.request
import webbrowser

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent
KEYMAP = HERE / "lily58.keymap"
COPY = HERE / "lily58_keymap_data.js"  # so that the page also works without the helper
PAGE = "lily58-guide.html"
STATIC = {
    PAGE: "text/html",
    "lily58_keymap_catalog.js": "text/javascript",
    "lily58_keymap_editor.js": "text/javascript",
    "lily58_oled_wasm.js": "text/javascript",
    "lily58_oled_sim.js": "text/javascript",
}
TOKEN = secrets.token_urlsafe(24)  # only our own page can read it
LOCK = threading.Lock()
KEYS = 58


class Problem(Exception):
    """Something the person at the page should read, in German."""


# ---------- the keymap file ----------


def read_keymap():
    return KEYMAP.read_bytes().decode("utf-8")


def fingerprint(text):
    return hashlib.sha256(text.replace("\r\n", "\n").encode("utf-8")).hexdigest()[:16]


def blank_comments(text):
    """Comments become spaces: every position stays the same."""
    return re.sub(
        r"/\*.*?\*/|//[^\n]*",
        lambda m: re.sub(r"[^\r\n]", " ", m.group()),
        text,
        flags=re.S,
    )


def block(text, start):
    """The body of the node whose opening brace is at start - 1."""
    depth = 1
    for at in range(start, len(text)):
        depth += {"{": 1, "}": -1}.get(text[at], 0)
        if depth == 0:
            return start, at
    raise Problem("Die Keymap-Datei ist beschädigt: eine geschweifte Klammer fehlt.")


def parse(text):
    """Where every binding of every layer stands: [{keys: [(from, to)], knobs: [...]}]"""
    plain = blank_comments(text)
    for node in re.finditer(r"\bkeymap\s*\{", plain):
        start, end = block(plain, node.end())
        if "zmk,keymap" in plain[start:end]:
            break
    else:
        raise Problem("In der Keymap-Datei fehlt der Abschnitt „keymap“.")

    layers, at = [], start
    child = re.compile(r"(?:\w+\s*:\s*)?[\w,.+-]+\s*\{")
    while True:
        found = child.search(plain, at, end)
        if not found:
            break
        inner, outer = block(plain, found.end())
        layer = {"keys": [], "knobs": []}
        for name, kind in (("bindings", "keys"), ("sensor-bindings", "knobs")):
            cells = re.compile(r"(?<![\w-])" + name + r"\s*=\s*<([^>]*)>").search(plain, inner, outer)
            if cells:
                for one in re.finditer(r"&[^&]+", cells.group(1)):
                    first = cells.start(1) + one.start()
                    layer[kind].append((first, first + len(one.group().rstrip())))
        if len(layer["keys"]) != KEYS:
            raise Problem(f"Ebene {len(layers)} hat {len(layer['keys'])} statt {KEYS} Tasten.")
        layers.append(layer)
        at = outer + 1
    if not layers:
        raise Problem("In der Keymap-Datei stehen keine Ebenen.")
    return layers


def names_of(text, section):
    """Labels defined in the macros or behaviors section."""
    plain = blank_comments(text)
    found = re.search(r"(?<![\w-])" + section + r"\s*\{", plain)
    if not found:
        return set()
    start, end = block(plain, found.end())
    return set(re.findall(r"(\w+)\s*:\s*[\w-]+\s*\{", plain[start:end]))


# ---------- what may be assigned ----------


def key_names():
    catalog = (HERE / "lily58_keymap_catalog.js").read_text(encoding="utf-8")
    names = set()
    for line in re.findall(r"^([A-Z0-9_]+\|[A-Z0-9_ ]*)\|", catalog, flags=re.M):
        names.update(re.split(r"[| ]+", line.strip("| ")))
    return names


SIMPLE = {"trans", "none", "caps_word", "key_repeat", "gresc", "sys_reset", "bootloader"}
LAYER = {"mo", "to", "tog", "sl"}
CHOICES = {
    "mkp": {"MB1", "MB2", "MB3", "MB4", "MB5"},
    "msc": {"SCRL_UP", "SCRL_DOWN", "SCRL_LEFT", "SCRL_RIGHT"},
    "mmv": {"MOVE_UP", "MOVE_DOWN", "MOVE_LEFT", "MOVE_RIGHT"},
    "out": {"OUT_TOG", "OUT_USB", "OUT_BLE"},
    "bt": {"BT_CLR", "BT_CLR_ALL", "BT_NXT", "BT_PRV"}
    | {f"{what} {n}" for what in ("BT_SEL", "BT_DISC") for n in range(5)},
    "rgb_ug": {"RGB_" + x for x in "TOG ON OFF HUI HUD SAI SAD BRI BRD SPI SPD EFF EFR".split()},
}
INCLUDES = {"out": "dt-bindings/zmk/outputs.h"}


def check(binding, kind, text, layers, names):
    """Return the tidy binding, or refuse anything the firmware would not build."""
    binding = " ".join(str(binding).split())
    wrong = Problem(f"„{binding[:60]}“ ist keine gültige Belegung.")
    found = re.fullmatch(r"&(\w+)((?: [\w()]+)*)", binding)
    if not found:
        raise wrong
    behavior, rest = found.group(1), found.group(2).strip()

    def key(expression):
        nested = re.fullmatch(r"((?:[LR][SCAG]\()*)([A-Z0-9_]+)(\)*)", expression)
        return bool(nested) and nested.group(1).count("(") == len(nested.group(3)) and nested.group(2) in names

    if kind == "knob":
        pair = rest.split()
        good = (
            (behavior == "rot_kp" and len(pair) == 2 and all(map(key, pair)))
            or (behavior == "rot_msc" and len(pair) == 2 and set(pair) <= CHOICES["msc"])
            or (behavior == "rot_mmv" and len(pair) == 2 and set(pair) <= CHOICES["mmv"])
            or (behavior in {"enc_noop", "laser_x", "laser_y"} and not rest)
        )
        good = good and behavior in names_of(text, "behaviors")
    elif behavior in {"kp", "sk", "kt"}:
        good = key(rest)
    elif behavior in LAYER:
        good = rest.isdigit() and int(rest) < layers
    elif behavior in CHOICES:
        good = rest in CHOICES[behavior]
    elif behavior == "oled_action":
        good = bool(re.fullmatch(r"(PET|LASER)_\w+", rest)) and bool(
            re.search(r"^#define\s+" + rest + r"\s", text, flags=re.M)
        )
    else:
        good = not rest and (behavior in SIMPLE or behavior in names_of(text, "macros"))
    if not good:
        raise wrong
    return binding


def apply(text, changes):
    """The keymap with the changes in place, everything else untouched."""
    layers, names, edits = parse(text), key_names(), {}
    for change in changes:
        try:
            layer, kind, index = int(change["layer"]), change["kind"], int(change["index"])
            spot = layers[layer]["knobs" if kind == "knob" else "keys"][index]
            if layer < 0 or index < 0 or kind not in ("key", "knob"):
                raise IndexError
        except (KeyError, IndexError, TypeError, ValueError):
            raise Problem("Diese Taste gibt es nicht. Bitte die Seite neu laden.") from None
        edits[spot] = check(change.get("binding", ""), kind, text, len(layers), names)

    for (first, last), new in sorted(edits.items(), reverse=True):
        gap = len(text[last:]) - len(text[last:].lstrip(" "))
        if gap and text[last + gap : last + gap + 1] == "&":  # keep the columns in line
            pad = max(1, gap - (len(new) - (last - first)))
            text = text[:first] + new + " " * pad + text[last + gap :]
        else:
            text = text[:first] + new + text[last:]
    for behavior, header in INCLUDES.items():
        if re.search(rf"&{behavior}\b", blank_comments(text)) and header not in text:
            end = [m.end() for m in re.finditer(r"^#include[^\r\n]*", text, flags=re.M)][-1]
            line = "\r\n" if "\r\n" in text else "\n"
            text = text[:end] + f"{line}#include <{header}>" + text[end:]
    parse(text)  # still in one piece?
    return text


def copy_for_page(text):
    return (
        "/* A copy of lily58.keymap for opening the page without the helper. Written by\n"
        " * keymap_editor.py whenever it saves, or with: python config/keymap_editor.py --sync */\n"
        f"const keymapSource = {json.dumps(text.replace(chr(13) + chr(10), chr(10)), ensure_ascii=False)};\n"
    )


def write_copy(text):
    COPY.write_text(copy_for_page(text), encoding="utf-8", newline="\n")


# ---------- git ----------


def git(*args, timeout=60, check=True):
    try:
        done = subprocess.run(
            ["git", *args],
            cwd=REPO,
            capture_output=True,
            timeout=timeout,
            env={**__import__("os").environ, "GIT_TERMINAL_PROMPT": "0"},
        )
    except FileNotFoundError:
        raise Problem("Git wurde nicht gefunden.") from None
    except subprocess.TimeoutExpired:
        raise Problem(f"„git {args[0]}“ hat zu lange gedauert. Ist das Internet erreichbar?") from None
    out = done.stdout.decode("utf-8", "replace").strip()
    if check and done.returncode:
        raise Problem(f"„git {args[0]}“ ist fehlgeschlagen: {done.stderr.decode('utf-8', 'replace').strip()[-600:]}")
    return out if check else (done.returncode, out)


def branch():
    name = git("rev-parse", "--abbrev-ref", "HEAD")
    if name == "HEAD":
        raise Problem("Git ist gerade auf keinem Branch.")
    return name


def distance(name):
    """Commits only here, commits only on GitHub."""
    code, out = git("rev-list", "--left-right", "--count", f"HEAD...origin/{name}", check=False)
    return tuple(map(int, out.split())) if code == 0 else (0, 0)


def web_address():
    found = re.search(r"github\.com[:/]([\w.-]+)/([\w.-]+?)(?:\.git)?/?$", git("remote", "get-url", "origin"))
    return (found.group(1), found.group(2)) if found else None


def state():
    text = read_keymap()
    parse(text)
    name = branch()
    ahead, behind = distance(name)
    edited = git("status", "--porcelain", "--", str(KEYMAP)) != ""
    return {
        "token": TOKEN,
        "keymap": text.replace("\r\n", "\n"),
        "base": fingerprint(text),
        "branch": name,
        "ahead": ahead,
        "behind": behind,
        "edited": edited,
        "github": web_address() is not None,
    }


def push(request):
    changes = request.get("changes") or []
    name = branch()
    git("fetch", "origin", name, timeout=45)
    ahead, behind = distance(name)
    if behind and ahead:
        raise Problem("Auf GitHub und auf diesem PC gibt es unterschiedliche neue Commits. Bitte erst mit Git zusammenführen.")
    if behind:
        before = fingerprint(read_keymap())
        code, _ = git("merge", "--ff-only", f"origin/{name}", check=False)
        if code:
            raise Problem("Auf GitHub gibt es neuere Commits, die sich nicht einfach übernehmen lassen. Bitte erst „git pull“ ausführen.")
        if fingerprint(read_keymap()) != before:
            raise Problem("Auf GitHub lag eine neuere Keymap. Sie ist jetzt geladen. Bitte prüfe deine Änderungen und drücke noch einmal.")

    old = read_keymap()
    if changes:
        if request.get("base") != fingerprint(old):
            raise Problem("Die Keymap-Datei wurde inzwischen an anderer Stelle geändert und ist jetzt neu geladen. Bitte prüfe deine Änderungen und drücke noch einmal.")
        new = apply(old, changes)
        old_copy = COPY.read_bytes() if COPY.exists() else None
        KEYMAP.write_bytes(new.encode("utf-8"))
        write_copy(new)
        files = [str(KEYMAP), str(COPY)]
        try:
            git("add", "--", *files)
            if git("status", "--porcelain", "--", *files):
                count = len(changes)
                title = "Change one key" if count == 1 else f"Change {count} keys"
                lines = [" ".join(str(x).split())[:120] for x in (request.get("notes") or [])[:60]]
                message = title + " with the keymap editor" + ("\n\n" + "\n".join(lines) if lines else "")
                git("commit", "-m", message, "--only", "--", *files)  # nothing else that may be staged
        except Problem:
            KEYMAP.write_bytes(old.encode("utf-8"))
            if old_copy is not None:
                COPY.write_bytes(old_copy)
            raise
    elif not ahead:
        raise Problem("Es gibt nichts zu pushen.")

    answer = {"commit": git("rev-parse", "HEAD"), "pushed": True}
    try:
        git("push", "origin", f"HEAD:{name}", timeout=90)
    except Problem as problem:  # the commit is safe, only the way to GitHub failed
        answer.update(pushed=False, error=str(problem))
    return answer


def build(commit):
    """How far GitHub is with the firmware of this commit."""
    where = web_address()
    if not where or not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise Problem("Der Build lässt sich nicht abfragen.")
    url = f"https://api.github.com/repos/{where[0]}/{where[1]}/actions/runs?head_sha={commit}"
    try:
        ask = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json", "User-Agent": "keymap-editor"})
        with urllib.request.urlopen(ask, timeout=15) as reply:
            runs = json.load(reply).get("workflow_runs", [])
    except (urllib.error.URLError, TimeoutError, ValueError):
        return {"status": "unknown", "url": f"https://github.com/{where[0]}/{where[1]}/actions"}
    if not runs:
        return {"status": "waiting"}
    return {"status": runs[0]["status"], "result": runs[0]["conclusion"], "url": runs[0]["html_url"]}


# ---------- the web server ----------


class Handler(http.server.BaseHTTPRequestHandler):
    server_version = "keymap-editor"

    def log_message(self, *args):
        pass

    def send(self, code, body, kind="application/json"):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", f"{kind}; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("X-Frame-Options", "DENY")
        self.end_headers()
        self.wfile.write(body)

    def at_home(self):
        """Other web sites must not talk to us, not even under a made-up name."""
        port = self.server.server_address[1]
        return self.headers.get("Host") in (f"127.0.0.1:{port}", f"localhost:{port}")

    def answer(self, work):
        try:
            self.send(200, work())
        except Problem as problem:
            self.send(409, {"error": str(problem)})
        except Exception as error:  # the page should say so instead of hanging
            self.send(500, {"error": f"Unerwarteter Fehler: {type(error).__name__}: {error}"})

    def do_GET(self):
        path, _, query = self.path.partition("?")
        if not self.at_home():
            self.send(403, {"error": "Nur von diesem PC aus."})
        elif path == "/":
            self.send_response(302)
            self.send_header("Location", f"/{PAGE}")
            self.send_header("Content-Length", "0")
            self.end_headers()
        elif path == "/api/ping":
            self.send(200, {"app": "lily58-keymap-editor"})
        elif path == "/api/state":
            self.answer(state)
        elif path == "/api/build":
            self.answer(lambda: build(query.removeprefix("commit=")))
        elif path == f"/{COPY.name}":  # always the real file, not the copy
            self.send(200, copy_for_page(read_keymap()).encode("utf-8"), "text/javascript")
        elif path[1:] in STATIC:
            self.send(200, (HERE / path[1:]).read_bytes(), STATIC[path[1:]])
        else:
            self.send(404, {"error": "Nicht gefunden."})

    def do_POST(self):
        size = int(self.headers.get("Content-Length") or 0)
        if not self.at_home() or not secrets.compare_digest(self.headers.get("X-Editor-Token", ""), TOKEN):
            self.send(403, {"error": "Der Helfer wurde neu gestartet. Bitte drücke noch einmal."})
        elif self.path != "/api/push" or size > 200_000:
            self.send(404, {"error": "Nicht gefunden."})
        else:
            try:
                request = json.loads(self.rfile.read(size))
                if not isinstance(request, dict):
                    raise ValueError
            except ValueError:
                self.send(400, {"error": "Unlesbare Anfrage."})
                return
            with LOCK:  # one push at a time
                self.answer(lambda: push(request))


def running(port):
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{port}/api/ping", timeout=1) as reply:
            return json.load(reply).get("app") == "lily58-keymap-editor"
    except (OSError, ValueError):
        return False


def main():
    options = argparse.ArgumentParser(description="Lily58 keymap editor")
    options.add_argument("--port", type=int, default=8058)
    options.add_argument("--no-browser", action="store_true")
    options.add_argument("--sync", action="store_true", help="only refresh the copy of the keymap for the page")
    chosen = options.parse_args()
    if chosen.sync:
        write_copy(read_keymap())
        return
    address = f"http://127.0.0.1:{chosen.port}/"
    if running(chosen.port):
        print("Der Tastatur-Editor läuft schon.")
    else:
        try:
            server = http.server.ThreadingHTTPServer(("127.0.0.1", chosen.port), Handler)
        except OSError:
            sys.exit(f"Port {chosen.port} ist belegt. Andere Nummer: python config/keymap_editor.py --port 8059")
        print(f"Tastatur-Editor: {address}")
        print("Dieses Fenster offen lassen. Zum Beenden schließen oder Strg+C drücken.")
        threading.Thread(target=server.serve_forever, daemon=True).start()
    if not chosen.no_browser:
        webbrowser.open(address)
    if "server" in locals():
        try:
            threading.Event().wait()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
