// out-in: two heads while a tape trick is held in a take.
//
// The firmware has one head. When break, reverse or chop (number keys 4, 5 and 6) moves it during a recording, the
// recording follows: it goes back over itself, and nothing of the trick is left on the tape. Here the recording keeps
// a head of its own, which goes on at the tape's playing speed, loop included, while the firmware's head does the
// trick. What is heard is recorded, in time. When the keys are up, the playing head goes back to the recording one.
//
// The firmware's recording stage takes all it needs from a few words of the tape's: we put ours there for the time of
// its call, once a block, on the audio thread, and put the firmware's back. No other thread runs in between.
//
// With OUT-IN, what the take has just laid on its track is left out of the trick's sound: it is a copy of the other
// tracks, which would be heard, and recorded, twice.

#include "build_r6e_card.h"

typedef int i32;
typedef unsigned int u32;
typedef unsigned char u8;
typedef short i16;

#define TRANSPORT     (*(const volatile i32*)0x11905a04u)   // 0 stopped, 1 recording, 2 playing, 3 winding
#define TRACK         (*(const volatile i32*)0x11905a08u)
#define SPEED         (*(volatile i32*)0x11905a0cu)         // signed; 2^27: normal
#define HEAD          (*(volatile u32*)0x11905a18u)         // 1/64 of a frame
#define CHOPPING      (*(volatile u8*)0x11905a2du)          // until the end of the piece
#define RECORD_HEAD   (*(volatile u32*)0x11905a30u)         // 1/64 of a frame: how far the take is written
#define AT_ONCE       (*(volatile u8*)0x11905a4cu)          // take the asked speed without inertia
#define LOOP_SET      (*(const volatile u8*)0x11905a4du)
#define LOOP_ENGAGED  (*(const volatile u8*)0x11905a4eu)
#define BREAK_HELD    (*(const volatile u8*)0x11905a53u)
#define REVERSE_HELD  (*(const volatile u8*)0x11905a54u)
#define CHOP_HELD     (*(const volatile u8*)0x11905a55u)
#define SPAN          ((volatile i32*)0x11905a78u)          // the take's first and last frame
#define ASKED_PLACE   (*(const volatile i32*)0x848ce51cu)   // a jump that waits, or -1
#define LEVEL         ((volatile i16*)0x848ce530u)          // the tape's level by its speed: now, and the target
#define TAKE_RUNS     (*(const volatile u8*)0x848ce538u)
#define AT_LOOP_END   (*(volatile u8*)0x8400129du)          // near the loop's ends: frames past one belong to the other
#define PLAY_REVERSE  (*(const volatile u8*)0x849a8b65u)    // the tape was started backwards
#define LOOP_IN       (*(const volatile i32*)0x84c62220u)   // frames
#define LOOP_OUT      (*(const volatile i32*)0x84c62224u)
#define INPUT_SWITCH  (*(const volatile i32*)0x11902e44u)

typedef void (*StageFn)(i32* left, i32* right);
typedef i32 (*SpeedFn)();
typedef void (*SetPositionFn)(i32 frame);
#define STOCK_SPEED        ((SpeedFn)0x8f01fc50u)           // the speed asked for, an outside clock included
#define STOCK_SET_POSITION ((SetPositionFn)0x8f01ff94u)

extern "C" u8 record_room[16] asm("op1f_oi_record_room");   // the way into the firmware's recording stage
extern "C" const Op1fCard op1f_card_out_in OP1F_NAMED("op1f_card_out_in");
extern "C" int op1f_tape_gain_join(const Op1fCard* card, Op1fTapeGainFn fn) OP1F_NAMED("op1f_tape_gain_join") __attribute__((weak));

enum { OUT_IN = 1, RECORDING = 1, STOPPED = 0 };
enum { LAST_PLACE = 0x00f23fa0 };                           // the tape's end, in frames
enum { LOOP_EDGE = 297 };                                   // frames, the firmware's own reach
enum { NEAR = 96, PATIENCE = 12 };                          // 1/64 of a frame; blocks

// TOGETHER: the firmware's own way. APART: a trick is held. BACK: the playing head has been asked to come back.
enum { TOGETHER = 0, APART = 1, BACK = 2 };
static volatile u32 state;
static u32 place;                    // our recording head, where the firmware's head stands once a block is read
static u32 written;                  // our RECORD_HEAD
static i32 span[2];
static bool running;                 // the last block belonged to this take, heads together or known
static bool looping;                 // the loop holds `place`
static u32 waited;
static volatile i32 laid_from;       // frames: where this pass of the take began

static i32 size_of(i32 x) { return x < 0 ? -x : x; }

// The tape's playing speed. At the tape's start a reverse stops the tape for good: the last speed known then stands.
static i32 playing_speed() {
    static i32 steady;
    const i32 speed = size_of(STOCK_SPEED());
    if (speed) steady = speed;
    return PLAY_REVERSE ? -steady : steady;
}

// One block further, as the firmware's head goes: past the loop's end by n frames is its start and n frames.
static u32 further(u32 from, i32 speed) {
    i32 to = (i32)from + (speed >> 15);
    if (to < 0) to = 0;
    const i32 frame = to >> 6, in = LOOP_IN, out = LOOP_OUT, length = out - in;
    if (!LOOP_SET || length <= 1) {
        looping = false;
    } else if (!looping) {
        looping = in < frame && frame < out;
    } else if (speed >= 0 && frame > out) {
        i32 over = frame - out;
        while (over >= length) over -= length;
        to = (in + over) << 6;
    } else if (speed < 0 && frame < in) {
        i32 over = in - frame;
        while (over >= length) over -= length;
        to = (out - over) << 6;
    }
    if ((to >> 6) > LAST_PLACE) to = LAST_PLACE << 6;
    return (u32)to;
}

static void ask_back(i32 speed) {
    const u32 looped = looping;
    STOCK_SET_POSITION((i32)(further(place, speed) >> 6));  // the jump waits a block: the place of then
    looping = looped;
    AT_ONCE = 1;
    waited = 0;
    state = BACK;
}

// A pass begins where the take does, then at the loop's edge each time it comes back.
static void follow_pass(u32 before, u32 after, i32 speed) {
    if (speed >= 0 ? after < before : after > before) laid_from = speed >= 0 ? LOOP_IN : LOOP_OUT;
}

static bool at_loop_end(i32 speed) {
    if (!looping) return false;
    const i32 frame = (i32)(place >> 6);
    if (speed >= 0) return frame >= LOOP_OUT - LOOP_EDGE || written > place;
    return frame <= LOOP_IN + LOOP_EDGE || written < place;
}

static void keep_take() {
    written = RECORD_HEAD;
    span[0] = SPAN[0];
    span[1] = SPAN[1];
}

// In place of the firmware's recording stage, once a block, after the block was read and heard.
extern "C" void record_stage(i32* left, i32* right) asm("op1f_oi_record");
extern "C" void record_stage(i32* left, i32* right) {
    const StageFn stock = (StageFn)(void*)record_room;
    const bool takes = TRANSPORT == RECORDING;
    const bool trick = BREAK_HELD || REVERSE_HELD || CHOP_HELD;

    if (!TAKE_RUNS) {                                       // no take, or its first block
        state = TOGETHER;
        stock(left, right);
        running = TAKE_RUNS && !trick;
        if (running) {
            place = HEAD;
            looping = LOOP_ENGAGED;
            keep_take();
            laid_from = (i32)(written >> 6);
        }
        return;
    }
    if (!running) {                                         // begun with a trick already held: as the firmware does
        stock(left, right);
        return;
    }

    const i32 speed = playing_speed();
    if (state == TOGETHER) {
        if (!trick || !takes) {
            const u32 before = written;
            stock(left, right);
            place = HEAD;
            looping = LOOP_ENGAGED;
            keep_take();
            follow_pass(before, written, SPEED);
            running = TAKE_RUNS;
            return;
        }
        state = APART;
    } else if (state == BACK && trick && takes) {
        state = APART;
    }

    place = further(place, speed);
    if (state == BACK && takes && ASKED_PLACE < 0) {
        const i32 off = (i32)(HEAD - place);
        if (size_of(off) < NEAR) {                          // the playing head is back: together again
            RECORD_HEAD = written;
            state = TOGETHER;
            const u32 before = written;
            stock(left, right);
            place = HEAD;
            looping = LOOP_ENGAGED;
            keep_take();
            follow_pass(before, written, speed);
            return;
        }
    }

    // The recording stage with our head: its place, a steady speed, the level that goes with it, no
    // chop, its own loop's end.
    const u32 head = HEAD;
    const i32 moving = SPEED;
    const u8 chopping = CHOPPING, loop_end = AT_LOOP_END;
    const i16 level_now = LEVEL[0], level_next = LEVEL[1];
    i32 square, level;
    asm("%0 = %1 * %1 (T);" : "=d"(square) : "d"(speed));
    asm("%0 = %1 << 11 (S);" : "=d"(level) : "d"(square) : "cc");
    HEAD = place;
    SPEED = speed;
    CHOPPING = 0;
    AT_LOOP_END = at_loop_end(speed);
    LEVEL[0] = LEVEL[1] = (i16)(level >> 16);
    RECORD_HEAD = written;
    if (takes) {                                            // the playing head may have passed the loop's end
        SPAN[0] = span[0];
        SPAN[1] = span[1];
    }
    const u32 before = written;
    stock(left, right);
    keep_take();
    follow_pass(before, written, speed);
    HEAD = head;
    SPEED = moving;
    CHOPPING = chopping;
    AT_LOOP_END = loop_end;
    LEVEL[0] = level_now;
    LEVEL[1] = level_next;

    if (!takes) {                                           // the take's last block, a trick still held
        if (TRANSPORT == STOPPED) STOCK_SET_POSITION((i32)(place >> 6));
        state = TOGETHER;
        running = false;
    } else if (state == APART && !trick) {
        CHOPPING = 0;                                       // without waiting for the end of the piece
        ask_back(speed);
    } else if (state == BACK && ASKED_PLACE < 0 && ++waited > PATIENCE) {
        ask_back(speed);
    }
}

// The base's tape gain: just before the tape is read.
static void leave_out_the_take(int* gains) {
    if (state == TOGETHER || INPUT_SWITCH != OUT_IN) return;
    const u32 track = (u32)TRACK;
    if (track >= 8) return;
    const i32 at = (i32)(HEAD >> 6), a = laid_from, b = (i32)(written >> 6);
    if (a <= b ? a <= at && at <= b : b <= at && at <= a) gains[track] = 0;
}

extern "C" void out_in_frame(const Op1fFrame* now) OP1F_NAMED("out_in_frame");
extern "C" void out_in_frame(const Op1fFrame* now) {
    static bool joined;
    if (!joined && &op1f_tape_gain_join != 0) joined = op1f_tape_gain_join(&op1f_card_out_in, leave_out_the_take) != 0;
    (void)now;
}
