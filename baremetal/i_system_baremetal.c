/*
 * DOOM Baremetal RISC-V System Interface
 *
 * Implements core system functions for baremetal operation.
 * Customize timer and I/O based on your hardware.
 */

#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "doomdef.h"
#include "m_misc.h"
#include "i_video.h"
#include "i_sound.h"
#include "d_net.h"
#include "g_game.h"
#include "i_system.h"

/* Linker-provided heap symbols */
extern char _heap_start[];
extern char _heap_end[];

/*
 * UART for debug output
 */
#define UART_BASE ((volatile unsigned char *)0x10000000)

static void sys_uart_puts(const char *s)
{
    while (*s) {
        *UART_BASE = *s++;
    }
}

/* Memory used by DOOM zone allocator (MB) */
int mb_used = 6;

void I_Tactile(int on, int off, int total)
{
    /* Unused - for force feedback devices */
    (void)on;
    (void)off;
    (void)total;
}

ticcmd_t emptycmd;
ticcmd_t *I_BaseTiccmd(void)
{
    return &emptycmd;
}

int I_GetHeapSize(void)
{
    return mb_used * 1024 * 1024;
}

byte *I_ZoneBase(int *size)
{
    int available = (int)(_heap_end - _heap_start);
    int requested = mb_used * 1024 * 1024;

    /* Use the smaller of requested and available */
    *size = (requested < available) ? requested : available;

    return (byte *)_heap_start;
}

/*
 * I_GetTime
 * Returns time in 1/TICRATE second tics (TICRATE = 35)
 *
 * Using cycle counter (mcycle CSR) which is accessible in M-mode
 */
int I_GetTime(void)
{
    static unsigned int start_cycles = 0;
    unsigned int cycles;

    /* Read mcycle CSR - low 32 bits */
    __asm__ volatile("csrr %0, mcycle" : "=r"(cycles));

    if (start_cycles == 0) {
        start_cycles = cycles;
    }

    unsigned int elapsed = cycles - start_cycles;
    /* Assuming ~10MHz CPU clock, convert to tics */
    /* tics = elapsed / (10000000 / 35) = elapsed / 285714 */
    return (int)(elapsed / 285714);
}

void I_Init(void)
{
    sys_uart_puts("I_Init: Initializing system...\r\n");
    I_InitSound();
    sys_uart_puts("I_Init: System initialized.\r\n");
}

extern void _halt(void);

void I_Quit(void)
{
    I_ShutdownSound();
    I_ShutdownMusic();
    I_ShutdownGraphics();
    _halt();
}

void I_WaitVBL(int count)
{
    /* Simple busy-wait delay */
    /* Each VBL is approximately 1/70 second */
    volatile int i;
    while (count--) {
        for (i = 0; i < 10000; i++) {
            __asm__ volatile("nop");
        }
    }
}

void I_BeginRead(void)
{
    /* Called when starting disk read - can show indicator */
}

void I_EndRead(void)
{
    /* Called when ending disk read */
}

byte *I_AllocLow(int length)
{
    byte *mem;
    mem = (byte *)malloc(length);
    if (mem) {
        memset(mem, 0, length);
    }
    return mem;
}

/*
 * I_Error
 * Prints error message and halts
 */
extern boolean demorecording;

void I_Error(char *error, ...)
{
    sys_uart_puts("\r\n*** I_Error: ");
    sys_uart_puts(error);
    sys_uart_puts(" ***\r\n");

    /* Shutdown gracefully */
    if (demorecording) {
        G_CheckDemoStatus();
    }

    D_QuitNetGame();
    I_ShutdownGraphics();

    _halt();
}
