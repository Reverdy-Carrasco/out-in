// out-in: a take goes straight on, whatever moves the playing head.
//
// The firmware has one head. When break, reverse or chop (number keys 4, 5 and 6) or the blue knob moves it during a
// recording, the recording follows: it goes back over itself or stretches with the tape, and nothing of what was heard
// is left. Here the recording gets a head of its own at the first such move. It goes on at the tape's playing speed,
// loop included, until the take ends: what is heard is recorded, as it was heard. The firmware's head goes where the
// keys, the knob or another pack take it, and the two may drift apart. Nothing brings them together, but if they
// happen to run side by side again the firmware works alone, as before the move.
//
// Until something moves it the head is the firmware's alone, so that a plain take lines up with the tape as it always
// did, the tape's start and a change of its speed included. A take made by the blue knob with the tape stopped is the
// firmware's too.
//
// The firmware's recording stage takes all it needs from a few words of the tape's: we put ours there for the time of
// its call, once a block, on the audio thread, and put the firmware's back. No other thread runs in between.
//
// A take from OUT-IN goes beside its track (over.cpp), which is played as it was. Where it cannot, on tracks 5 to 8 of
// another pack or without the memory, what it has just laid on its track is not played back while the heads are
// apart: it is a copy of what is heard, which would be heard, and recorded, twice.

#include "build_r6e_card.h"
#include "over.h"
#include "page.h"

typedef unsigned char u8;
typedef short i16;

#define TRANSPORT     (*(const volatile i32*)0x11905a04u)   // 0 stopped, 1 recording, 2 playing, 3 winding
#define TRACK         (*(const volatile i32*)0x11905a08u)
#define PUSH          (*(const volatile i32*)0x11905a40u)   // the blue knob's, dying away, and the speed it adds
#define PUSHED_BY     (*(const volatile i32*)0x11905a44u)
#define SPEED         (*(volatile i32*)0x11905a0cu)         // signed; 2^27: normal
#define HEAD          (*(volatile u32*)0x11905a18u)         // 1/64 of a frame
#define CHOPPING      (*(volatile u8*)0x11905a2du)          // until the end of the piece
#define RECORD_HEAD   (*(volatile u32*)0x11905a30u)         // 1/64 of a frame: how far the take is written
#define LOOP_SET      (*(const volatile u8*)0x11905a4du)
#define LOOP_ENGAGED  (*(const volatile u8*)0x11905a4eu)
#define BREAK_HELD    (*(const volatile u8*)0x11905a53u)
#define REVERSE_HELD  (*(const volatile u8*)0x11905a54u)
#define CHOP_HELD     (*(const volatile u8*)0x11905a55u)
#define SPAN          ((volatile i32*)0x11905a78u)          // the take's first and last frame
#define TAPE_STATE    (*(const volatile i32*)0x848ce528u)   // 5: a take by the blue knob, the tape stopped
#define LEVEL         ((volatile i16*)0x848ce530u)          // the tape's level by its speed: now, and the target
#define TAKE_RUNS     (*(const volatile u8*)0x848ce538u)
#define AT_LOOP_END   (*(volatile u8*)0x8400129du)          // near the loop's ends: frames past one belong to the other
#define PLAY_REVERSE  (*(const volatile u8*)0x849a8b65u)    // the tape was started backwards
#define LOOP_IN       (*(const volatile i32*)0x84c62220u)   // frames
#define LOOP_OUT      (*(const volatile i32*)0x84c62224u)
#define INPUT_SWITCH  (*(const volatile i32*)0x11902e44u)

typedef void (*StageFn)(i32* left, i32* right);
typedef i32 (*SpeedFn)();
#define STOCK_SPEED        ((SpeedFn)0x8f01fc50u)           // the speed asked for, an outside clock included

extern "C" u8 record_room[16] asm("op1f_oi_record_room");   // the way into the firmware's recording stage
extern "C" const Op1fCard op1f_card_out_in OP1F_NAMED("op1f_card_out_in");
extern "C" int op1f_tape_gain_join(const Op1fCard* card, Op1fTapeGainFn fn) OP1F_NAMED("op1f_tape_gain_join") __attribute__((weak));

enum { OUT_IN = 1, RECORDING = 1, BY_KNOB = 5 };
enum { LAST_PLACE = 0x00f23fa0 };                           // the tape's end, in frames
enum { LOOP_EDGE = 297 };                                   // frames, the firmware's own reach
enum { NEAR = 96 };                                         // 1/64 of a frame

// Another pack can read that a take goes straight on by itself.
extern "C" const char op1f_out_in_heads_1 OP1F_NAMED("op1f_out_in_heads_1");
const char op1f_out_in_heads_1 = 1;

static volatile bool apart;
static u32 place;                    // our recording head, where the firmware's head stands once a block is read
static u32 written;                  // our RECORD_HEAD
static i32 span[2];
static bool running;                 // the last block belonged to this take
static bool looping;                 // the loop holds `place`
static volatile i32 laid;            // frames the take has laid so far, up to the tape's length

static i32 size_of(i32 x) { return x < 0 ? -x : x; }

// The tape's playing speed. At the tape's start a reverse stops the tape for good: the last speed known then stands.
static i32 playing_speed() {
    static i32 steady;
    const i32 speed = size_of(STOCK_SPEED());
    if (speed) steady = speed;
    return PLAY_REVERSE ? -steady : steady;
}

// Something other than the tape's own speed moves the head.
static bool moved() {
    return BREAK_HELD || REVERSE_HELD || CHOP_HELD || CHOPPING || PUSH != 0 || PUSHED_BY != 0;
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

static void take_note() {
    place = HEAD;
    looping = LOOP_ENGAGED;
    keep_take();
}

static void lay(i32 speed) {
    const i32 more = laid + (size_of(speed) >> 21);
    laid = more < LAST_PLACE ? more : LAST_PLACE;
}

static void with_our_head(i32* left, i32* right) {
    const StageFn stock = (StageFn)(void*)record_room;
    const bool takes = TRANSPORT == RECORDING;

    if (!TAKE_RUNS || !running || (takes && !apart && TAPE_STATE == BY_KNOB)) {
        const bool first = !TAKE_RUNS;                      // no take, its first block, or one that is not ours
        apart = false;
        stock(left, right);
        if (first) laid = 0;
        running = TAKE_RUNS && TAPE_STATE != BY_KNOB && (first || !moved());
        if (running) take_note();
        return;
    }

    const i32 speed = playing_speed();
    const bool moves = moved();
    if (!apart && (!moves || !takes)) {
        stock(left, right);
        take_note();
        lay(SPEED);
        running = TAKE_RUNS;
        return;
    }

    place = further(place, speed);
    if (apart && takes && !moves && SPEED == speed && size_of((i32)(HEAD - place)) < NEAR) {
        apart = false;                                      // side by side again
        RECORD_HEAD = written;
        stock(left, right);
        take_note();
        lay(speed);
        return;
    }
    apart = true;

    // The recording stage with our head: its place, a steady speed, the level that goes with it, no chop, its own
    // loop's end.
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
    stock(left, right);
    keep_take();
    lay(speed);
    HEAD = head;
    SPEED = moving;
    CHOPPING = chopping;
    AT_LOOP_END = loop_end;
    LEVEL[0] = level_now;
    LEVEL[1] = level_next;
    if (!takes) apart = running = false;                    // the take's last block; the playing head stays where it is
}

// In place of the firmware's recording stage, once a block, after the block was read and heard.
extern "C" void record_stage(i32* left, i32* right) asm("op1f_oi_record");
extern "C" void record_stage(i32* left, i32* right) {
    if (!TAKE_RUNS && TRANSPORT == RECORDING && INPUT_SWITCH == OUT_IN && TAPE_STATE != BY_KNOB) over_begin();
    over_block();
    with_our_head(left, right);
    if (!TAKE_RUNS) over_end();
}

// The base's tape gain: just before the tape is read. The playing head stands `behind` frames before the recording
// one; what lies there was laid by this take if the take is as long. After a whole loop, half a loop behind or more
// is ahead: there the head hears the pass before, as in any overdub.
static void leave_out_the_take(int* gains) {
    if (!apart || op1f_oi_over != 0 || INPUT_SWITCH != OUT_IN) return;
    const u32 track = (u32)TRACK;
    if (track >= 8) return;
    const i32 at = (i32)(HEAD >> 6), to = (i32)(place >> 6), length = LOOP_OUT - LOOP_IN;
    i32 behind = PLAY_REVERSE ? at - to : to - at, reach = laid;
    if (looping && length > 1) {
        if (behind < 0) behind += length;
        if (reach >= length) reach = length >> 1;
    }
    if (behind >= 0 && behind <= reach) gains[track] = 0;
}

extern "C" void out_in_frame(const Op1fFrame* now) OP1F_NAMED("out_in_frame");
extern "C" void out_in_frame(const Op1fFrame* now) {
    static bool joined, given;
    static u32 lost, failed;
    if (!given) {
        void* const memory = op1f_memory(&op1f_card_out_in, 0);
        if (memory != 0) {
            over_room(memory);
            given = true;
        }
    }
    if (given) levels_frame();
    if (lost != over_lost() || failed != over_failed()) {
        lost = over_lost();
        failed = over_failed();
        op1f_log(2, "out-in", 1, "%u frames of a take lost, %u writes failed", lost, failed);
    }
    if (!joined && &op1f_tape_gain_join != 0) joined = op1f_tape_gain_join(&op1f_card_out_in, leave_out_the_take) != 0;
    page_frame(now->ms);
}
