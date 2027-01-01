// out-in: the choice of the source on the input screen, between the ear and the name OUT-IN.
//
// The ochre knob does nothing on OUT-IN in the firmware. Here it chooses, with the same count of detents for a step as
// the blue knob has for the inputs, and stops at both ends. The word is written over OUT-IN with the firmware's own
// label, in the letters, the size and the place of TE's, one line higher, in the ochre that the radio's frequency takes.
// It shows while OUT-IN is the input. Nothing of the screen's picture is changed.

#include "build_r6e_card.h"
#include "page.h"

typedef int i32;
typedef unsigned int u32;
typedef unsigned char u8;

#define SHOWN_INPUT   (*(const volatile u32*)0x84c9ae2cu)   // the input the screen shows: 4 is OUT-IN
#define OCHRE         (*(const volatile u32*)0x84c96ae0u)   // the unit's ochre, as the radio's frequency takes it
#define STROKE_ROOM   (*(const volatile i32*)0x84c9786cu)   // what a label takes off its place, ten bits behind the point
#define SCREEN_PLACE  ((const volatile i32*)0x0802fec8u)    // the matrix a screen is drawn with
#define LABEL_MAKE    ((void (*)(void*, i32 x, i32 y, i32 size, const u32* colour, i32 align))0x8fc3a1d0u)
#define LABEL_TEXT    ((void (*)(void*, const char*))0x8fc3a436u)

enum { OUT_IN_SHOWN = 4, LINE = -16, HIDDEN = 0x5c, SAVE_AFTER = 1500, DETENTS = 4 };

extern "C" const Op1fCard op1f_card_out_in OP1F_NAMED("op1f_card_out_in");

static const char* const WORDS[4] = {"mixer", "eq", "fx", "master"};
static const char FILE_NAME[] = "source";

static volatile i32 chosen = MASTER;
static volatile bool turned;                                // the knob has chosen since the last look
static i32 place = -1;                                      // the knob's place in detents, the key thread's

int page_source() { return chosen; }

static inline i32 word(const void* of, u32 at) { return *(const volatile i32*)((const u8*)of + at); }

// The ochre knob on OUT-IN, on the key thread. `input` is the blue knob's own record: +0xc its detents for a step.
extern "C" void oi_turn(const void* input, i32 amount) OP1F_NAMED("op1f_oi_turn");
extern "C" void oi_turn(const void* input, i32 amount) {
    i32 step = word(input, 0xc);
    if (step < 1 || step > 64) step = DETENTS;
    const i32 was = chosen;
    if (place < was * step || place >= (was + 1) * step) place = was * step;
    place += (i32)(short)amount >> 10;
    if (place < 0) place = 0;
    if (place > MASTER * step) place = MASTER * step;
    i32 now = 0;
    for (i32 left = place; left >= step; left -= step) ++now;
    if (now == was) return;
    chosen = now;
    turned = true;
}

// The parts of a screen's picture from its document (`part`) down to `name`, each in the one before; how many, or 0.
enum { DEEPEST = 8 };
static i32 way_to(const void* part, const void* name, const void** way, i32 depth) {
    if (depth >= DEEPEST) return 0;
    way[depth] = part;
    if (part == name) return depth + 1;
    for (i32 at = word(part, 0x48); at != word(part, 0x4c); at += 4) {
        const i32 found = way_to(*(const void* const*)at, name, way, depth + 1);
        if (found != 0) return found;
    }
    return 0;
}

// The input screen has just been drawn, on the display thread: our line over it.
extern "C" void oi_page(const void* screen) OP1F_NAMED("op1f_oi_page");
extern "C" void oi_page(const void* screen) {
    static u32 label[0xb4 / 4] __attribute__((aligned(8)));
    static i32 written = -1;
    if (SHOWN_INPUT != OUT_IN_SHOWN) return;
    const void* const document = (const void*)word(screen, 0x04);
    const void* const idle = (const void*)word(screen, 0x60);
    const void* const name = (const void*)word(screen, 0x40);
    if (document == 0 || idle == 0 || name == 0) return;
    if (((const volatile u8*)idle)[HIDDEN] == 0) return;    // a sampler records: its own page shows
    const u32 colour = OCHRE;
    if (written < 0) {
        const i32 room = STROKE_ROOM >> 10;
        LABEL_MAKE(label, word(name, 0x60) + room, word(name, 0x64) + room + LINE, word(name, 0x6c), &colour, word(name, 0x68));
    }
    const i32 now = chosen;
    if (now != written) {
        LABEL_TEXT(label, WORDS[now]);
        written = now;
    }
    label[0x74 / 4] = colour;
    i32 how[12];                                            // what a screen hands its parts: the document, the matrix, 0, 0
    how[0] = (i32)document;
    for (i32 i = 0; i < 9; ++i) how[1 + i] = SCREEN_PLACE[i];
    static const void *way[DEEPEST], *way_of;               // found once
    static i32 parts;
    if (way_of != document) {
        parts = way_to(document, name, way, 0);
        way_of = document;
    }
    for (i32 i = 0; i < parts; ++i) {                       // where the firmware, or a pack, has moved OUT-IN
        how[1 + 6] += word(way[i], 0x1c);
        how[1 + 7] += word(way[i], 0x20);
    }
    how[10] = how[11] = 0;
    void (*const draw)(void*, const void*) = (void (*)(void*, const void*))word((const void*)label[0], 8);
    draw(label, how);
}

// The choice's file: one word. Read at the start, written a second and a half after the last turn.
static void load() {
    static i32 loaded;
    if (loaded) return;
    char text[16];
    const i32 got = op1f_read(&op1f_card_out_in, 0, FILE_NAME, text, sizeof text);
    if (got == OP1F_NOT_NOW) return;
    loaded = 1;
    if (got <= 0 || turned) return;
    for (i32 k = 0; k < 4; ++k) {
        i32 i = 0;
        while (i < got && WORDS[k][i] != 0 && text[i] == WORDS[k][i]) ++i;
        if (WORDS[k][i] == 0 && (i == got || text[i] < 'a')) chosen = k;
    }
}

void page_frame(unsigned ms) {
    static bool waiting;
    static u32 since;
    load();
    if (turned) {
        turned = false;
        waiting = true;
        since = ms;
    }
    if (!waiting || ms - since < (u32)SAVE_AFTER) return;
    const char* const text = WORDS[chosen];
    u32 n = 0;
    while (text[n] != 0) ++n;
    const i32 answer = op1f_write(&op1f_card_out_in, 0, FILE_NAME, text, n);
    if (answer == OP1F_NOT_NOW) return;
    waiting = false;
    if (answer < 0) op1f_log(2, "out-in", 2, "the source was not saved (answer %d)", answer);
}
