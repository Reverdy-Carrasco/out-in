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

/* The way into the firmware's recording stage: its first instructions, which the loader copies here, and a jump. */
.section .bss
.balign 8
.global op1f_oi_record_room
.type op1f_oi_record_room, STT_OBJECT
op1f_oi_record_room:
    .space 16
.size op1f_oi_record_room, 16
