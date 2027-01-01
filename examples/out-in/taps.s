/* out-in: the three stubs that stand in the middle of the mix stage's code, and one trampoline. */
.text
.align 2

/* After the EQ's call: only the register loaded here is in use. */
.global op1f_oi_after_eq
.type op1f_oi_after_eq, STT_FUNC
op1f_oi_after_eq:
    [--SP] = RETS;
    SP += -12;
    CALL op1f_oi_eq;
    SP += 12;
    RETS = [SP++];
    P2.H = 0x0801;
    P2.L = 0xb3cc;
    RTS;
.size op1f_oi_after_eq, .-op1f_oi_after_eq

/* The left block's address, after MASTER's copy. R0 holds the input switch and CC the firmware's test of it:
 * CC is kept. The other scratch registers are loaded again before they are read. */
.global op1f_oi_load_left
.type op1f_oi_load_left, STT_FUNC
op1f_oi_load_left:
    [--SP] = ASTAT;
    [--SP] = RETS;
    SP += -12;
    CALL op1f_oi_master;
    SP += 12;
    RETS = [SP++];
    ASTAT = [SP++];
    P1.H = op1f_oi_copy_left;
    P1.L = op1f_oi_copy_left;
    I0 = P1;
    RTS;
.size op1f_oi_load_left, .-op1f_oi_load_left

/* The right block's address. CC kept. */
.global op1f_oi_load_right
.type op1f_oi_load_right, STT_FUNC
op1f_oi_load_right:
    P1.H = op1f_oi_copy_right;
    P1.L = op1f_oi_copy_right;
    RTS;
.size op1f_oi_load_right, .-op1f_oi_load_right

/* The blue knob turned on the tape. The firmware softens the turn when the transport (R0) is 2, playing, and not when
 * it is 1, recording. For a take that runs with the tape we answer 2. A take made by the knob itself, the tape
 * stopped (state 5), keeps its 1. R0 is only compared; R1 and P1 are free here. */
.global op1f_oi_knob
.type op1f_oi_knob, STT_FUNC
op1f_oi_knob:
    P1.H = 0x1190;
    P1.L = 0x5a04;
    R0 = [P1];
    CC = R0 == 1;
    IF !CC JUMP .Lknob_done;
    P1.H = 0x848c;
    P1.L = 0xe528;
    R1 = [P1];
    CC = R1 == 2;
    IF CC JUMP .Lknob_done;
    R1 += -5;
    CC = R1 == 0;
    IF CC JUMP .Lknob_done;
    R0 = 2;
.Lknob_done:
    RTS;
.size op1f_oi_knob, .-op1f_oi_knob

/* The recording stage asks for the piece of the tape that holds frame R0. For a take that goes beside its track it gets
 * a piece of ours, of which it reads the first frame only. */
.global op1f_oi_piece
.type op1f_oi_piece, STT_FUNC
op1f_oi_piece:
    P1.H = _op1f_oi_over;
    P1.L = _op1f_oi_over;
    R3 = [P1];
    CC = R3 == 0;
    IF CC JUMP .Lpiece_stock;
    P1.H = _op1f_oi_slot;
    P1.L = _op1f_oi_slot;
    R3 = R0 >> 14;
    W[P1 + 6] = R3;
    R3 <<= 14;
    [P1 + 12] = R3;
    R0 = P1;
    RTS;
.Lpiece_stock:
    P1.H = 0x8fc2;
    P1.L = 0x1524;
    JUMP (P1);
.size op1f_oi_piece, .-op1f_oi_piece

/* The recording stage's loop, one frame: P3 its samples, P5 the step to the next, P4 + 20 the piece, R6 the frame in it.
 * Beside the track, the frame is kept and the loop goes on after its own write. */
.global op1f_oi_frame
.type op1f_oi_frame, STT_FUNC
op1f_oi_frame:
    P0.H = _op1f_oi_over;
    P0.L = _op1f_oi_over;
    R0 = [P0];
    CC = R0 == 0;
    IF !CC JUMP .Lframe_keep;
    P0.H = op1f_oi_frame_room;
    P0.L = op1f_oi_frame_room;
    JUMP (P0);
.Lframe_keep:
    R4 = R7;
    P0 = [P4 + 20];
    R0 = [P3++];
    R1 = [P3 ++ P5];
    R2 = [P0 + 12];
    R2 = R2 + R6;
    CALL _op1f_oi_keep;
    R6 += 1;
    P0.H = 0x11a0;
    P0.L = 0x7d92;
    JUMP (P0);
.size op1f_oi_frame, .-op1f_oi_frame

/* The tape's service, its lock held and a tape open: ours first, then the three loads that stood here. R6: write all. */
.global op1f_oi_service
.type op1f_oi_service, STT_FUNC
op1f_oi_service:
    [--SP] = RETS;
    SP += -12;
    R0 = R6;
    CALL _op1f_oi_serve;
    SP += 12;
    RETS = [SP++];
    P1.H = 0x84c6;
    P1.L = 0x2214;
    R0 = R6;
    R1 = [P1 + 12];
    R2 = [P1 + 16];
    RTS;
.size op1f_oi_service, .-op1f_oi_service

/* The tape's read has just asked where a piece of a track lies (R0). R6 is the byte it reads from, SP + 52 the track.
 * For the track a take replaces, the answer is where the piece lay before the take. R1 to R3 and P1 are free. */
.global op1f_oi_where
.type op1f_oi_where, STT_FUNC
op1f_oi_where:
    P1.H = _op1f_oi_before_track;
    P1.L = _op1f_oi_before_track;
    R1 = [P1];
    R2 = [SP + 52];
    CC = R1 == R2;
    IF !CC JUMP .Lwhere_done;
    P1.H = _op1f_oi_before;
    P1.L = _op1f_oi_before;
    R1 = [P1];
    R2 = R6 >> 17;
    R2 <<= 1;
    R1 = R1 + R2;
    P1 = R1;
    R0 = W[P1] (Z);
.Lwhere_done:
    R2.H = 1;
    R2.L = 0xffff;
    RTS;
.size op1f_oi_where, .-op1f_oi_where

/* The input screen's knobs, the ochre one (R4 the screen's controller, R6 the turn, R0 the input). On the USB input the
 * firmware goes on; on OUT-IN, where it does nothing, the knob chooses the source. */
.global op1f_oi_ochre
.type op1f_oi_ochre, STT_FUNC
op1f_oi_ochre:
    CC = R0 == 3;
    IF !CC JUMP .Lochre_other;
    R0 = 0x88 (X);
    P1.H = 0x8c0d;
    P1.L = 0x2120;
    JUMP (P1);
.Lochre_other:
    R1 = 4;
    CC = R0 == R1;
    IF !CC JUMP .Lochre_done;
    R0 = R4;
    R0 += 8;
    R1 = R6;
    CALL op1f_oi_turn;
.Lochre_done:
    P1.H = 0x8c0d;
    P1.L = 0x200c;
    JUMP (P1);
.size op1f_oi_ochre, .-op1f_oi_ochre

/* The input screen's draw: the firmware's call, then our line, then the load that stood here. FP is the firmware's. */
.global op1f_oi_drawn
.type op1f_oi_drawn, STT_FUNC
op1f_oi_drawn:
    [--SP] = RETS;
    SP += -12;
    R0 = [FP + 16];
    P1.H = 0x8fc2;
    P1.L = 0x5778;
    CALL (P1);
    R0 = [FP + 16];
    CALL op1f_oi_page;
    SP += 12;
    RETS = [SP++];
    R3 = [FP + 12];
    RTS;
.size op1f_oi_drawn, .-op1f_oi_drawn

/* The way into the firmware's recording stage: its first instructions, which the loader copies here, and a jump. */
.section .bss
.balign 8
.global op1f_oi_record_room
.type op1f_oi_record_room, STT_OBJECT
op1f_oi_record_room:
    .space 16
.size op1f_oi_record_room, 16

/* The recording stage's loop, as the firmware has it. */
.balign 8
.global op1f_oi_frame_room
.type op1f_oi_frame_room, STT_OBJECT
op1f_oi_frame_room:
    .space 16
.size op1f_oi_frame_room, 16
