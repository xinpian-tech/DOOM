/*
 * DOOM Baremetal RISC-V Linker Script
 *
 * Adjust MEMORY section for your hardware:
 *   ROM: Where code and read-only data are stored
 *   RAM: Where writable data, BSS, stack, and heap reside
 */

OUTPUT_ARCH(riscv)
ENTRY(_start)

/* Memory layout - CUSTOMIZE FOR YOUR HARDWARE */
/* With -m 32M, QEMU virt has RAM from 0x80000000 to 0x82000000 */
/* FDT is at 0x81e00000, ramfb at 0x81c00000 (~250KB) */
/* Full doom.wad is ~12MB, code/rodata needs ~14MB total */
/* RAM ends at 0x81C00000 to leave room for ramfb */
MEMORY
{
    ROM (rx)  : ORIGIN = 0x80000000, LENGTH = 14M
    RAM (rwx) : ORIGIN = 0x80E00000, LENGTH = 14M
}

/* Stack size */
__stack_size = 64K;

SECTIONS
{
    /* Code section */
    .text : {
        *(.text.init)       /* Startup code first */
        *(.text .text.*)
        *(.gnu.linkonce.t.*)
        KEEP(*(.init))
        KEEP(*(.fini))
    } > ROM

    /* Read-only data */
    .rodata : {
        *(.rodata .rodata.*)
        *(.gnu.linkonce.r.*)
        *(.srodata .srodata.*)
    } > ROM

    /* Exception handling (required for some C libraries) */
    .eh_frame : {
        KEEP(*(.eh_frame))
    } > ROM

    .eh_frame_hdr : {
        *(.eh_frame_hdr)
    } > ROM

    /* Init/fini arrays */
    .preinit_array : {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } > ROM

    .init_array : {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
    } > ROM

    .fini_array : {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } > ROM

    /* Data section load address in ROM */
    _data_load = LOADADDR(.data);

    /* Initialized data section */
    .data : {
        . = ALIGN(4);
        _data_start = .;
        *(.data .data.*)
        *(.gnu.linkonce.d.*)
        *(.sdata .sdata.*)
        *(.gnu.linkonce.s.*)
        . = ALIGN(4);
        _data_end = .;
    } > RAM AT > ROM

    /* Global pointer for linker relaxation */
    PROVIDE(__global_pointer$ = _data_start + 0x800);

    /* Uninitialized data section */
    .bss (NOLOAD) : {
        . = ALIGN(4);
        _bss_start = .;
        *(.bss .bss.*)
        *(.gnu.linkonce.b.*)
        *(.sbss .sbss.*)
        *(.gnu.linkonce.sb.*)
        *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > RAM

    /* Stack section */
    .stack (NOLOAD) : {
        . = ALIGN(16);
        _stack_bottom = .;
        . += __stack_size;
        . = ALIGN(16);
        _stack_top = .;
    } > RAM

    /* Heap section - remaining RAM for DOOM zone allocator */
    .heap (NOLOAD) : {
        . = ALIGN(16);
        _heap_start = .;
        . = ORIGIN(RAM) + LENGTH(RAM);
        _heap_end = .;
    } > RAM

    /* Calculate heap size for diagnostics */
    _heap_size = _heap_end - _heap_start;

    /* Discard unwanted sections */
    /DISCARD/ : {
        *(.comment)
        *(.note.*)
    }
}

/* Provide symbols for C runtime */
PROVIDE(_end = _bss_end);
PROVIDE(end = _bss_end);
