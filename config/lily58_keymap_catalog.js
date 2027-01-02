/* What a key can do, for the keymap editor. The PC uses the layout United States -
 * International: that decides which character a key code produces. Every entry is
 * [label, binding, explanation, more words to search for]. */
"use strict";

const keyCatalog = [
  { id: "letters", title: "Buchstaben & Zahlen", entries: [
    ..."ABCDEFGHIJKLMNOPQRSTUVWXYZ".split("").map(c => [c, `&kp ${c}`, "Buchstabe", ""]),
    ..."1234567890".split("").map(c => [c, `&kp N${c}`, "Zahl", "ziffer"]),
  ] },
  { id: "signs", title: "Zeichen & Umlaute", entries: [
    ["ä", "&kp RA(Q)", "Umlaut", "ae"], ["ö", "&kp RA(P)", "Umlaut", "oe"], ["ü", "&kp RA(Y)", "Umlaut", "ue"],
    ["Ä", "&kp LS(RA(Q))", "Umlaut groß", "ae"], ["Ö", "&kp LS(RA(P))", "Umlaut groß", "oe"],
    ["Ü", "&kp LS(RA(Y))", "Umlaut groß", "ue"], ["ß", "&kp RA(S)", "Eszett", "scharfes s ss"],
    ["€", "&kp RA(N5)", "Euro", "währung geld"], ["@", "&kp LS(N2)", "At-Zeichen", "klammeraffe mail"],
    [".", "&kp DOT", "Punkt", ""], [",", "&kp COMMA", "Komma", ""], [":", "&kp LS(SEMI)", "Doppelpunkt", ""],
    [";", "&kp SEMI", "Strichpunkt", "semikolon"], ["!", "&kp LS(N1)", "Ausrufezeichen", ""],
    ["?", "&kp LS(FSLH)", "Fragezeichen", ""], ["-", "&kp MINUS", "Minus", "bindestrich"],
    ["_", "&kp LS(MINUS)", "Unterstrich", ""], ["+", "&kp LS(EQUAL)", "Plus", ""], ["=", "&kp EQUAL", "Gleich", ""],
    ["*", "&kp LS(N8)", "Stern", "mal sternchen"], ["/", "&kp FSLH", "Schrägstrich", "slash geteilt"],
    ["\\", "&kp BSLH", "Backslash", "umgekehrter schrägstrich"], ["|", "&kp LS(BSLH)", "Pipe", "senkrechter strich"],
    ["(", "&kp LS(N9)", "runde Klammer auf", ""], [")", "&kp LS(N0)", "runde Klammer zu", ""],
    ["[", "&kp LBKT", "eckige Klammer auf", ""], ["]", "&kp RBKT", "eckige Klammer zu", ""],
    ["{", "&kp LS(LBKT)", "geschweifte Klammer auf", ""], ["}", "&kp LS(RBKT)", "geschweifte Klammer zu", ""],
    ["<", "&kp LS(COMMA)", "Kleiner", "spitze klammer"], [">", "&kp LS(DOT)", "Größer", "spitze klammer"],
    ["'", "&single_quote", "Apostroph", "hochkomma einfaches anführungszeichen"],
    ["\"", "&double_quote", "Anführungszeichen", "gänsefüßchen quote"],
    ["`", "&backtick_char", "Backtick", "gravis akzent code"], ["~", "&tilde_char", "Tilde", "welle"],
    ["^", "&caret_char", "Dach", "zirkumflex hoch caret"],
    ["#", "&kp LS(N3)", "Raute", "hash hashtag doppelkreuz"], ["$", "&kp LS(N4)", "Dollar", "währung"],
    ["%", "&kp LS(N5)", "Prozent", ""], ["&", "&kp LS(N7)", "Und-Zeichen", "ampersand"],
    ["§", "&kp LS(RA(S))", "Paragraf", ""], ["°", "&kp LS(RA(SEMI))", "Grad", ""], ["µ", "&kp RA(M)", "Mikro", "my mu"],
    ["²", "&kp RA(N2)", "hoch zwei", "quadrat"], ["³", "&kp RA(N3)", "hoch drei", "kubik"],
    ["«", "&kp RA(LBKT)", "Guillemet auf", "anführungszeichen"], ["»", "&kp RA(RBKT)", "Guillemet zu", "anführungszeichen"],
    ["‘", "&kp RA(N9)", "einfaches Zitat auf", "anführungszeichen"], ["’", "&kp RA(N0)", "einfaches Zitat zu", "anführungszeichen apostroph"],
    ["×", "&kp RA(EQUAL)", "Malzeichen", "multiplikation"], ["÷", "&kp LS(RA(EQUAL))", "Geteiltzeichen", "division"],
    ["¼", "&kp RA(N6)", "ein Viertel", "bruch"], ["½", "&kp RA(N7)", "ein Halb", "bruch"], ["¾", "&kp RA(N8)", "drei Viertel", "bruch"],
    ["£", "&kp LS(RA(N4))", "Pfund", "währung"], ["¥", "&kp RA(MINUS)", "Yen", "währung"], ["¢", "&kp LS(RA(C))", "Cent", "währung"],
    ["©", "&kp RA(C)", "Copyright", ""], ["®", "&kp RA(R)", "Registriert", "marke"], ["¶", "&kp RA(SEMI)", "Absatzzeichen", ""],
    ["¿", "&kp RA(FSLH)", "umgekehrtes Fragezeichen", "spanisch"], ["¡", "&kp RA(N1)", "umgekehrtes Ausrufezeichen", "spanisch"],
    ["á", "&kp RA(A)", "a mit Akzent", ""], ["é", "&kp RA(E)", "e mit Akzent", ""], ["í", "&kp RA(I)", "i mit Akzent", ""],
    ["ó", "&kp RA(O)", "o mit Akzent", ""], ["ú", "&kp RA(U)", "u mit Akzent", ""], ["ñ", "&kp RA(N)", "n mit Tilde", "spanisch"],
    ["ç", "&kp RA(COMMA)", "c mit Cedille", "französisch"], ["å", "&kp RA(W)", "a mit Ring", "schwedisch"],
    ["æ", "&kp RA(Z)", "ae-Ligatur", "dänisch"], ["ø", "&kp RA(L)", "o mit Strich", "dänisch"],
    ["´ …", "&kp SQT", "tote Taste: ´ + e = é", "akut akzent apostroph"], ["¨ …", "&kp LS(SQT)", "tote Taste: ¨ + e = ë", "trema akzent"],
    ["` …", "&kp GRAVE", "tote Taste: ` + e = è", "gravis akzent"], ["~ …", "&kp LS(GRAVE)", "tote Taste: ~ + n = ñ", "tilde akzent"],
    ["^ …", "&kp LS(N6)", "tote Taste: ^ + e = ê", "zirkumflex akzent"],
  ] },
  { id: "editing", title: "Schreiben & Bewegen", entries: [
    ["Leertaste", "&kp SPACE", "Space", "leerzeichen"], ["Enter", "&kp RET", "Eingabe", "return zeilenumbruch"],
    ["Backspace", "&kp BSPC", "löscht nach links", "rücktaste löschen"], ["Entf", "&kp DEL", "löscht nach rechts", "delete löschen entfernen"],
    ["Tab", "&kp TAB", "Tabulator", ""], ["Esc", "&kp ESC", "Escape", "abbrechen"],
    ["←", "&kp LEFT", "Pfeil links", "pfeiltaste"], ["↓", "&kp DOWN", "Pfeil runter", "pfeiltaste unten"],
    ["↑", "&kp UP", "Pfeil hoch", "pfeiltaste oben"], ["→", "&kp RIGHT", "Pfeil rechts", "pfeiltaste"],
    ["Pos1", "&kp HOME", "Zeilenanfang", "home"], ["Ende", "&kp END", "Zeilenende", "end"],
    ["Bild ↑", "&kp PG_UP", "Seite hoch", "page up"], ["Bild ↓", "&kp PG_DN", "Seite runter", "page down"],
    ["Einfg", "&kp INS", "Einfügen", "insert"], ["Druck", "&kp PSCRN", "Bildschirmfoto", "print screen screenshot"],
    ["Feststelltaste", "&kp CAPS", "Caps Lock", "großbuchstaben"], ["Caps Word", "&caps_word", "groß bis zum Wortende", "großbuchstaben"],
    ["Menü", "&kp K_APP", "Kontextmenü", "rechtsklick"], ["Wiederholen", "&key_repeat", "letzte Taste noch einmal", "repeat"],
    ["Esc / `", "&gresc", "Esc, mit Umschalt `", "grave escape"], ["Rollen", "&kp SLCK", "Scroll Lock", ""],
    ["Pause", "&kp PAUSE_BREAK", "Pause/Untbr", "break"],
  ] },
  { id: "shortcuts", title: "Kürzel", entries: [
    ["Kopieren", "&kp LC(C)", "Strg+C", "copy"], ["Einfügen", "&kp LC(V)", "Strg+V", "paste"], ["Ausschneiden", "&kp LC(X)", "Strg+X", "cut"],
    ["Rückgängig", "&kp LC(Z)", "Strg+Z", "undo"], ["Wiederherstellen", "&kp LC(Y)", "Strg+Y", "redo"], ["Alles markieren", "&kp LC(A)", "Strg+A", "auswählen"],
    ["Speichern", "&kp LC(S)", "Strg+S", "save"], ["Suchen", "&kp LC(F)", "Strg+F", "find"], ["Ersetzen", "&kp LC(H)", "Strg+H", "replace"],
    ["Neu", "&kp LC(N)", "Strg+N", "fenster"], ["Öffnen", "&kp LC(O)", "Strg+O", "open"], ["Drucken", "&kp LC(P)", "Strg+P", "print"],
    ["Fett", "&kp LC(B)", "Strg+B", "bold"], ["Kursiv", "&kp LC(I)", "Strg+I", "italic"], ["Unterstrichen", "&kp LC(U)", "Strg+U", "underline"],
    ["Ohne Format", "&kp LC(LS(V))", "Strg+Umschalt+V", "einfügen text"], ["Wort löschen", "&kp LC(BSPC)", "Strg+Backspace", ""],
    ["Wort links", "&kp LC(LEFT)", "Strg+←", "bewegen"], ["Wort rechts", "&kp LC(RIGHT)", "Strg+→", "bewegen"],
    ["Neuer Tab", "&kp LC(T)", "Strg+T", "browser"], ["Tab schließen", "&kp LC(W)", "Strg+W", "browser"],
    ["Tab zurückholen", "&kp LC(LS(T))", "Strg+Umschalt+T", "browser"], ["Nächster Tab", "&kp LC(TAB)", "Strg+Tab", "browser"],
    ["Voriger Tab", "&kp LC(LS(TAB))", "Strg+Umschalt+Tab", "browser"], ["Adresszeile", "&kp LC(L)", "Strg+L", "browser"],
    ["Größer", "&kp LC(EQUAL)", "Strg+=", "zoom"], ["Kleiner", "&kp LC(MINUS)", "Strg+-", "zoom"], ["Zoom 100 %", "&kp LC(N0)", "Strg+0", "zoom"],
    ["Kommentar", "&kp LC(FSLH)", "Strg+/", "code programmieren"], ["Befehle", "&kp LC(LS(P))", "Strg+Umschalt+P", "vs code palette"],
    ["Fenster wechseln", "&kp LA(TAB)", "Alt+Tab", "programm"], ["Fenster schließen", "&kp LA(F4)", "Alt+F4", "programm beenden"],
    ["Ausschnitt", "&kp LG(LS(S))", "Win+Umschalt+S", "screenshot bildschirmfoto"], ["Zwischenablage", "&kp LG(V)", "Win+V", "verlauf"],
    ["Emojis", "&kp LG(DOT)", "Win+.", "smiley"], ["Sperren", "&kp LG(L)", "Win+L", "bildschirm lock"], ["Desktop", "&kp LG(D)", "Win+D", "minimieren"],
    ["Explorer", "&kp LG(E)", "Win+E", "dateien ordner"], ["Einstellungen", "&kp LG(I)", "Win+I", "windows"],
    ["Aufgabenansicht", "&kp LG(TAB)", "Win+Tab", "fenster"], ["Fenster links", "&kp LG(LEFT)", "Win+←", "andocken"],
    ["Fenster rechts", "&kp LG(RIGHT)", "Win+→", "andocken"], ["Maximieren", "&kp LG(UP)", "Win+↑", "fenster"],
    ["Desktop links", "&kp LC(LG(LEFT))", "Strg+Win+←", "virtuell"], ["Desktop rechts", "&kp LC(LG(RIGHT))", "Strg+Win+→", "virtuell"],
    ["Task-Manager", "&kp LC(LS(ESC))", "Strg+Umschalt+Esc", "prozesse"],
  ] },
  { id: "numbers", title: "F-Tasten & Ziffernblock", entries: [
    ...Array.from({ length: 24 }, (_, i) => [`F${i + 1}`, `&kp F${i + 1}`, "Funktionstaste", ""]),
    ..."7894561230".split("").map(c => [c, `&kp KP_N${c}`, "Ziffernblock", "numpad zahl"]),
    [".", "&kp KP_DOT", "Ziffernblock", "numpad punkt komma dezimal"], ["+", "&kp KP_PLUS", "Ziffernblock", "numpad plus"],
    ["-", "&kp KP_MINUS", "Ziffernblock", "numpad minus"], ["*", "&kp KP_MULTIPLY", "Ziffernblock", "numpad mal"],
    ["/", "&kp KP_SLASH", "Ziffernblock", "numpad geteilt"], ["Enter", "&kp KP_ENTER", "Ziffernblock", "numpad eingabe"],
    ["Num", "&kp KP_NUM", "Num Lock", "numpad"],
  ] },
  { id: "layers", title: "Ebenen & Umschalter", entries: [
    ["—", "&trans", "durchlässig: nimmt die Taste der Ebene darunter", "transparent leer"],
    ["Ohne Funktion", "&none", "tut nichts", "leer keine aus"],
    ["Lower", "&mo 1", "Ebene, solange gehalten", "layer"], ["Raise", "&mo 2", "Ebene, solange gehalten", "layer"],
    ["Adjust", "&mo 3", "Ebene, solange gehalten", "layer"],
    ["Lower einmal", "&sl 1", "Ebene nur für die nächste Taste", "layer sticky"], ["Raise einmal", "&sl 2", "Ebene nur für die nächste Taste", "layer sticky"],
    ["Lower an/aus", "&tog 1", "Ebene umschalten", "layer toggle"], ["Raise an/aus", "&tog 2", "Ebene umschalten", "layer toggle"],
    ["Adjust an/aus", "&tog 3", "Ebene umschalten", "layer toggle"], ["Nur Basis", "&to 0", "alle anderen Ebenen aus", "layer zurück"],
    ["Umschalt", "&kp LSHFT", "links", "shift"], ["Umschalt", "&kp RSHFT", "rechts", "shift"],
    ["Strg", "&kp LCTRL", "links", "ctrl control steuerung"], ["Strg", "&kp RCTRL", "rechts", "ctrl control steuerung"],
    ["Alt", "&kp LALT", "links", ""], ["AltGr", "&kp RALT", "Alt rechts", ""],
    ["Win", "&kp LGUI", "Windows links", "gui super"], ["Win", "&kp RGUI", "Windows rechts", "gui super"],
    ["Umschalt einmal", "&sk LSHFT", "nur für die nächste Taste", "shift sticky"], ["Strg einmal", "&sk LCTRL", "nur für die nächste Taste", "ctrl sticky"],
    ["Alt einmal", "&sk LALT", "nur für die nächste Taste", "sticky"], ["AltGr einmal", "&sk RALT", "nur für die nächste Taste", "sticky"],
    ["Win einmal", "&sk LGUI", "nur für die nächste Taste", "sticky windows"],
  ] },
  { id: "media", title: "Medien & Maus", entries: [
    ["Lauter", "&kp C_VOL_UP", "Lautstärke", "volume ton"], ["Leiser", "&kp C_VOL_DN", "Lautstärke", "volume ton"],
    ["Stumm", "&kp C_MUTE", "Ton aus", "mute"], ["Play/Pause", "&kp C_PP", "Wiedergabe", "musik"],
    ["Nächster Titel", "&kp C_NEXT", "Wiedergabe", "musik skip"], ["Voriger Titel", "&kp C_PREV", "Wiedergabe", "musik"],
    ["Stopp", "&kp C_STOP", "Wiedergabe", "musik"], ["Heller", "&kp C_BRI_UP", "Bildschirm", "helligkeit"],
    ["Dunkler", "&kp C_BRI_DN", "Bildschirm", "helligkeit"], ["Rechner", "&kp C_AL_CALC", "Programm starten", "taschenrechner calculator"],
    ["E-Mail", "&kp C_AL_EMAIL", "Programm starten", "mail"], ["Browser zurück", "&kp C_AC_BACK", "Seite", "web"],
    ["Browser vor", "&kp C_AC_FORWARD", "Seite", "web"], ["Neu laden", "&kp C_AC_REFRESH", "Seite", "web browser"],
    ["Startseite", "&kp C_AC_HOME", "Browser", "web"], ["Linksklick", "&mkp MB1", "Maustaste", "maus"],
    ["Rechtsklick", "&mkp MB2", "Maustaste", "maus"], ["Mittelklick", "&mkp MB3", "Maustaste", "maus"],
    ["Maus zurück", "&mkp MB4", "Maustaste", ""], ["Maus vor", "&mkp MB5", "Maustaste", ""],
    ["Maus ←", "&mmv MOVE_LEFT", "Zeiger bewegen", "links"], ["Maus ↓", "&mmv MOVE_DOWN", "Zeiger bewegen", "runter"],
    ["Maus ↑", "&mmv MOVE_UP", "Zeiger bewegen", "hoch"], ["Maus →", "&mmv MOVE_RIGHT", "Zeiger bewegen", "rechts"],
    ["Scrollen ↑", "&msc SCRL_UP", "Mausrad", "hoch"], ["Scrollen ↓", "&msc SCRL_DOWN", "Mausrad", "runter"],
    ["Scrollen ←", "&msc SCRL_LEFT", "Mausrad", "links"], ["Scrollen →", "&msc SCRL_RIGHT", "Mausrad", "rechts"],
  ] },
  { id: "system", title: "Bluetooth, Licht & System", entries: [
    ...[1, 2, 3, 4, 5].map(n => [`Gerät ${n}`, `&bt BT_SEL ${n - 1}`, "Bluetooth-Profil", "bt verbinden"]),
    ["Nächstes Gerät", "&bt BT_NXT", "Bluetooth-Profil", "bt"], ["Voriges Gerät", "&bt BT_PRV", "Bluetooth-Profil", "bt"],
    ["Kopplung löschen", "&bt BT_CLR", "nur aktuelles Profil", "bluetooth bt vergessen"],
    ["Alle löschen", "&bt BT_CLR_ALL", "alle Kopplungen", "bluetooth bt vergessen"],
    ["USB / Bluetooth", "&out OUT_TOG", "Ausgabe wechseln", "verbindung kabel"], ["Ausgabe USB", "&out OUT_USB", "nur Kabel", "verbindung"],
    ["Ausgabe Bluetooth", "&out OUT_BLE", "nur Funk", "verbindung"],
    ["Licht an/aus", "&rgb_ug RGB_TOG", "Beleuchtung", "rgb led"], ["Licht heller", "&rgb_ug RGB_BRI", "Beleuchtung", "rgb led helligkeit"],
    ["Licht dunkler", "&rgb_ug RGB_BRD", "Beleuchtung", "rgb led helligkeit"], ["Farbe +", "&rgb_ug RGB_HUI", "Beleuchtung", "rgb farbton"],
    ["Farbe −", "&rgb_ug RGB_HUD", "Beleuchtung", "rgb farbton"], ["Sättigung +", "&rgb_ug RGB_SAI", "Beleuchtung", "rgb"],
    ["Sättigung −", "&rgb_ug RGB_SAD", "Beleuchtung", "rgb"], ["Nächster Effekt", "&rgb_ug RGB_EFF", "Beleuchtung", "rgb animation"],
    ["Voriger Effekt", "&rgb_ug RGB_EFR", "Beleuchtung", "rgb animation"], ["Effekt schneller", "&rgb_ug RGB_SPI", "Beleuchtung", "rgb tempo"],
    ["Effekt langsamer", "&rgb_ug RGB_SPD", "Beleuchtung", "rgb tempo"],
    ["PC aus", "&kp K_PWR", "Power-Taste", "ausschalten herunterfahren"], ["PC schlafen", "&kp SYS_SLEEP", "Standby", "energie sparen"],
    ["PC wecken", "&kp SYS_WAKE", "aus dem Standby", ""], ["Tastatur-Neustart", "&sys_reset", "diese Hälfte", "reset"],
    ["Bootloader", "&bootloader", "diese Hälfte zum Flashen", "firmware update"],
  ] },
  { id: "game", title: "Spiel", entries: [
    ["Katze", "PET_CAT"], ["Capybara", "PET_CAPY"], ["Frosch", "PET_FROG"], ["Hamster", "PET_HAM"], ["Banane", "PET_BAN"], ["Tama", "PET_TAMA"],
    ["Hund", "PET_DOG"], ["Hase", "PET_BUN"], ["Pinguin", "PET_PING"], ["Axolotl", "PET_AXO"], ["Papagei", "PET_PARROT"], ["Betta", "PET_BETTA"],
  ].map(([name, code]) => [name, `&oled_action ${code}`, "Tier rufen oder heimschicken", "haustier oled spiel"]).concat([
    ["Überraschung", "PET_SURP", "jedes Mal etwas anderes"], ["Verstecken", "PET_HIDE", "danach Lower oder Raise tippen"],
    ["Festhalten", "PET_HOLD", "diese Gruppe bleibt"], ["Füttern", "PET_FEED", "alle fangen ihr Futter"],
    ["Streicheln", "PET_PAT", "gedrückt halten: schnurrt"], ["Ball", "PET_BALL", "zusammen spielen"],
    ["Spielen", "PET_PLAY", "gemeinsames Spiel"], ["Rufen", "PET_CALL", "alle kommen nach vorne"], ["Party", "PET_PARTY", "alle tanzen"],
    ["Schlafen", "PET_SLEEP", "ins Bett oder wecken"], ["Laser ←", "LASER_LT", "Laserpunkt"], ["Laser ↓", "LASER_DN", "Laserpunkt"],
    ["Laser ↑", "LASER_UP", "Laserpunkt"], ["Laser →", "LASER_RT", "Laserpunkt"], ["Status", "PET_CFG", "Anzeige auf den Displays"],
  ].map(([name, code, what]) => [name, `&oled_action ${code}`, what, "haustiere oled spiel tiere"])) },
];

/* ready-made pairs for the two knobs: turning right, turning left */
const knobCatalog = [
  ["Scrollen ↕", "&rot_msc SCRL_UP SCRL_DOWN", "hoch und runter"], ["Scrollen ↔", "&rot_msc SCRL_RIGHT SCRL_LEFT", "seitwärts"],
  ["Lautstärke", "&rot_kp C_VOL_UP C_VOL_DN", "lauter und leiser"], ["Titel", "&rot_kp C_NEXT C_PREV", "vor und zurück"],
  ["Helligkeit", "&rot_kp C_BRI_UP C_BRI_DN", "Bildschirm"], ["Maus ↔", "&rot_mmv MOVE_RIGHT MOVE_LEFT", "Zeiger seitwärts"],
  ["Maus ↕", "&rot_mmv MOVE_DOWN MOVE_UP", "Zeiger hoch und runter"], ["Pfeile ↔", "&rot_kp RIGHT LEFT", "Cursor seitwärts"],
  ["Pfeile ↕", "&rot_kp DOWN UP", "Cursor hoch und runter"], ["Seiten", "&rot_kp PG_DN PG_UP", "Bild runter und hoch"],
  ["Zoom", "&rot_kp LC(EQUAL) LC(MINUS)", "größer und kleiner"], ["Rückgängig", "&rot_kp LC(Y) LC(Z)", "wiederherstellen und rückgängig"],
  ["Tabs", "&rot_kp LC(TAB) LC(LS(TAB))", "nächster und voriger"], ["Laser ↔", "&laser_x", "Spiel: seitwärts"],
  ["Laser ↕", "&laser_y", "Spiel: hoch und runter"], ["Ohne Funktion", "&enc_noop", "tut nichts"],
];

/* Every key name of ZMK v0.3.0 (the version in west.yml), one code per line:
 * name | other names | the same as | description. The helper accepts only these. */
const zmkKeyTable = `
SYS_PWR|SYSTEM_POWER||System Power Down
SYS_SLEEP|SYSTEM_SLEEP||System Sleep
SYS_WAKE|SYSTEM_WAKE_UP||System Wake Up
A|||a and A
B|||b and B
C|||c and C
D|||d and D
E|||e and E
F|||f and F
G|||g and G
H|||h and H
I|||i and I
J|||j and J
K|||k and K
L|||l and L
M|||m and M
N|||n and N
O|||o and O
P|||p and P
Q|||q and Q
R|||r and R
S|||s and S
T|||t and T
U|||u and U
V|||v and V
W|||w and W
X|||x and X
Y|||y and Y
Z|||z and Z
N1|NUMBER_1||1 and ! (Exclamation)
EXCL|EXCLAMATION|LS(N1)|! (Exclamation)
N2|NUMBER_2||2 and @ (At sign)
AT|AT_SIGN|LS(N2)|@ (At sign)
N3|NUMBER_3||3 and # (Hash/Number)
HASH|POUND|LS(N3)|# (Hash/Number)
N4|NUMBER_4||4 and $ (Dollar)
DLLR|DOLLAR|LS(N4)|$ (Dollar)
N5|NUMBER_5||5 and % (Percent)
PRCNT|PERCENT|LS(N5)|% (Percent)
N6|NUMBER_6||6 and ^ (Caret)
CARET||LS(N6)|^ (Caret)
N7|NUMBER_7||7 and & (Ampersand)
AMPS|AMPERSAND|LS(N7)|& (Ampersand)
N8|NUMBER_8||8 and * (Asterisk)
STAR|ASTERISK ASTRK|LS(N8)|* (Asterisk)
N9|NUMBER_9||9 and ( (Left Parenthesis)
LPAR|LEFT_PARENTHESIS|LS(N9)|( (Left Parenthesis)
N0|NUMBER_0||0 and ) (Right Parenthesis)
RPAR|RIGHT_PARENTHESIS|LS(N0)|) (Right Parenthesis)
RET|RETURN ENTER||Return (Enter)
ESC|ESCAPE||Escape
BSPC|BACKSPACE||Backspace
TAB|||Tab
SPACE|||Space
MINUS|||- and _ (Minus and Underscore)
UNDER|UNDERSCORE|LS(MINUS)|_ (Underscore)
EQUAL|||= and + (Equal and Plus)
PLUS||LS(EQUAL)|+ (Plus)
LBKT|LEFT_BRACKET||[ and { (Left Bracket and Left Brace)
LBRC|LEFT_BRACE|LS(LBKT)|{ (Left Brace)
RBKT|RIGHT_BRACKET||] and } (Right Bracket and Right Brace)
RBRC|RIGHT_BRACE|LS(RBKT)|} (Right Brace)
BSLH|BACKSLASH||backslash and pipe (Backslash and Pipe)
PIPE||LS(BSLH)|pipe (Pipe)
NUHS|NON_US_HASH||Non-US # and ~ (Non-US Hash/Number and Tilde)
TILDE2||LS(NUHS)|~ (Tilde)
SEMI|SEMICOLON||; and : (Semicolon and Colon)
COLON||LS(SEMI)|: (Colon)
SQT|SINGLE_QUOTE APOSTROPHE APOS||' and " (Apostrophe and Quote)
DQT|DOUBLE_QUOTES|LS(SQT)|" (Quote)
GRAVE|||backtick and ~ (Grave Accent and Tilde)
TILDE||LS(GRAVE)|~ (Tilde)
COMMA|||, and < (Comma and Less Than)
LT|LESS_THAN|LS(COMMA)|< (Less Than)
DOT|PERIOD||. and > (Period and Greater Than)
GT|GREATER_THAN|LS(DOT)|> (Greater Than)
FSLH|SLASH||/ and ? (Forward Slash and Question)
QMARK|QUESTION|LS(FSLH)|? (Question)
CAPS|CAPSLOCK CLCK||Caps Lock
F1|||F1
F2|||F2
F3|||F3
F4|||F4
F5|||F5
F6|||F6
F7|||F7
F8|||F8
F9|||F9
F10|||F10
F11|||F11
F12|||F12
PSCRN|PRINTSCREEN||Print Screen
SLCK|SCROLLLOCK||Scroll Lock
PAUSE_BREAK|||Pause/Break
INS|INSERT||Insert
HOME|||Home
PG_UP|PAGE_UP||Page Up
DEL|DELETE||Delete
END|||End
PG_DN|PAGE_DOWN||Page Down
RIGHT|RIGHT_ARROW||Right Arrow
LEFT|LEFT_ARROW||Left Arrow
DOWN|DOWN_ARROW||Down Arrow
UP|UP_ARROW||Up Arrow
KP_NUM|KP_NUMLOCK KP_NLCK||Keypad Numlock and Clear
CLEAR2||LS(KP_NUM)|Keypad Clear
KP_SLASH|KP_DIVIDE||Keypad / (Slash/Divide)
KP_MULTIPLY|KP_ASTERISK||Keypad * (Multiply)
KP_MINUS|KP_SUBTRACT||Keypad - (Minus)
KP_PLUS|||Keypad + (Plus)
KP_ENTER|||Keypad Enter
KP_N1|KP_NUMBER_1||Keypad 1
KP_N2|KP_NUMBER_2||Keypad 2
KP_N3|KP_NUMBER_3||Keypad 3
KP_N4|KP_NUMBER_4||Keypad 4
KP_N5|KP_NUMBER_5||Keypad 5
KP_N6|KP_NUMBER_6||Keypad 6
KP_N7|KP_NUMBER_7||Keypad 7
KP_N8|KP_NUMBER_8||Keypad 8
KP_N9|KP_NUMBER_9||Keypad 9
KP_N0|KP_NUMBER_0||Keypad 0
KP_DOT|||Keypad . (Dot)
NUBS|NON_US_BACKSLASH NON_US_BSLH||Non-US backslash and pipe (Non-us Backslash and Pipe)
PIPE2||LS(NUBS)|Pipe
K_APP|K_APPLICATION K_CONTEXT_MENU K_CMENU||Application (Context Menu)
K_PWR|K_POWER||Power
KP_EQUAL|||Keypad = (Equal)
F13|||F13
F14|||F14
F15|||F15
F16|||F16
F17|||F17
F18|||F18
F19|||F19
F20|||F20
F21|||F21
F22|||F22
F23|||F23
F24|||F24
K_EXEC|K_EXECUTE||Execute
K_HELP|||Help
K_MENU|||Menu
K_SELECT|||Select
K_STOP|||Stop
K_REDO|K_AGAIN||Again
K_UNDO|||Undo
K_CUT|||Cut
K_COPY|||Copy
K_PASTE|||Paste
K_FIND|||Find
K_MUTE|||Mute
K_VOL_UP|K_VOLUME_UP||Volume Up
K_VOL_DN|K_VOLUME_DOWN||Volume Down
LCAPS|LOCKING_CAPS||Locking Caps Lock
LNLCK|LOCKING_NUM||Locking Num Lock
LSLCK|LOCKING_SCROLL||Locking Scroll Lock
KP_COMMA|||Keypad , (Comma)
KP_EQUAL_AS400|||Keypad = (Equal) AS/400
INT1|INTERNATIONAL_1 INT_RO||International 1
INT2|INTERNATIONAL_2 INT_KATAKANAHIRAGANA INT_KANA||International 2
INT3|INTERNATIONAL_3 INT_YEN||International 3
INT4|INTERNATIONAL_4 INT_HENKAN||International 4
INT5|INTERNATIONAL_5 INT_MUHENKAN||International 5
INT6|INTERNATIONAL_6 INT_KPJPCOMMA||International 6
INT7|INTERNATIONAL_7||International 7
INT8|INTERNATIONAL_8||International 8
INT9|INTERNATIONAL_9||International 9
LANG1|LANGUAGE_1 LANG_HANGEUL||Language 1
LANG2|LANGUAGE_2 LANG_HANJA||Language 2
LANG3|LANGUAGE_3 LANG_KATAKANA||Language 3
LANG4|LANGUAGE_4 LANG_HIRAGANA||Language 4
LANG5|LANGUAGE_5 LANG_ZENKAKUHANKAKU||Language 5
LANG6|LANGUAGE_6||Language 6
LANG7|LANGUAGE_7||Language 7
LANG8|LANGUAGE_8||Language 8
LANG9|LANGUAGE_9||Language 9
ALT_ERASE|||Alternate Erase
SYSREQ|ATTENTION||SysReq/Attention
K_CANCEL|||Cancel
CLEAR|||Clear
PRIOR|||Prior
RET2|RETURN2||Return
SEPARATOR|||Separator
OUT|||Out
OPER|||Oper
CLEAR_AGAIN|||Clear/Again
CRSEL|||CrSel/Props
EXSEL|||ExSel
KP_LPAR|KP_LEFT_PARENTHESIS||Keypad ( (Left Parenthesis)
KP_RPAR|KP_RIGHT_PARENTHESIS||Keypad ) (Right Parenthesis)
KP_CLEAR|||Keypad Clear
LCTRL|LEFT_CONTROL||Left Control
LSHFT|LEFT_SHIFT LSHIFT||Left Shift
LALT|LEFT_ALT||Left Alt
LGUI|LEFT_GUI LEFT_WIN LWIN LEFT_COMMAND LCMD LEFT_META LMETA||Left GUI (Windows / Command / Meta)
RCTRL|RIGHT_CONTROL||Right Control
RSHFT|RIGHT_SHIFT RSHIFT||Right Shift
RALT|RIGHT_ALT||Right Alt
RGUI|RIGHT_GUI RIGHT_WIN RWIN RIGHT_COMMAND RCMD RIGHT_META RMETA||Right GUI (Windows / Command / Meta)
K_PP|K_PLAY_PAUSE||Play/Pause
K_STOP2|||Stop
K_PREV|K_PREVIOUS||Previous
K_NEXT|||Next
K_EJECT|||Eject
K_VOL_UP2|K_VOLUME_UP2||Volume Up
K_VOL_DN2|K_VOLUME_DOWN2||Volume Down
K_MUTE2|||Mute
K_WWW|||WWW
K_BACK|||Back
K_FORWARD|||Forward
K_STOP3|||Stop
K_FIND2|||Find
K_SCROLL_UP|||Scroll Up
K_SCROLL_DOWN|||Scroll Down
K_EDIT|||Edit
K_SLEEP|||Sleep
K_LOCK|K_SCREENSAVER K_COFFEE||Lock
K_REFRESH|||Refresh
K_CALC|K_CALCULATOR||Calculator
C_PWR|C_POWER||Power
C_RESET|||Reset
C_SLEEP|||Sleep
C_SLEEP_MODE|||Sleep Mode
C_MENU|||Menu
C_MENU_PICK|C_MENU_SELECT||Menu Pick
C_MENU_UP|||Menu Up
C_MENU_DOWN|||Menu Down
C_MENU_LEFT|||Menu Left
C_MENU_RIGHT|||Menu Right
C_MENU_ESC|C_MENU_ESCAPE||Menu Escape
C_MENU_INC|C_MENU_INCREASE||Menu Value Increase
C_MENU_DEC|C_MENU_DECREASE||Menu Value Decrease
C_DATA_ON_SCREEN|||Data On Screen
C_CAPTIONS|C_SUBTITLES||Closed Caption
C_SNAPSHOT|||Snapshot
C_PIP|||Picture-in-Picture Toggle
C_RED|C_RED_BUTTON||Red Menu Button
C_GREEN|C_GREEN_BUTTON||Green Menu Button
C_BLUE|C_BLUE_BUTTON||Blue Menu Button
C_YELLOW|C_YELLOW_BUTTON||Yellow Menu Button
C_ASPECT|||Aspect
C_BRI_UP|C_BRIGHTNESS_INC C_BRI_INC||Display Brightness Increment
C_BRI_DN|C_BRIGHTNESS_DEC C_BRI_DEC||Display Brightness Decrement
C_BKLT_TOG|C_BACKLIGHT_TOGGLE||Display Backlight Toggle
C_BRI_MIN|C_BRIGHTNESS_MINIMUM||Display Set Brightness to Minimum
C_BRI_MAX|C_BRIGHTNESS_MAXIMUM||Display Set Brightness to Maximum
C_BRI_AUTO|C_BRIGHTNESS_AUTO||Display Set Auto Brightness
C_MODE_STEP|C_MEDIA_STEP||Mode Step
C_CHAN_LAST|C_RECALL_LAST||Recall Last
C_MEDIA_COMPUTER|||Media Select Computer
C_MEDIA_TV|||Media Select TV
C_MEDIA_WWW|||Media Select WWW
C_MEDIA_DVD|||Media Select DVD
C_MEDIA_PHONE|||Media Select Telephone
C_MEDIA_GUIDE|||Media Select Program Guide
C_MEDIA_VIDEOPHONE|||Media Select Video Phone
C_MEDIA_GAMES|||Media Select Games
C_MEDIA_MESSAGES|||Media Select Messages
C_MEDIA_CD|||Media Select CD
C_MEDIA_VCR|||Media Select VCR
C_MEDIA_TUNER|||Media Select Tuner
C_QUIT|||Quit
C_HELP|||Help
C_MEDIA_TAPE|||Media Select Tape
C_MEDIA_CABLE|||Media Select Cable
C_MEDIA_SATELLITE|||Media Select Satellite
C_MEDIA_HOME|||Media Select Home
C_CHAN_INC|C_CHANNEL_INC||Channel Increment
C_CHAN_DEC|C_CHANNEL_DEC||Channel Decrement
C_MEDIA_VCR_PLUS|||VCR Plus
C_PLAY|||Play
C_PAUSE|||Pause
C_REC|C_RECORD||Record
C_FF|C_FAST_FORWARD||Fast Forward
C_RW|C_REWIND||Rewind
C_NEXT|||Scan Next Track
C_PREV|C_PREVIOUS||Scan Previous Track
C_STOP|||Stop
C_EJECT|||Eject
C_SHUFFLE|C_RANDOM_PLAY||Random Play
C_REPEAT|||Repeat
C_SLOW2|C_SLOW_TRACKING||Slow Tracking
C_STOP_EJECT|||Stop/Eject
C_PP|C_PLAY_PAUSE||Play/Pause
C_VOICE_COMMAND|||Voice Command
C_MUTE|||Mute
C_BASS_BOOST|||Bass Boost
C_VOL_UP|C_VOLUME_UP||Volume Increment
C_VOL_DN|C_VOLUME_DOWN||Volume Decrement
C_SLOW|||Slow
C_ALT_AUDIO_INC|C_ALTERNATE_AUDIO_INCREMENT||Alternate Audio Increment
C_AL_CCC|||AL Consumer Control Configuration
C_AL_WORD|||AL Word Processor
C_AL_TEXT_EDITOR|||AL Text Editor
C_AL_SHEET|C_AL_SPREADSHEET||AL Spreadsheet
C_AL_GRAPHICS_EDITOR|||AL Graphics Editor
C_AL_PRESENTATION|||AL Presentation App
C_AL_DB|C_AL_DATABASE||AL Database App
C_AL_MAIL|C_AL_EMAIL||AL Email Reader
C_AL_NEWS|||AL Newsreader
C_AL_VOICEMAIL|||AL Voicemail
C_AL_CONTACTS|C_AL_ADDRESS_BOOK||AL Contacts/Address Book
C_AL_CAL|C_AL_CALENDAR||AL Calendar/Schedule
C_AL_TASK_MANAGER|||AL Task/Project Manager
C_AL_JOURNAL|||AL Log/Journal/Timecard
C_AL_FINANCE|||AL Checkbook/Finance
C_AL_CALC|C_AL_CALCULATOR||AL Calculator
C_AL_AV_CAPTURE_PLAYBACK|||AL A/V Capture/Playback
C_AL_MY_COMPUTER|||AL Local Machine Browser
C_AL_WWW|||AL Internet Browser
C_AL_CHAT|C_AL_NETWORK_CHAT||AL Network Chat
C_AL_LOGOFF|||AL Logoff
C_AL_LOCK|C_AL_SCREENSAVER C_AL_COFFEE||AL Terminal Lock/Screensaver
C_AL_CONTROL_PANEL|||AL Control Panel
C_AL_SELECT_TASK|||AL Select Task/Application
C_AL_NEXT_TASK|||AL Next Task/Application
C_AL_PREV_TASK|C_AL_PREVIOUS_TASK||AL Previous Task/Application
C_AL_HELP|||AL Integrated Help Center
C_AL_DOCS|C_AL_DOCUMENTS||AL Documents
C_AL_SPELL|C_AL_SPELLCHECK||AL Spell Check
C_AL_KEYBOARD_LAYOUT|||AL Keyboard Layout
C_AL_SCREEN_SAVER|||AL Screen Saver
C_AL_FILES|C_AL_FILE_BROWSER||AL File Browser
C_AL_IMAGES|C_AL_IMAGE_BROWSER||AL Image Browser
C_AL_AUDIO|C_AL_AUDIO_BROWSER C_AL_MUSIC||AL Audio Browser
C_AL_MOVIES|C_AL_MOVIE_BROWSER||AL Movie Browser
C_AL_IM|C_AL_INSTANT_MESSAGING||AL Instant Messaging
C_AL_TIPS|C_AL_OEM_FEATURES C_AL_TUTORIAL||AL OEM Features/Tips/Tutorial Browser
C_AC_NEW|||AC New
C_AC_OPEN|||AC Open
C_AC_CLOSE|||AC Close
C_AC_EXIT|||AC Exit
C_AC_SAVE|||AC Save
C_AC_PRINT|||AC Print
C_AC_PROPS|C_AC_PROPERTIES||AC Properties
C_AC_UNDO|||AC Undo
C_AC_COPY|||AC Copy
C_AC_CUT|||AC Cut
C_AC_PASTE|||AC Paste
C_AC_FIND|||AC Find
C_AC_SEARCH|||AC Search
C_AC_GOTO|||AC Go To
C_AC_HOME|||AC Home
C_AC_BACK|||AC Back
C_AC_FORWARD|||AC Forward
C_AC_STOP|||AC Stop
C_AC_REFRESH|||AC Refresh
C_AC_BOOKMARKS|C_AC_FAVORITES C_AC_FAVOURITES||AC Bookmarks
C_AC_ZOOM_IN|||AC Zoom In
C_AC_ZOOM_OUT|||AC Zoom Out
C_AC_ZOOM|||AC Zoom
C_AC_VIEW_TOGGLE|||AC View Toggle
C_AC_SCROLL_UP|||AC Scroll Up
C_AC_SCROLL_DOWN|||AC Scroll Down
C_AC_EDIT|||AC Edit
C_AC_CANCEL|||AC Cancel
C_AC_INS|C_AC_INSERT||AC Insert Mode
C_AC_DEL|||AC Delete
C_AC_REDO|||AC Redo/Repeat
C_AC_REPLY|||AC Reply
C_AC_FORWARD_MAIL|||AC Forward Msg
C_AC_SEND|||AC Send
C_AC_DESKTOP_SHOW_ALL_WINDOWS|||AC Desktop Show All Windows
C_AC_DESKTOP_SHOW_ALL_APPLICATIONS|||AC Desktop Show All Applications
C_KBIA_PREV|C_KEYBOARD_INPUT_ASSIST_PREVIOUS||Keyboard Input Assist Previous
C_KBIA_NEXT|C_KEYBOARD_INPUT_ASSIST_NEXT||Keyboard Input Assist Next
C_KBIA_PREV_GRP|C_KEYBOARD_INPUT_ASSIST_PREVIOUS_GROUP||Keyboard Input Assist Previous Group
C_KBIA_NEXT_GRP|C_KEYBOARD_INPUT_ASSIST_NEXT_GROUP||Keyboard Input Assist Next Group
C_KBIA_ACCEPT|C_KEYBOARD_INPUT_ASSIST_ACCEPT||Keyboard Input Assist Accept
C_KBIA_CANCEL|C_KEYBOARD_INPUT_ASSIST_CANCEL||Keyboard Input Assist Cancel
GLOBE|C_AC_NEXT_KEYBOARD_LAYOUT_SELECT||Apple Globe key
`;
