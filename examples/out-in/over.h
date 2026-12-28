// out-in: what over.cpp gives heads.cpp.
#pragma once
typedef int i32;
typedef unsigned int u32;

extern "C" volatile i32 op1f_oi_over;   // not 0: the take under way replaces its track

// The audio thread's: before a take's first block, before each block, after its last.
void over_begin();
void over_block();
void over_end();
// The frame function's: the working memory once it is there; the frames lost for want of room, and the writes that failed.
void over_room(void* memory);
u32 over_lost();
u32 over_failed();
