# Lily58

Alle Tasten, Ebenen und die Displays zeigt die Seite [Tastenbelegung und OLED-Vorschau](config/lily58-guide.html).

## Tasten ändern

1. **`Tastatur-Editor.cmd`** im Projektordner doppelklicken. Die Seite öffnet sich im Browser; das schwarze Fenster offen lassen.
2. Ebene wählen und auf eine Taste oder einen Drehregler klicken.
3. Im Menü suchen (`ä`, `Klammer`, `Kopieren`, `Katze` …) oder einen Reiter wählen. Das Spiel hat einen eigenen. Mit „Zusätzlich gedrückt“ entstehen Kombinationen wie Strg+Umschalt+K.
4. **Zu GitHub pushen** drücken. Die Seite meldet, wenn die Firmware fertig ist, und verlinkt sie.

Bis zum Push sind die Änderungen nur ein Entwurf im Browser. Gepusht wird ausschließlich die Keymap, mit dem Git-Zugang dieses PCs; die Seite ist nur von diesem PC aus erreichbar. Für geänderte Tasten genügt es, die linke Hälfte zu flashen, wenn die rechte schon auf dem letzten Stand ist.

Tasten, die früher in ZMK Studio geändert wurden, verdecken die neue Belegung, bis sie dort zurückgesetzt werden. Wer `config/lily58.keymap` von Hand ändert, aktualisiert die Seite mit `python config/keymap_editor.py --sync`.

## Ebenen

- **Basis**: normale Schreibebene. Y und Z stehen passend zu den US-Keycaps in QWERTZ-Anordnung. Der PC ist auf **United States-International** eingestellt.
- **Lower**: linke Daumentaste. Enthält deutsche Umlaute und ß über AltGr, Programmierzeichen, Anführungszeichen-Makros und das Numpad rechts.
- **Raise**: rechte Daumentaste. Enthält Navigation, Funktionstasten und Shortcuts.
- **Adjust**: wird aktiv, solange Lower und Raise gemeinsam gehalten werden. Rechts liegen die Tasten für die [OLED-Haustiere](#oled-haustiere); links liegen Bluetooth, Beleuchtung und der Status-Bildschirm (B).

## OLED-Haustiere

Beide Hochkant-Displays sind zusammen ein Fenster (64 × 128 Pixel) in eine größere Welt, schräg von oben gesehen. Bis zu drei Tiere leben darin, laufen von einer Tastaturhälfte zur anderen und spielen miteinander. **Du musst nichts tun:** Orte, Wetter, Tageszeit, Besucher und sogar die Tiere selbst wechseln von allein.

![Vorschau beider OLEDs](config/lily58-oled-preview.gif)

Alle Tasten liegen auf **Adjust** (Lower und Raise gemeinsam halten). Genannt ist jeweils die Taste, die dort auf der Basisebene liegt.

### Tiere auswählen

Ein Druck holt das Tier dazu, ein zweiter schickt es wieder heim. Beim vierten Tier geht das, das am längsten da ist; das letzte bleibt immer. Alle 20 bis 30 Minuten geht außerdem eines von selbst und ein anderes kommt. Mit **X (Festhalten)** bleibt die Gruppe zusammen. Der **Betta lebt allein** und kommt nur, wenn du ihn rufst: Er verwandelt die Welt in Wasser, und die anderen gehen solange heim.

| Taste | Tier | Spielzeug | Eigenart |
| --- | --- | --- | --- |
| H | Katze | Pappkarton | schleicht sich an, schläft in fremden Betten, kommt erst, wenn sie will |
| J | Capybara | Badezuber mit Gummiente | liegt am liebsten herum, andere setzen sich darauf |
| K | Frosch | Seerosenblatt | große Sprünge, fängt Fliegen, liebt Regen |
| L | Hamster | Laufrad | hortet Futter in den Backen, nachts hellwach |
| ; | Banane | Disco | posiert und lässt Schalen liegen, auf denen andere ausrutschen |
| ] | Tama | Trampolin | verwandelt sich in andere Tiere |
| N | Hund | Buddelloch mit Knochen | vergräbt Knochen und findet sie wieder, will immer spielen |
| M | Hase | Karottenbeet | schlägt Haken und dreht sich in der Luft |
| , | Pinguin | Eisscholle | rutscht auf dem Bauch, baut Schneemänner |
| . | Axolotl | Teich | macht Seifenblasen |
| / | Papagei | Sitzstange mit Glöckchen | macht nach, was die anderen tun |
| rechte Shift | Betta-Fisch | eigene Wasserwelt | baut ein Schaumnest, wohnt mit einer Schnecke zusammen |

### Mit ihnen spielen

| Taste | Was passiert |
| --- | --- |
| V | **Überraschung:** jedes Mal etwas anderes, ob Besuch, Spiel, Wetter, Verkleidung oder Ausflug |
| C | **Verstecken:** Ein Tier verschwindet hinter einem Busch und wechselt vielleicht die Seite. Loslassen und raten: Lower tippen heißt links, Raise tippen heißt rechts |
| X | Festhalten: diese Gruppe bleibt (Herzen), nochmal drücken: Tiere kommen und gehen wieder (Winken) |
| linker / rechter Drehregler | Laserpunkt waagerecht / senkrecht bewegen |
| U I O und 8 | Laserpunkt mit Tasten steuern (U links, I runter, O rechts, 8 hoch) |
| 6 | Füttern: das Futter fliegt herein und wird in der Luft gefangen |
| 7 | Streicheln, eins nach dem anderen. Gedrückt halten: es schnurrt und döst schließlich ein |
| 9 | Ball: sind mehrere da, spielen sie ihn sich zu |
| 0 | ein gemeinsames Spiel anstoßen |
| Z | Rufen: alle kommen nach vorne |
| P | Party |
| [ | Ins Bett schicken bzw. wecken |
| B | Status-Bildschirm ein/aus (Host, Layer, Akkus, Tiere, Gartenstufe, Stimmung, Energie) |

### Was von allein passiert

- **Spiele:** Ball, Fangen, Wettrennen, Tauziehen, Bockspringen, Verstecken, Huckepack, Polonaise, Tanzen, Kuscheln, Blumen schenken, Begrüßen und nachts ein Lagerfeuer.
- **Freundschaften:** Wer oft miteinander spielt, mag sich mehr, kuschelt häufiger und teilt sich ein Bett. Rivalen wie Katze und Hund laufen lieber um die Wette.
- **Ausflüge:** Haus, Wiese, Wald und Strand liegen nebeneinander auf einer Karte. Etwa alle zehn bis sechzehn Minuten bricht die Gruppe gemeinsam auf, und die Kamera geht mit: durch die Haustür, am Gartenzaun und am Wegweiser vorbei bis zu den Dünen. Oft trödelt einer und muss hinterherrennen. Bei Regen und Gewitter gehen sie manchmal nach Hause. Drückst du unterwegs eine Taste, führen sie das nach der Ankunft aus.
- **Großes Becken:** Der Betta hat vier Fensterbreiten Platz, mit Wasserpflanzen, einem Felsbogen im Riff und einem Wrack. Die Kamera folgt ihm. Mit dem Laserpunkt am Bildrand lockst du ihn weiter.
- **Wetter:** Regen (mit Regenschirmen), Schnee (mit Schneemann), Wind, Gewitter, Nebel und Regenbogen. Im Wohnzimmer sieht man es durchs Fenster.
- **Die Landschaft macht mit:** Schnee deckt Hügel, Tannen und Beete Schicht für Schicht zu und taut langsam. Regen hinterlässt Pfützen und lässt im Wald Pilze sprießen. Bei Sturm schlagen am Strand hohe Wellen, und nachts schließen sich die Blumen.
- **Naturereignisse:** Selten schlägt ein Blitz in einen Busch ein, und alle löschen ihn mit Eimern; danach wächst dort etwas Neues. Dazu Wirbelwind (wer hineingerät, fliegt eine Runde mit), leichtes Erdbeben, Sternschnuppenregen und über Schnee das Polarlicht.
- **Tag und Nacht:** Ein Tag dauert etwa eine Stunde Nutzung. Die Tastatur hat keine Uhr und beginnt nach dem Einschalten am Morgen.
- **Besucher:** Igel, Entenfamilie, Maulwurf, Gespenst, UFO, Schnecke, Sternschnuppe, Ballon, Vögel und Eisenbahn; unter Wasser Fischschwarm, Schildkröte und U-Boot.
- **Keine Wiederholungen:** Was lange nicht zu sehen war, kommt bevorzugt dran.
- **Betten** stehen nur im Haus. Wird ein Tier unterwegs müde, macht es ein Nickerchen auf der Wiese, und öfter gehen dann alle heim.
- **Nach 5 Minuten ohne Taste** gehen alle gemeinsam nach Hause ins Bett. Jede Taste weckt sie, außer du hast sie mit `[` schlafen geschickt. Nach 20 Minuten Ruhe schaltet die Tastatur die Displays ab.

### Sie reagieren auf deine Tasten

**Kürzel**

| Du drückst | Die Tiere |
| --- | --- |
| Strg+S | legen eine Münze in die Schatztruhe |
| Strg+Z / Strg+Y | laufen rückwärts / im Zeitraffer |
| Strg+C, Strg+V | ein Doppelgänger taucht auf |
| Strg+X | weg, und woanders wieder da |
| Strg+A | alle werden markiert und hüpfen |
| Strg+F | eines sucht mit der Lupe und findet etwas |
| Strg+N, Strg+T | ein Ei erscheint, und ein Küken schlüpft |
| Strg+W, Alt+F4 | eines versteckt sich |
| Strg+P, Druck, Win+Shift+S | Porträt aus dem Drucker / posieren im Sucher |
| Strg+Enter | ein Papierflieger fliegt los |
| Alt+Tab, Strg+Tab | alle tauschen die Plätze |
| Strg und + / − | eines drückt die Nase an die Scheibe / alle werden winzig |
| Win+D | alle verstecken sich |
| Win+L | alle gehen nach Hause ins Bett, die nächste Taste weckt sie |
| lauter, leiser, stumm, Play | tanzen, faulenzen, „psst“, Kopfhörer; viel zu laut: Ohren zu |
| Feststelltaste / Esc | rufen durchs Megafon / erstarren ertappt |

**Zeichen und Rhythmus**

| Du tippst | Die Tiere |
| --- | --- |
| los | eines tippt 30 Sekunden mit; danach erst wieder nach 30 Sekunden Pause |
| `!` / `?` | hüpft / grübelt |
| `:)` `:D` `<3` / `:(` | freuen sich, lachen, Herzen / eines kommt dich trösten |
| sechs Ziffern am Stück | eines setzt die Brille auf und rechnet |
| dieselbe Taste immer wieder | hüpft im Takt, bis ihm schwindlig wird |
| Pfeiltasten | schauen mit; fünfmal dieselbe Richtung: eines läuft dorthin |
| sehr schnell | Wettrennen |
| lange am Stück, dann Pause | Applaus |
| jeden 1.000. Anschlag | kurze Feier |
| viele Tasten auf einmal | Erdbeben |
| Enter / mehrmals Backspace | kleiner Sprung / Schweißtropfen beim mittippenden Tier |
| etwa 50 Minuten ohne echte Pause | strecken sich: Zeit für eine Pause |
| 2,5 Minuten nichts | eines kommt an die Scheibe und winkt |

**Wörter** (fast 150, hier eine Auswahl)

| Wort | Wirkung |
| --- | --- |
| Katze, Hund, Hase … | das Tier freut sich über seinen Namen; ist noch Platz, kommt es vorbei |
| hallo, moin, tschüss / danke, Liebe | winken / Herzen |
| haha, lol / super, geschafft | lachen / jubeln |
| Mist, traurig, Stress | eines bringt dir eine Blume |
| Pizza, Hunger / Kaffee, Tee | fressen / eine Tasse, danach hellwach |
| Party, Feierabend, Freitag / Geburtstag | tanzen / mit Partyhüten |
| Regen, Schnee, Sonne, Nebel, Nacht | Wetter und Tageszeit ändern sich |
| Strand, Wald, Wiese, Zuhause, Urlaub | sie brechen dorthin auf |
| UFO, Geist, Zug, Igel, Ballon, Mail | der passende Besuch kommt |
| Bug, Fehler | alle jagen den Käfer |
| Meeting, Chef | alle sitzen da und sehen wichtig aus |
| Blitz, Tornado, Polarlicht, Erdbeben | das Naturereignis |

Ein Wort zählt, wenn danach ein Leerzeichen oder Satzzeichen kommt („Hundert“ ruft also keinen Hund), und jede Wortgruppe höchstens einmal pro Minute. **Gespeichert wird nichts davon:** Zu jedem Wort der Liste gibt es nur einen Zähler, wie viele Buchstaben gerade passen. Auf Dauer bleibt allein die Zahl der Anschläge. Die Liste steht in `config/src/lily58_pet_keys.c` und lässt sich dort erweitern.

### Wachsen und Sammeln

- **Garten:** Mit jedem Anschlag wächst er, erst Blumen (am Strand Muscheln, im Wald Pilze), dann Bäume. Die letzte von 31 Stufen ist nach rund 150.000 Anschlägen erreicht.
- **Kleidung:** Schleife (500 Anschläge), Kappe (1.500), Blume (3.000), Schal (5.000), Sonnenbrille (8.000), Partyhut (12.000), Mütze (18.000), Kopfhörer (26.000), Zylinder (38.000), Zauberhut (55.000), Heiligenschein (80.000) und Krone (120.000) kommen als Geschenk, das ein Tier auspackt. Danach ziehen sie sich selbst an.
- **Keine Strafen:** Kein Tier wird krank oder traurig, wenn du keine Zeit hast.
- Anschläge, Freundschaften, Gruppe und Festhalten bleiben nach dem Ausschalten erhalten. Gespeichert wird höchstens alle zehn Minuten und wenn die Tastatur zur Ruhe geht.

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

Die linke Hälfte berechnet die Welt, die rechte zeichnet sie nur. Ohne Split-Verbindung führt die rechte Hälfte sie allein weiter. **Nach einem Update immer beide Hälften flashen**, sonst verstehen sie einander nicht.

### Anpassen und Vorschau

| Was | Wo |
| --- | --- |
| Verhalten der Tiere; Charakter in der Tabelle `TRAITS` | `config/src/lily58_pet.c` |
| Wörter, Kürzel und Zeichen | `config/src/lily58_pet_keys.c` |
| Wetter, Tageszeit und Besucher | `config/src/lily58_pet_world.c` |
| Kamera (`camera_step`) und Ausflüge (`trip_step`) | `config/src/lily58_pet.c` |
| Lage der Orte auf der Karte, Größe des Beckens | `config/src/lily58_pet_internal.h` |
| Tiere zeichnen | `config/src/lily58_pet_render.c` |
| Welt zeichnen | `config/src/lily58_pet_scenery.c` |
| Pixel-Art (`#` leuchtet, `o` dunkel, `.` durchsichtig) | `config/src/lily58_pet_art.h`, `config/src/lily58_pet_scenery_art.h` |
| Anbindung an ZMK | `config/src/lily58_oled.c` |

Die Vorschau in der HTML-Datei führt denselben Code als WebAssembly aus; Ort, Wetter und Garten lassen sich dort einstellen. Nach Änderungen neu bauen mit `python config/build_oled_sim.py` (einmalig vorher `pip install ziglang`).
