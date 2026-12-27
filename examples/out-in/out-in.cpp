// out-in (OP-1 Field, OS 1.7.3): the input screen's OUT-IN source, taken where you choose and at the right level.
//
// The setting SOURCE:
//   MIXER    the tracks and the instrument, mixed, before the EQ
//   EQ       after the EQ, before the master effect
//   FX       after the master effect, before the master
//   MASTER   the unit's output, as the firmware does it
//
// Once a block of 64 frames the audio thread mixes the unit's sums, then runs the EQ, the effect and the master. Each
// source keeps a copy of the block at its point, and the firmware then takes the OUT-IN block from that copy. What is
// heard, the mixdown and the USB sound are left alone.
//
// The levels. The tape plays at 0.63675 of what it holds and records at 1.2735 of what it is given with the record
// level at its top, so 0.8109 for the two: 1.8 dB lost. The master adds a gain of 1.5 of its own, which makes 1.2163:
// 1.7 dB too much. The copy undoes the one or the other, so that an untouched track recorded again keeps its level
// from any source. The gains are fixed: what the EQ, the effect, the master or the faders change is still recorded.
// A sampler does not go through the tape: there MASTER keeps the firmware's level, and the others get the master's 1.5.
//
// The input screen's level for OUT-IN is the master's; here it follows what is recorded, so that TRIG stays right.

#include "build_r6e_card.h"

typedef int i32;
typedef unsigned int u32;

enum { MIXER = 0, EQ = 1, FX = 2, MASTER = 3 };             // SOURCE's choices, in the menu's order
enum { FRAMES = 64, HOLD = 689 };                           // a held peak stays about a second, as the master's
enum { OUT_IN = 1 };                                        // the input switch: on, with the OUT-IN source
// The gains in parts of 2^31. The first three are what is added to 1.
enum { TO_TAPE = 0x1dd95d96, TO_SAMPLER = 0x40000000, TAPE_TO_SAMPLER = 0x1bb1697f, MASTER_TO_TAPE = 0x693b93b9 };

#define SUM_LEFT     ((i32*)0x119027a0u)
#define SUM_RIGHT    ((i32*)0x119028a0u)
#define OUT_LEFT     ((i32*)0x119029a0u)
#define OUT_RIGHT    ((i32*)0x11902aa0u)
#define SAMPLER      (*(void* const volatile*)0x11902e40u)  // the sampler that records, or 0
#define MODE         (*(const volatile u32*)0x8400f978u)    // 0 synth, 1 drum, 2 tape, 3 mixer

typedef void* (*ObjectFn)();
typedef i32 (*LevelFn)();
#define STOCK_EQ           ((ObjectFn)0x8d506704u)
#define STOCK_MASTER       ((ObjectFn)0x8fc9fb88u)
#define STOCK_LEVEL_LEFT   ((LevelFn)0x8fc9fb44u)
#define STOCK_LEVEL_RIGHT  ((LevelFn)0x8fc9fb30u)
#define STOCK_HELD_LEFT    ((LevelFn)0x8fc9fb1cu)
#define STOCK_HELD_RIGHT   ((LevelFn)0x8fc9fb08u)

extern "C" const Op1fCard op1f_card_out_in OP1F_NAMED("op1f_card_out_in");

// The OUT-IN block; the two stubs in taps.s hand it to the firmware.
extern "C" {
extern i32 copy_left[FRAMES] asm("op1f_oi_copy_left");
extern i32 copy_right[FRAMES] asm("op1f_oi_copy_right");
i32 copy_left[FRAMES] __attribute__((aligned(32)));
i32 copy_right[FRAMES] __attribute__((aligned(32)));
}

static volatile i32 source = MASTER;                        // read once a block, at its first point, as the next
static volatile bool sampling;
static volatile i32 level_left, level_right, held_left, held_right;
static i32 hold;

static i32 times(i32 a, i32 b) {
    i32 r;
    asm("%0 = %1 * %2 (T);" : "=d"(r) : "d"(a), "d"(b));
    return r;
}

static i32 add(i32 a, i32 b) {                              // stops at the largest number
    i32 r;
    asm("%0 = %1 + %2 (S);" : "=d"(r) : "d"(a), "d"(b) : "cc");
    return r;
}

static void keep(const volatile i32* l, const volatile i32* r) {
    for (i32 i = 0; i < FRAMES; ++i) {
        copy_left[i] = l[i];
        copy_right[i] = r[i];
    }
}

static i32 raised(i32 x, i32 more) { return add(x, times(x, more)); }

static void raise(i32* block, i32 more) {
    for (i32 i = 0; i < FRAMES; ++i) block[i] = raised(block[i], more);
}

static void lower(i32* block, i32 gain) {
    for (i32 i = 0; i < FRAMES; ++i) block[i] = times(block[i], gain);
}

static i32 peak(const volatile i32* from) {
    i32 most = 0;
    for (i32 i = 0; i < FRAMES; ++i) {
        const i32 x = from[i];
        const i32 size = x < 0 ? ~x : x;                    // ~x: the lowest number has no opposite
        if (size > most) most = size;
    }
    return most;
}

// Before the EQ.
extern "C" void* oi_mixer() asm("op1f_oi_mixer");
extern "C" void* oi_mixer() {
    const i32 chosen = op1f_option(&op1f_card_out_in, 0);
    source = chosen >= MIXER && chosen < MASTER ? chosen : MASTER;
    sampling = SAMPLER != 0;
    if (source == MIXER) keep(SUM_LEFT, SUM_RIGHT);
    return STOCK_EQ();
}

// After the EQ, before the master effect.
extern "C" void oi_eq() asm("op1f_oi_eq");
extern "C" void oi_eq() {
    if (source == EQ) keep(SUM_LEFT, SUM_RIGHT);
}

// After the master effect, before the master.
extern "C" void* oi_fx() asm("op1f_oi_fx");
extern "C" void* oi_fx() {
    if (source == MASTER) return STOCK_MASTER();
    if (source == FX) keep(SUM_LEFT, SUM_RIGHT);
    const i32 more = sampling ? TO_SAMPLER : TO_TAPE;
    raise(copy_left, more);
    raise(copy_right, more);
    const i32 a = peak(copy_left), b = peak(copy_right);
    level_left = a;
    level_right = b;
    if (--hold < 0) held_left = held_right = 0;
    if (a > held_left) { held_left = a; hold = HOLD; }
    if (b > held_right) { held_right = b; hold = HOLD; }
    return STOCK_MASTER();
}

// The output is complete, and the firmware is about to take the OUT-IN block if the switch says so.
extern "C" void oi_master(i32 input_switch) asm("op1f_oi_master");
extern "C" void oi_master(i32 input_switch) {
    if (input_switch != OUT_IN || source != MASTER) return;
    keep(OUT_LEFT, OUT_RIGHT);
    if (sampling) return;
    lower(copy_left, MASTER_TO_TAPE);
    lower(copy_right, MASTER_TO_TAPE);
}

// The input screen's level and held peak for OUT-IN.
// The synth's and the drum's input screen is the sampler's, before it records too.
static i32 shown(LevelFn stock, i32 ours) {
    const bool for_sampler = sampling || MODE < 2u;
    if (source == MASTER) return for_sampler ? stock() : times(stock(), MASTER_TO_TAPE);
    return for_sampler && !sampling ? raised(ours, TAPE_TO_SAMPLER) : ours;
}
extern "C" i32 oi_level_left() asm("op1f_oi_level_left");
extern "C" i32 oi_level_left() { return shown(STOCK_LEVEL_LEFT, level_left); }
extern "C" i32 oi_level_right() asm("op1f_oi_level_right");
extern "C" i32 oi_level_right() { return shown(STOCK_LEVEL_RIGHT, level_right); }
extern "C" i32 oi_held_left() asm("op1f_oi_held_left");
extern "C" i32 oi_held_left() { return shown(STOCK_HELD_LEFT, held_left); }
extern "C" i32 oi_held_right() asm("op1f_oi_held_right");
extern "C" i32 oi_held_right() { return shown(STOCK_HELD_RIGHT, held_right); }
