// out-in: the choice of the source, made and shown on the input screen.
#pragma once

enum { MIXER = 0, EQ = 1, FX = 2, MASTER = 3 };             // from left to right

int page_source();                                          // the choice, from any thread
void page_frame(unsigned ms);                               // the frame function's: the choice's file
