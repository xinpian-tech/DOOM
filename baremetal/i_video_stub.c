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
 * Framebuffer configuration - using QEMU ramfb device
 */
#define FRAMEBUFFER_32BIT   1  /* Use 32-bit XRGB format */

/* ramfb driver functions */
extern int ramfb_init(void);
extern volatile unsigned int *ramfb_get_base(void);

static volatile unsigned int *framebuffer_base = 0;

/* Display is 320x200, DOOM's native resolution */
#define FB_WIDTH    SCREENWIDTH
#define FB_HEIGHT   SCREENHEIGHT

/* Palette storage (RGB components) */
static byte palette_r[256];
static byte palette_g[256];
static byte palette_b[256];

/* Screen buffer pointer */
static byte *screen_buffer = NULL;

/* UART for debug output */
static void video_uart_puts(const char *s)
{
    volatile unsigned char *uart = (volatile unsigned char *)0x10000000;
    while (*s) {
        *uart = *s++;
    }
}

void I_InitGraphics(void)
{
    video_uart_puts("I_InitGraphics: Initializing...\r\n");

    /* Initialize ramfb */
    if (ramfb_init() == 0) {
        framebuffer_base = ramfb_get_base();
        video_uart_puts("I_InitGraphics: ramfb initialized.\r\n");
    } else {
        video_uart_puts("I_InitGraphics: ramfb not available.\r\n");
    }

    /* Allocate screen buffer (320x200 indexed color) */
    screen_buffer = (byte *)I_AllocLow(SCREENWIDTH * SCREENHEIGHT);
    if (screen_buffer) {
        screens[0] = screen_buffer;
        video_uart_puts("I_InitGraphics: Screen buffer allocated.\r\n");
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
    if (!framebuffer_base || !screens[0]) {
        return;
    }

    /*
     * Copy indexed color buffer to RGB framebuffer
     */
    byte *src = screens[0];
    volatile unsigned int *dst = framebuffer_base;
    int i;

    /* 32-bit XRGB8888 format */
    for (i = 0; i < SCREENWIDTH * SCREENHEIGHT; i++) {
        byte idx = *src++;
        /* Convert to XRGB8888: 0x00RRGGBB */
        *dst++ = (palette_r[idx] << 16) |
                 (palette_g[idx] << 8)  |
                 palette_b[idx];
    }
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
