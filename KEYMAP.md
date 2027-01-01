# Lily58

Die interaktive Grafik zeigt die Tasten beider Hälften und alle vier Ebenen: [Tastenbelegung und OLED-Vorschau öffnen](config/lily58-guide.html).

## Ebenen

- **Basis**: normale Schreibebene. Y und Z stehen passend zu den US-Keycaps in QWERTZ-Anordnung. Der PC ist auf **United States-International** eingestellt.
- **Lower**: linke Daumentaste. Enthält deutsche Umlaute und ß über AltGr, Programmierzeichen, Anführungszeichen-Makros und das Numpad rechts.
- **Raise**: rechte Daumentaste. Enthält Navigation, Funktionstasten und Shortcuts.
- **Adjust**: wird aktiv, solange Lower und Raise gemeinsam gehalten werden. Rechts liegen die Tasten für die [OLED-Haustiere](#oled-haustiere); links liegen Bluetooth, Beleuchtung und der Status-Bildschirm (B).

## OLED-Haustiere

Beide Hochkant-Displays bilden zusammen eine kleine Wiese (64 × 128 Pixel), schräg von oben gesehen. Bis zu drei Tiere laufen darauf in alle Richtungen, auch von einer Tastaturhälfte zur anderen, und spielen miteinander.

![Vorschau beider OLEDs](config/lily58-oled-preview.gif)

Alle Tasten liegen auf **Adjust** (Lower und Raise gemeinsam halten). Genannt ist jeweils die Taste, die dort auf der Basisebene liegt.

### Tiere auswählen

Ein Druck holt das Tier dazu, ein zweiter schickt es wieder heim. Der **Betta lebt allein**: Er verwandelt die Wiese in Wasser und die anderen gehen solange heim; ein zweiter Druck holt sie zurück. Beim vierten Tier geht das, das am längsten da ist; das letzte bleibt immer. Die Auswahl bleibt auch nach dem Ausschalten erhalten.

| Taste | Tier | Spielzeug |
| --- | --- | --- |
| H | Katze | Pappkarton |
| J | Capybara | Badezuber mit Gummiente |
| K | Frosch | Seerosenblatt |
| L | Hamster | Laufrad |
| ; | Banane | Disco |
| ] | Tama | Trampolin |
| N | Hund | Buddelloch mit Knochen |
| M | Hase | Karottenbeet |
| , | Pinguin | Eisscholle |
| . | Axolotl | Teich |
| / | Papagei | Sitzstange mit Glöckchen |
| rechte Shift | Betta-Fisch | eigene Wasserlandschaft |

### Mit ihnen spielen

| Taste | Was passiert |
| --- | --- |
| 6 | Füttern: jedes Tier bekommt sein Futter |
| 7 | Streicheln: eine Hand krault die Tiere nacheinander |
| 9 | Ball: sind mehrere da, spielen sie ihn sich zu |
| 0 | Spielen anstoßen (Ball passen, Polonaise, kuscheln, begrüßen, fangen, bockspringen, tanzen) |
| U I O und 8 | Laserpunkt steuern (U links, I runter, O rechts, 8 hoch; gedrückt halten) |
| Z | Rufen: alle kommen nach vorne |
| P | Party |
| [ | Ins Bett schicken bzw. wecken |
| B (linke Hälfte) | Status-Bildschirm ein/aus (Host, Layer, Akkus, Tiere, Stimmung, Energie) |

### Was sie von allein tun

- **Freizeit:** umherlaufen, rennen, fliegen oder schwimmen, sitzen, sich putzen, Bällen und Schmetterlingen nachjagen, ihr Spielzeug benutzen und miteinander spielen.
- **Beim Tippen:** Fängst du an, setzt sich **ein** Tier für 30 Sekunden an die Mini-Tastatur und spielt danach weiter. Erst nach 30 Sekunden Tipp-Pause macht wieder eins mit; sie wechseln sich ab. Reine Layer- und Steuertasten zählen nicht als Tippen.
- **Enter** während des Mittippens: kleiner Sprung. **Mehrmals Backspace:** Schweißtropfen. **Nach vielen Anschlägen:** ein Snack.
- **Nach 5 Minuten ohne Taste:** gähnen, ins Bett gehen, schlafen und träumen. Jede Taste weckt sie. Wer per `[` ins Bett geschickt wurde, schläft trotz Tippen weiter.
- Nach 20 Minuten Ruhe schaltet die Tastatur die Displays ab.

### Hinweise zur Tastatur

Es gibt keine Symbole am Bildschirmrand. Ein Tier zeigt kurz selbst, was passiert ist:

| Ereignis | Reaktion |
| --- | --- |
| USB-Kabel angesteckt | freut sich, Blitz in der Gedankenblase |
| USB-Kabel abgezogen | Hüpfer und `!` |
| Bluetooth verbunden (auch nach einem Profilwechsel) | Herz |
| Bluetooth getrennt (Erinnerung jede Minute) | sucht mit `?` |
| Akku unter 20 % (Erinnerung alle 2 Minuten) | setzt sich, leere Batterie in der Gedankenblase |
| Verbindung zwischen den Hälften weg / wieder da | `?` / Herz |

Die linke Hälfte berechnet die Tiere, die rechte zeichnet sie nur. Ohne Split-Verbindung führt die rechte Hälfte dieselben Tiere allein weiter.

### Anpassen und Vorschau

| Was | Wo |
| --- | --- |
| Verhalten der Tiere | `config/src/lily58_pet.c` |
| Zeichnen | `config/src/lily58_pet_render.c` |
| Pixel-Art (`#` leuchtet, `o` dunkel, `.` durchsichtig) | `config/src/lily58_pet_art.h` |
| Gemeinsame Maße und Plätze | `config/src/lily58_pet_internal.h` |
| Anbindung an ZMK | `config/src/lily58_oled.c` |

Die Vorschau in der HTML-Datei führt denselben Code als WebAssembly aus. Nach Änderungen neu bauen mit `python config/build_oled_sim.py` (einmalig vorher `pip install ziglang`).
