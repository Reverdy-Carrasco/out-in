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

/* The way into the firmware's recording stage: its first instructions, which the loader copies here, and a jump. */
.section .bss
.balign 8
.global op1f_oi_record_room
.type op1f_oi_record_room, STT_OBJECT
op1f_oi_record_room:
    .space 16
.size op1f_oi_record_room, 16
