# Lily58 – Tastenbelegung

Diese Übersicht entspricht `config/lily58.keymap`. In den Tabellen ist jede Hälfte in der Reihenfolge der Bindings dargestellt; die Mitte zeigt die beiden Tasten zwischen den Hälften.

## Ebenen

| Ebene | Aktivierung | Zweck |
|---|---|---|
| Base | keine Taste halten | Schreiben |
| Lower | linke Daumentaste `MO 1` halten | Numpad, Zeichen, Medien |
| Upper | rechte Daumentaste `MO 2` halten | F-Tasten, Navigation, Bearbeiten |
| Adjust | Lower und Upper gleichzeitig halten | Bluetooth, RGB, Power |

`trans` bedeutet: Die Taste übernimmt ihre Belegung aus der darunterliegenden Ebene.

## Base

| Reihe | Links (6 Tasten) | Mitte | Rechts (6 Tasten) |
|---|---|---|---|
| 1 | Esc · 1 · 2 · 3 · 4 · 5 |  | 6 · 7 · 8 · 9 · 0 · Backspace |
| 2 | Tab · Q · W · E · R · T |  | Z · U · I · O · P · [ |
| 3 | Ctrl · A · S · D · F · G |  | H · J · K · L · ; · ] |
| 4 | Shift · Y · X · C · V · B | Maus 1 · Maus 2 | N · M · , · . · / · Shift |
| Daumen | Alt · Win · Lower · Space |  | Enter · Upper · Delete · AltGr |

Y und Z bleiben wie von dir eingerichtet auf den US-Keycap-Positionen.

## Lower – Numpad und Zeichen

| Reihe | Links (6 Tasten) | Mitte | Rechts (6 Tasten) |
|---|---|---|---|
| 1 | ß · ä · ö · Mute · Lautstärke − · Lautstärke + |  | NumLock · 7 · 8 · 9 · + · @ |
| 2 | ü · Ä · Ö · Ü · @ · AltGr+5 |  | ~ · 4 · 5 · 6 · − · `` ` `` |
| 3 | [ · ] · { · } · `\` · `|` |  | trans · 1 · 2 · 3 · * · `"` |
| 4 | Caps · _ · = · + · : · ? | Maus 1 · Maus 2 | trans · 0 · = · . · / · `'` |
| Daumen | trans · trans · trans · trans |  | Numpad Enter · trans · trans · trans |

Die Umlaute und `ß` sind über AltGr auf der linken Seite verfügbar. Die vier ursprünglichen rechten AltGr-Positionen liegen zusätzlich auf Upper.

## Upper – F-Tasten und Navigation

| Reihe | Links (6 Tasten) | Mitte | Rechts (6 Tasten) |
|---|---|---|---|
| 1 | F1 · F2 · F3 · F4 · F5 · F6 |  | F7 · F8 · F9 · F10 · F11 · F12 |
| 2 | Esc · Tab · Home · ↑ · Page Up · trans |  | Insert · Delete · trans · ü · ß · Print Screen |
| 3 | trans · trans · ← · ↓ · → · trans |  | Ctrl+Z · Ctrl+Y · ö · ä · Ctrl+V · Ctrl+A |
| 4 | trans · trans · End · Page Down · trans · − | Mute · Play/Pause | trans · trans · trans · Ctrl+X · Ctrl+C · trans |
| Daumen | trans · trans · trans · trans |  | trans · trans · trans · trans |

## Adjust – Bluetooth und RGB

| Reihe | Links (6 Tasten) | Mitte | Rechts (6 Tasten) |
|---|---|---|---|
| 1 | Bluetooth löschen · Profil 0 · Profil 1 · Profil 2 · Profil 3 · Profil 4 |  | trans · trans · trans · trans · trans · Power (`K_PWR`) |
| 2 | trans · Helligkeit + · Sättigung + · Farbton + · Effekt + · Geschwindigkeit + |  | trans × 6 |
| 3 | trans · Helligkeit − · Sättigung − · Farbton − · trans · Geschwindigkeit − |  | Katze · Capybara · Frosch · Hamster · Banane · Tamagotchi |
| 4 | trans × 6 | RGB an/aus · trans | Füttern · Spielen · trans × 4 |
| Daumen | trans × 4 |  | trans × 4 |

Die sechs Tasten rechts in Reihe 3 wählen den OLED-Modus auf beiden Hälften. Die Animation reagiert auf Tastendrücke und wandert in kleinen Schritten von einem OLED zum anderen. In Tamagotchi-Modus zeigen `H` und `J` Hunger und Stimmung; Füttern hebt den Hungerwert um 25, Spielen die Stimmung um 25 und senkt den Hungerwert um 5. Der Zustand wird in den Controller-Einstellungen gespeichert.

## US-International-Zeichen

Auf dem Host muss **United States-International** aktiv sein. Die rechte Alt-Taste wirkt dann als AltGr. Auf Upper liegen die Zeichen auf den ursprünglichen rechten Positionen:

| Bindung | Zeichen |
|---|---|
| AltGr+Y | ü |
| AltGr+S | ß |
| AltGr+P | ö |
| AltGr+Q | ä |

Die Makros auf Lower erzeugen gerade Anführungszeichen (`'`, `"`), Backtick (`` ` ``) und Tilde (`~`). Sie senden nach der US-International-Dead-Key-Taste ein Leerzeichen, damit das Zeichen direkt ausgegeben wird.

`K_PWR` ist ein standardisierter Power-Tastencode. Was der PC damit macht, hängt vom Betriebssystem ab; er garantiert kein reines Einschalten.
