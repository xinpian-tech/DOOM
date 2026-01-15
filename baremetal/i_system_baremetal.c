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
 * Hardware timer configuration
 * CUSTOMIZE FOR YOUR HARDWARE:
 * - Set TIMER_BASE to your timer's memory-mapped address
 * - Adjust TIMER_FREQ to match your timer's frequency
 */
#ifndef TIMER_BASE
#define TIMER_BASE      ((volatile unsigned int *)0x10000000)
#endif
#ifndef TIMER_FREQ
#define TIMER_FREQ      1000000  /* 1 MHz default */
#endif

/* Memory used by DOOM zone allocator (MB) */
int mb_used = 6;

/* Timing state */
static unsigned int timer_start = 0;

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
 * CUSTOMIZE: Replace *TIMER_BASE with your timer read
 */
int I_GetTime(void)
{
#ifdef TIMER_BASE
    unsigned int current = *TIMER_BASE;
    if (timer_start == 0) {
        timer_start = current;
    }
    unsigned int elapsed = current - timer_start;
    /* Convert to tics: elapsed * TICRATE / TIMER_FREQ */
    return (int)((elapsed * TICRATE) / TIMER_FREQ);
#else
    /* Fallback: simple counter (not accurate) */
    static int fake_time = 0;
    return fake_time++;
#endif
}

void I_Init(void)
{
    /* Initialize timer */
#ifdef TIMER_BASE
    timer_start = *TIMER_BASE;
#endif

    I_InitSound();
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
 *
 * CUSTOMIZE: Add UART output for debugging if available
 */
extern boolean demorecording;

void I_Error(char *error, ...)
{
    va_list argptr;

    /* In baremetal, we can't print to stderr easily */
    /* If you have UART, output the error here */
    (void)error;
    (void)argptr;

    /* Shutdown gracefully */
    if (demorecording) {
        G_CheckDemoStatus();
    }

    D_QuitNetGame();
    I_ShutdownGraphics();

    _halt();
}
