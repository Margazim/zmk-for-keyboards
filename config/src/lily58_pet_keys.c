/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * What the pets notice of your typing: shortcuts, signs, rhythm and a list of
 * words. Nothing that is typed gets stored: for every word on the list there is
 * only a counter of how many letters have fitted so far.
 *
 * The PC uses US-International, so the letter keys send their own letters and
 * the umlauts come with AltGr.
 */

#include <stddef.h>

#include "lily58_pet_internal.h"

/* 1 2 3 4 stand for the letters a-umlaut, o-umlaut, u-umlaut and sharp s */
const struct lp_word lp_words[] = {
    /* a pet hears its name */
    {"katze", LP_SAID_NAME, LP_CAT},
    {"kater", LP_SAID_NAME, LP_CAT},
    {"miau", LP_SAID_NAME, LP_CAT},
    {"capybara", LP_SAID_NAME, LP_CAPY},
    {"capy", LP_SAID_NAME, LP_CAPY},
    {"frosch", LP_SAID_NAME, LP_FROG},
    {"quak", LP_SAID_NAME, LP_FROG},
    {"hamster", LP_SAID_NAME, LP_HAM},
    {"banane", LP_SAID_NAME, LP_BANANA},
    {"tama", LP_SAID_NAME, LP_TAMA},
    {"hund", LP_SAID_NAME, LP_DOG},
    {"wuff", LP_SAID_NAME, LP_DOG},
    {"hase", LP_SAID_NAME, LP_BUNNY},
    {"h1schen", LP_SAID_NAME, LP_BUNNY},
    {"pinguin", LP_SAID_NAME, LP_PENGUIN},
    {"axolotl", LP_SAID_NAME, LP_AXOLOTL},
    {"papagei", LP_SAID_NAME, LP_PARROT},
    {"betta", LP_SAID_NAME, LP_BETTA},
    {"fisch", LP_SAID_NAME, LP_BETTA},
    /* manners */
    {"hallo", LP_SAID_HELLO, 0},
    {"hi", LP_SAID_HELLO, 0},
    {"hey", LP_SAID_HELLO, 0},
    {"moin", LP_SAID_HELLO, 0},
    {"servus", LP_SAID_HELLO, 0},
    {"hello", LP_SAID_HELLO, 0},
    {"ciao", LP_SAID_HELLO, 0},
    {"bye", LP_SAID_HELLO, 0},
    {"tsch3ss", LP_SAID_HELLO, 0},
    {"danke", LP_SAID_LOVE, 0},
    {"dankesch2n", LP_SAID_LOVE, 0},
    {"merci", LP_SAID_LOVE, 0},
    {"thanks", LP_SAID_LOVE, 0},
    {"liebe", LP_SAID_LOVE, 0},
    {"love", LP_SAID_LOVE, 0},
    {"s34", LP_SAID_LOVE, 0},
    /* feelings */
    {"haha", LP_SAID_LAUGH, 0},
    {"hahaha", LP_SAID_LAUGH, 0},
    {"hihi", LP_SAID_LAUGH, 0},
    {"hehe", LP_SAID_LAUGH, 0},
    {"lol", LP_SAID_LAUGH, 0},
    {"xd", LP_SAID_LAUGH, 0},
    {"witzig", LP_SAID_LAUGH, 0},
    {"lustig", LP_SAID_LAUGH, 0},
    {"super", LP_SAID_BRAVO, 0},
    {"toll", LP_SAID_BRAVO, 0},
    {"geil", LP_SAID_BRAVO, 0},
    {"juhu", LP_SAID_BRAVO, 0},
    {"wow", LP_SAID_BRAVO, 0},
    {"perfekt", LP_SAID_BRAVO, 0},
    {"bravo", LP_SAID_BRAVO, 0},
    {"fertig", LP_SAID_BRAVO, 0},
    {"geschafft", LP_SAID_BRAVO, 0},
    {"mist", LP_SAID_SAD, 0},
    {"schei4e", LP_SAID_SAD, 0},
    {"scheisse", LP_SAID_SAD, 0},
    {"fuck", LP_SAID_SAD, 0},
    {"shit", LP_SAID_SAD, 0},
    {"argh", LP_SAID_SAD, 0},
    {"traurig", LP_SAID_SAD, 0},
    {"stress", LP_SAID_SAD, 0},
    {"m3de", LP_SAID_TIRED, 0},
    {"schlafen", LP_SAID_TIRED, 0},
    {"bett", LP_SAID_TIRED, 0},
    {"montag", LP_SAID_TIRED, 0},
    /* eating and drinking */
    {"pizza", LP_SAID_FOOD, 0},
    {"hunger", LP_SAID_FOOD, 0},
    {"essen", LP_SAID_FOOD, 0},
    {"kuchen", LP_SAID_FOOD, 0},
    {"mittagessen", LP_SAID_FOOD, 0},
    {"burger", LP_SAID_FOOD, 0},
    {"snack", LP_SAID_FOOD, 0},
    {"lecker", LP_SAID_FOOD, 0},
    {"kaffee", LP_SAID_COFFEE, 0},
    {"coffee", LP_SAID_COFFEE, 0},
    {"espresso", LP_SAID_COFFEE, 0},
    {"tee", LP_SAID_COFFEE, 0},
    /* celebrating */
    {"party", LP_SAID_PARTY, 0},
    {"feiern", LP_SAID_PARTY, 0},
    {"disco", LP_SAID_PARTY, 0},
    {"feierabend", LP_SAID_PARTY, 0},
    {"wochenende", LP_SAID_PARTY, 0},
    {"freitag", LP_SAID_PARTY, 0},
    {"geburtstag", LP_SAID_BIRTHDAY, 0},
    {"gl3ckwunsch", LP_SAID_BIRTHDAY, 0},
    {"musik", LP_SAID_MUSIC, 0},
    {"song", LP_SAID_MUSIC, 0},
    {"lied", LP_SAID_MUSIC, 0},
    /* weather and the time of day */
    {"regen", LP_SAID_WEATHER, LP_RAIN},
    {"schnee", LP_SAID_WEATHER, LP_SNOW},
    {"winter", LP_SAID_WEATHER, LP_SNOW},
    {"weihnachten", LP_SAID_WEATHER, LP_SNOW},
    {"wind", LP_SAID_WEATHER, LP_WIND},
    {"sturm", LP_SAID_WEATHER, LP_STORM},
    {"gewitter", LP_SAID_WEATHER, LP_STORM},
    {"sonne", LP_SAID_WEATHER, LP_CLEAR},
    {"regenbogen", LP_SAID_WEATHER, LP_RAINBOW},
    {"nebel", LP_SAID_WEATHER, LP_FOG},
    {"blitz", LP_SAID_NATURE, LP_LIGHTNING},
    {"donner", LP_SAID_NATURE, LP_LIGHTNING},
    {"erdbeben", LP_SAID_NATURE, LP_EARTHQUAKE},
    {"sternschnuppe", LP_SAID_NATURE, LP_METEORS},
    {"sternschnuppen", LP_SAID_NATURE, LP_METEORS},
    {"polarlicht", LP_SAID_NATURE, LP_AURORA},
    {"tornado", LP_SAID_NATURE, LP_WHIRL},
    {"nacht", LP_SAID_NIGHT, 0},
    {"mond", LP_SAID_NIGHT, 0},
    {"sterne", LP_SAID_NIGHT, 0},
    /* an outing */
    {"strand", LP_SAID_PLACE, LP_BEACH},
    {"meer", LP_SAID_PLACE, LP_BEACH},
    {"urlaub", LP_SAID_PLACE, LP_BEACH},
    {"wald", LP_SAID_PLACE, LP_FOREST},
    {"wiese", LP_SAID_PLACE, LP_MEADOW},
    {"garten", LP_SAID_PLACE, LP_MEADOW},
    {"zuhause", LP_SAID_PLACE, LP_ROOM},
    {"haus", LP_SAID_PLACE, LP_ROOM},
    /* somebody passing by */
    {"ufo", LP_SAID_VISITOR, LP_UFO},
    {"alien", LP_SAID_VISITOR, LP_UFO},
    {"geist", LP_SAID_VISITOR, LP_GHOST},
    {"gespenst", LP_SAID_VISITOR, LP_GHOST},
    {"zug", LP_SAID_VISITOR, LP_TRAIN},
    {"bahn", LP_SAID_VISITOR, LP_TRAIN},
    {"igel", LP_SAID_VISITOR, LP_HEDGEHOG},
    {"ente", LP_SAID_VISITOR, LP_DUCKS},
    {"enten", LP_SAID_VISITOR, LP_DUCKS},
    {"maulwurf", LP_SAID_VISITOR, LP_MOLE},
    {"schnecke", LP_SAID_VISITOR, LP_SNAIL},
    {"ballon", LP_SAID_VISITOR, LP_BALLOON},
    {"mail", LP_SAID_VISITOR, LP_PLANE},
    {"brief", LP_SAID_VISITOR, LP_PLANE},
    /* and the rest */
    {"ball", LP_SAID_BALL, 0},
    {"fu4ball", LP_SAID_BALL, 0},
    {"spielen", LP_SAID_BALL, 0},
    {"bug", LP_SAID_BUG, 0},
    {"bugs", LP_SAID_BUG, 0},
    {"fehler", LP_SAID_BUG, 0},
    {"error", LP_SAID_BUG, 0},
    {"zauber", LP_SAID_MAGIC, 0},
    {"zaubern", LP_SAID_MAGIC, 0},
    {"magie", LP_SAID_MAGIC, 0},
    {"kost3m", LP_SAID_MAGIC, 0},
    {"meeting", LP_SAID_MEETING, 0},
    {"chef", LP_SAID_MEETING, 0},
    {"feuer", LP_SAID_FIRE, 0},
    {"lagerfeuer", LP_SAID_FIRE, 0},
    {"geschenk", LP_SAID_GIFT, 0},
    {"blume", LP_SAID_GIFT, 0},
    {"blumen", LP_SAID_GIFT, 0},
};
const int lp_word_count = (int)(sizeof(lp_words) / sizeof(lp_words[0]));
_Static_assert(sizeof(lp_words) / sizeof(lp_words[0]) <= LP_MAX_WORDS, "raise LP_MAX_WORDS");

/* HID modifier bits, left and right, and the key codes of the keyboard page */
enum { M_CTRL = 0x11, M_SHIFT = 0x22, M_ALT = 0x04, M_ALTGR = 0x40, M_WIN = 0x88 };
enum {
    K_A = 0x04,
    K_Z = 0x1D,
    K_1 = 0x1E,
    K_0 = 0x27,
    K_RETURN = 0x28,
    K_ESCAPE,
    K_BACK,
    K_TABULATOR,
    K_BLANK,
    K_DASH,
    K_EQUALS,
    K_COLON = 0x33,
    K_LESS = 0x36,
    K_SLASH = 0x38,
    K_CAPSLOCK = 0x39,
    K_F4 = 0x3D,
    K_PRINT = 0x46,
    K_ENTF = 0x4C,
    K_GO_RIGHT = 0x4F,
    K_GO_LEFT,
    K_GO_DOWN,
    K_GO_UP,
    K_PAD_MINUS = 0x56,
    K_PAD_PLUS,
    K_PAD_1 = 0x59,
    K_PAD_0 = 0x62,
};
#define K_LETTER(c) (K_A + (c) - 'a')

#define NO_MATCH 0xFF

static void forget_word(struct lp_keys *k, uint8_t to) {
    for (int i = 0; i < lp_word_count; i++) {
        k->fitted[i] = to;
    }
}

/* letter: as spelled in the list */
static void spell(struct lp_keys *k, char letter) {
    for (int i = 0; i < lp_word_count; i++) {
        uint8_t n = k->fitted[i];
        if (n != NO_MATCH) { /* past the end there is a 0, which never fits */
            k->fitted[i] = lp_words[i].text[n] == letter ? (uint8_t)(n + 1) : NO_MATCH;
        }
    }
}

/* The word is over. Returns its number + 1, or 0. */
static uint8_t finish_word(struct lp_keys *k) {
    uint8_t found = 0;
    for (int i = 0; i < lp_word_count; i++) {
        if (k->fitted[i] != NO_MATCH && k->fitted[i] > 0 && lp_words[i].text[k->fitted[i]] == 0) {
            found = (uint8_t)(i + 1);
        }
    }
    forget_word(k, 0);
    return found;
}

static int media(uint16_t code) {
    switch (code) {
    case 0xE9:
        return LP_WORK_LOUDER;
    case 0xEA:
        return LP_WORK_QUIETER;
    case 0xE2:
        return LP_WORK_MUTE;
    case 0xCD: /* play/pause, next and previous track */
    case 0xB5:
    case 0xB6:
        return LP_WORK_MUSIC;
    default:
        return -1;
    }
}

static int shortcut(uint16_t code, uint8_t mods) {
    bool shift = (mods & M_SHIFT) != 0;
    if (mods & M_WIN) {
        return code == K_LETTER('l')            ? LP_WORK_LOCK
               : code == K_LETTER('d')          ? LP_WORK_DESKTOP
               : code == K_LETTER('s') && shift ? LP_WORK_PHOTO /* the snipping tool */
                                                : -1;
    }
    if (mods & M_ALT) {
        return code == K_TABULATOR ? LP_WORK_SWITCH : code == K_F4 ? LP_WORK_CLOSE : -1;
    }
    switch (code) {
    case K_LETTER('s'):
        return LP_WORK_SAVE;
    case K_LETTER('z'):
        return shift ? LP_WORK_REDO : LP_WORK_UNDO;
    case K_LETTER('y'):
        return LP_WORK_REDO;
    case K_LETTER('c'):
        return LP_WORK_COPY;
    case K_LETTER('x'):
        return LP_WORK_CUT;
    case K_LETTER('v'):
        return LP_WORK_PASTE;
    case K_LETTER('f'):
        return LP_WORK_FIND;
    case K_LETTER('a'):
        return LP_WORK_ALL;
    case K_LETTER('n'):
    case K_LETTER('t'):
        return LP_WORK_NEW;
    case K_LETTER('w'):
        return LP_WORK_CLOSE;
    case K_LETTER('p'):
        return shift ? -1 : LP_WORK_PRINT;
    case K_TABULATOR:
        return LP_WORK_SWITCH;
    case K_RETURN:
        return LP_WORK_SEND;
    case K_EQUALS:
    case K_PAD_PLUS:
        return LP_WORK_ZOOM_IN;
    case K_DASH:
    case K_PAD_MINUS:
        return LP_WORK_ZOOM_OUT;
    default:
        return -1;
    }
}

/* :) :( :D <3 - eyes first, a nose is allowed */
static int face_of(struct lp_keys *k, uint16_t code, bool shift) {
    char eyes = k->sign;
    k->sign = 0;
    if (eyes == ':') {
        if (code == K_DASH && !shift) {
            k->sign = ':';
        } else if (shift && code == K_0) {
            return LP_WORK_SMILE;
        } else if (shift && code == K_0 - 1) {
            return LP_WORK_FROWN;
        } else if (shift && code == K_LETTER('d')) {
            return LP_WORK_LAUGH;
        }
    } else if (eyes == '<' && !shift && code == K_1 + 2) {
        return LP_WORK_HEARTS;
    }
    if (code == K_COLON) { /* the colon, or the semicolon for a wink */
        k->sign = ':';
    } else if (shift && code == K_LESS) {
        k->sign = '<';
    }
    return -1;
}

void lp_keys_press(struct lp_keys *k, uint16_t page, uint16_t code, uint8_t mods,
                   struct lp_news *news) {
    *news = (struct lp_news){0};
    int work = -1;

    if (page == 0x0C) { /* media keys */
        work = media(code);
        news->work = work >= 0 ? 1u << work : 0;
        return;
    }
    if (page != 0x07 || code >= 0xE0) { /* a modifier by itself says nothing */
        return;
    }
    news->typed = true;
    news->enter = code == K_RETURN;
    news->backspace = code == K_BACK;

    k->same = code == k->last ? (uint8_t)imin(k->same + 1, 250) : 1;
    k->last = code;

    bool altgr = (mods & M_ALTGR) != 0, shift = (mods & M_SHIFT) != 0;
    if ((mods & (M_WIN | M_ALT)) || ((mods & M_CTRL) && !altgr)) {
        work = shortcut(code, mods);
        news->work = work >= 0 ? 1u << work : 0;
        forget_word(k, 0);
        k->sign = 0;
        k->digits = 0;
        return;
    }

    if (code >= K_GO_RIGHT && code <= K_GO_UP) {
        static const uint8_t looks[] = {LP_LOOK_RIGHT, LP_LOOK_LEFT, LP_LOOK_DOWN, LP_LOOK_UP};
        news->arrow = looks[code - K_GO_RIGHT];
        forget_word(k, 0);
        return;
    }
    news->beat = k->same >= 4 && code != K_BACK && code != K_ENTF;

    bool digit = !shift && !altgr &&
                 ((code >= K_1 && code <= K_0) || (code >= K_PAD_1 && code <= K_PAD_0));
    k->digits = digit ? (uint8_t)imin(k->digits + 1, 250) : 0;

    work = altgr ? -1 : face_of(k, code, shift);
    if (work < 0) {
        work = k->digits == 6                       ? LP_WORK_COUNTING
               : code == K_ESCAPE                   ? LP_WORK_ESCAPE
               : code == K_CAPSLOCK                 ? LP_WORK_CAPS
               : code == K_PRINT                    ? LP_WORK_PHOTO
               : shift && !altgr && code == K_1     ? LP_WORK_EXCLAIM
               : shift && !altgr && code == K_SLASH ? LP_WORK_ASK
                                                    : -1;
    }
    news->work = work >= 0 ? 1u << work : 0;

    if (code >= K_A && code <= K_Z) {
        char letter = (char)('a' + code - K_A);
        if (altgr) {
            letter = letter == 'q' ? '1' : letter == 'p' ? '2' : letter == 'y' ? '3' : letter == 's' ? '4' : '?';
        }
        spell(k, letter);
    } else if (code == K_BACK || digit) {
        forget_word(k, NO_MATCH); /* until the next word begins */
    } else if (code == K_ESCAPE) {
        forget_word(k, 0);
    } else { /* a blank or a punctuation mark */
        news->word = finish_word(k);
    }
}
