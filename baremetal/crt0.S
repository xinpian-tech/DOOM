/*
 * DOOM Baremetal RISC-V Startup Code (crt0.S)
 *
 * Initializes the system and calls main()
 */

.section .text.init, "ax"
.global _start
.type _start, @function

_start:
    /* Disable interrupts */
    csrw    mie, zero

    /*
     * Configure PMP to allow access to entire address space.
     * This is needed for I/O access (UART at 0x10000000, fw_cfg at 0x10100000).
     * Without this, some QEMU configurations may block I/O access.
     *
     * PMP entry 0: TOR mode covering 0x00000000 - 0xFFFFFFFF
     * pmpaddr0 = 0x3FFFFFFF (address >> 2, covers up to 0xFFFFFFFF)
     * pmpcfg0 = 0x0F (A=TOR, R=1, W=1, X=1)
     */
    li      t0, 0x3FFFFFFF      /* Cover entire 32-bit address space */
    csrw    pmpaddr0, t0
    li      t0, 0x0F            /* TOR mode, allow read/write/execute */
    csrw    pmpcfg0, t0

    /*
     * Enable Vector and Floating-Point extensions in mstatus:
     * - VS (Vector Status) bits [10:9]: 01 = Initial (0x200)
     * - FS (FP Status) bits [14:13]: 01 = Initial (0x2000)
     * Without this, vector instructions cause illegal instruction exception
     */
    li      t0, 0x2200          /* VS=Initial, FS=Initial */
    csrw    mstatus, t0

    /* Set up stack pointer */
    la      sp, _stack_top

    /* Set up global pointer for linker relaxation */
    .option push
    .option norelax
    la      gp, __global_pointer$
    .option pop

    /* Clear BSS section */
    la      t0, _bss_start
    la      t1, _bss_end
    beq     t0, t1, 2f
1:
    sw      zero, 0(t0)
    addi    t0, t0, 4
    blt     t0, t1, 1b
2:

    /* Copy .data from ROM to RAM */
    la      t0, _data_load      /* Source (ROM) */
    la      t1, _data_start     /* Destination (RAM) */
    la      t2, _data_end       /* End of destination */
    beq     t1, t2, 4f          /* Skip if empty */
3:
    lw      t3, 0(t0)
    sw      t3, 0(t1)
    addi    t0, t0, 4
    addi    t1, t1, 4
    blt     t1, t2, 3b
4:

    /* Call constructors (init_array) */
    la      a0, __init_array_start
    la      a1, __init_array_end
    beq     a0, a1, 6f
5:
    lw      t0, 0(a0)
    jalr    t0
    addi    a0, a0, 4
    blt     a0, a1, 5b
6:

    /* Set up arguments for main: argc=1, argv={"doom", NULL} */
    li      a0, 1               /* argc */
    la      a1, _argv           /* argv */

    /* Call main */
    call    main

    /* If main returns, fall through to halt */
    j       _halt

.global _halt
.type _halt, @function
_halt:
    /* Disable interrupts and halt */
    csrw    mie, zero
1:
    wfi
    j       1b

/* Argument strings for main() */
.section .rodata
.align 2
_argv:
    .word   _arg0
    .word   0

_arg0:
    .asciz  "doom"

/* .size _start, . - _start */
