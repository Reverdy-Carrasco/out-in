// out-in: what over.cpp gives heads.cpp.
#pragma once
typedef int i32;
typedef unsigned int u32;

#define TAPE          (*(const volatile i32*)0x848cfcecu)   // the tape loaded, 0 to 7; -1 while another is being loaded

extern "C" volatile i32 op1f_oi_over;   // not 0: the take under way replaces its track

// The audio thread's: before a take's first block, before each block, after its last.
void over_begin();
void over_block();
void over_end();
// The frame function's: the working memory once it is there; the frames lost for want of room, and the writes that failed.
void over_room(void* memory);
u32 over_lost();
u32 over_failed();

// The takes written and not seen to yet, for the frame function: the oldest, or 0; and done with it.
enum { OVER_TICKS = 31040 };                                // stretches of 512 frames, a little over a tape's length
struct OverDone {
    i32 tape;                                               // the one the take started on
    i32 track;
    u32 before;                                             // levels_sum of the track's map before the take
    u32 after;                                              // and with it
    u32 ticks[OVER_TICKS / 32];                             // the stretches the take has touched
};
const OverDone* over_done();
void over_done_with();

// levels.cpp: tape automation's levels after a take. Its memory, and once a frame.
enum { LEVELS_ROOM = 71680 };
void levels_room(void* memory);
void levels_frame();
u32 levels_sum(const volatile unsigned short* pieces);
