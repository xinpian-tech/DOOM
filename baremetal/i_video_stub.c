/*
 * DOOM Baremetal RISC-V Video Interface
 *
 * Stub implementation for framebuffer video output.
 * CUSTOMIZE for your display hardware.
 */

#include <string.h>
#include <stdlib.h>

#include "doomdef.h"
#include "doomstat.h"
#include "i_system.h"
#include "v_video.h"
#include "m_argv.h"
#include "d_main.h"
#include "i_video.h"

/*
 * Framebuffer configuration
 * CUSTOMIZE FOR YOUR HARDWARE:
 * - Set FRAMEBUFFER_BASE to your display's memory-mapped address
 * - Set FRAMEBUFFER_FORMAT to match your display (RGB565, RGB888, etc.)
 */
#ifndef FRAMEBUFFER_BASE
#define FRAMEBUFFER_BASE    ((volatile unsigned short *)0x50000000)
#endif

/* Display is 320x200, DOOM's native resolution */
#define FB_WIDTH    SCREENWIDTH
#define FB_HEIGHT   SCREENHEIGHT

/* Palette storage (RGB components) */
static byte palette_r[256];
static byte palette_g[256];
static byte palette_b[256];

/* Screen buffer pointer */
static byte *screen_buffer = NULL;

void I_InitGraphics(void)
{
    /* Allocate screen buffer (320x200 indexed color) */
    screen_buffer = (byte *)I_AllocLow(SCREENWIDTH * SCREENHEIGHT);
    if (screen_buffer) {
        screens[0] = screen_buffer;
    }
}

void I_ShutdownGraphics(void)
{
    /* Nothing to clean up in baremetal */
}

void I_SetPalette(byte *palette)
{
    int i;

    for (i = 0; i < 256; i++) {
        /* Apply gamma correction from DOOM's gamma table */
        palette_r[i] = gammatable[usegamma][*palette++];
        palette_g[i] = gammatable[usegamma][*palette++];
        palette_b[i] = gammatable[usegamma][*palette++];
    }
}

void I_UpdateNoBlit(void)
{
    /* Update without blitting - used during wipes */
}

void I_FinishUpdate(void)
{
#ifdef FRAMEBUFFER_BASE
    /*
     * Copy indexed color buffer to RGB framebuffer
     *
     * This assumes RGB565 format. Adjust for your display:
     * - RGB565: 5 bits red, 6 bits green, 5 bits blue (16-bit)
     * - RGB888: 8 bits each (24-bit)
     * - RGBA8888: 8 bits each with alpha (32-bit)
     */
    byte *src = screens[0];
    volatile unsigned short *dst = FRAMEBUFFER_BASE;
    int i;

    for (i = 0; i < SCREENWIDTH * SCREENHEIGHT; i++) {
        byte idx = *src++;
        /* Convert to RGB565 */
        *dst++ = ((palette_r[idx] >> 3) << 11) |
                 ((palette_g[idx] >> 2) << 5)  |
                 (palette_b[idx] >> 3);
    }
#endif
}

void I_ReadScreen(byte *scr)
{
    memcpy(scr, screens[0], SCREENWIDTH * SCREENHEIGHT);
}

void I_StartFrame(void)
{
    /* Called at start of frame - can be used for frame timing */
}

void I_StartTic(void)
{
    /*
     * Poll input devices and queue events
     *
     * CUSTOMIZE: Read from your input hardware here
     * Use D_PostEvent() to send events to DOOM
     *
     * Example for a hypothetical keyboard:
     *
     * event_t event;
     * int key = read_keyboard();
     * if (key) {
     *     event.type = ev_keydown;
     *     event.data1 = translate_key(key);
     *     D_PostEvent(&event);
     * }
     */
}

/* I_BeginRead and I_EndRead are defined in i_system_baremetal.c */
