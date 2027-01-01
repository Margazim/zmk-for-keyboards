# Lily58

Die interaktive Grafik zeigt die Tasten beider Hälften und alle vier Ebenen: [Tastenbelegung und OLED-Vorschau öffnen](config/lily58-guide.html).

## Ebenen

- **Basis**: normale Schreibebene. Y und Z stehen passend zu den US-Keycaps in QWERTZ-Anordnung. Der PC ist auf **United States-International** eingestellt.
- **Lower**: linke Daumentaste. Enthält deutsche Umlaute und ß über AltGr, Programmierzeichen, Anführungszeichen-Makros und das Numpad rechts.
- **Raise**: rechte Daumentaste. Enthält Navigation, Funktionstasten und Shortcuts.
- **Adjust**: wird aktiv, solange Lower und Raise gemeinsam gehalten werden. Die sechs Tasten in der dritten Reihe rechts wählen die OLED-Tiere; die erste Taste der unteren rechten Reihe öffnet Config.

## OLED-Haustier

Beide Hochkant-Displays bilden zusammen eine kleine Wiese (64 × 128 Pixel), schräg von oben gesehen. Das Tier läuft darauf in alle Richtungen, auch von einer Tastaturhälfte zur anderen. Links steht sein Spielzeug, rechts sein Schlafplatz.

![Vorschau beider OLEDs](config/lily58-oled-preview.gif)

| Taste auf Adjust | Modus | Spielzeug |
| --- | --- | --- |
| rechte dritte Reihe, Position 1 | Katze | Pappkarton |
| rechte dritte Reihe, Position 2 | Capybara | Badezuber mit Gummiente |
| rechte dritte Reihe, Position 3 | Frosch | Seerosenblatt |
| rechte dritte Reihe, Position 4 | Hamster | Laufrad |
| rechte dritte Reihe, Position 5 | Banane | Disco |
| rechte dritte Reihe, Position 6 | Tama | Trampolin |
| rechte untere Reihe, Position 1 | Config (Host, Layer, Akkus, Stimmung, Energie) | |

Was das Tier tut:

- **Von allein:** umherlaufen, rennen, sitzen, sich putzen, springen, einem Ball oder Schmetterling nachjagen (der Frosch schnappt mit der Zunge nach Fliegen), sein Spielzeug benutzen.
- **Beim Tippen:** Es setzt sich an eine Mini-Tastatur; die linke Pfote gehört zur linken Hälfte, die rechte zur rechten. Bei schnellem Tippen tanzt es manchmal.
- **Enter:** kleiner Sprung. **Mehrmals Backspace:** Schweißtropfen.
- **Alle 150 Anschläge:** Ein Snack fällt vom Himmel.
- **Nach 60 Sekunden Ruhe:** gähnen, zum Schlafplatz gehen, schlafen und träumen. Jede Taste weckt es.
- **Hinweise:** Blitz beim Anstecken, Akku-Symbol bei wenig Ladung, Fragezeichen ohne Host.

Die linke Hälfte berechnet das Tier, die rechte zeichnet es nur. Ohne Split-Verbindung hat jede Hälfte ihr eigenes Tier.

### Anpassen und Vorschau

| Was | Wo |
| --- | --- |
| Verhalten und Zeichnen | `config/src/lily58_pet.c` |
| Pixel-Art (`#` leuchtet, `o` dunkel, `.` durchsichtig) | `config/src/lily58_pet_art.h` |
| Anbindung an ZMK | `config/src/lily58_oled.c` |

Die Vorschau in der HTML-Datei führt denselben Code als WebAssembly aus. Nach Änderungen neu bauen mit `python config/build_oled_sim.py` (einmalig vorher `pip install ziglang`).
