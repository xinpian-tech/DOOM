/*
 * DOOM Baremetal RISC-V Video and Input Interface
 *
 * Implements framebuffer video output and UART keyboard input.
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

/*
 * UART registers (NS16550A compatible)
 */
#define UART_BASE       0x10000000
#define UART_RBR        (*(volatile unsigned char *)(UART_BASE + 0))  /* Receive Buffer */
#define UART_LSR        (*(volatile unsigned char *)(UART_BASE + 5))  /* Line Status */
#define UART_LSR_DR     0x01  /* Data Ready */

/* UART for debug output */
static void video_uart_puts(const char *s)
{
    volatile unsigned char *uart = (volatile unsigned char *)UART_BASE;
    while (*s) {
        *uart = *s++;
    }
}

/*
 * Check if UART has data available
 */
static int uart_data_available(void)
{
    return (UART_LSR & UART_LSR_DR) != 0;
}

/*
 * Read a character from UART (non-blocking, returns -1 if no data)
 */
static int uart_getchar(void)
{
    if (uart_data_available()) {
        return UART_RBR;
    }
    return -1;
}

/*
 * Key state tracking for proper key up/down events
 * Keys are held for KEY_HOLD_FRAMES frames before auto-release
 */
#define KEY_HOLD_FRAMES 35  /* Hold keys for ~1s at 35fps */
static unsigned char key_state[256];     /* Track which keys are pressed */
static unsigned char key_hold_timer[256]; /* Countdown timer for key release */

/*
 * Translate ASCII/terminal input to DOOM key codes
 */
static int translate_key(int c)
{
    /* Arrow keys come as escape sequences: ESC [ A/B/C/D */
    /* We handle the final character here after escape processing */

    switch (c) {
        /* Letters - DOOM uses lowercase */
        case 'A': case 'a': return 'a';
        case 'B': case 'b': return 'b';
        case 'C': case 'c': return 'c';
        case 'D': case 'd': return 'd';
        case 'E': case 'e': return 'e';
        case 'F': case 'f': return 'f';
        case 'G': case 'g': return 'g';
        case 'H': case 'h': return 'h';
        case 'I': case 'i': return 'i';
        case 'J': case 'j': return 'j';
        case 'K': case 'k': return 'k';
        case 'L': case 'l': return 'l';
        case 'M': case 'm': return 'm';
        case 'N': case 'n': return 'n';
        case 'O': case 'o': return 'o';
        case 'P': case 'p': return 'p';
        case 'Q': case 'q': return 'q';
        case 'R': case 'r': return 'r';
        case 'S': case 's': return 's';
        case 'T': case 't': return 't';
        case 'U': case 'u': return 'u';
        case 'V': case 'v': return 'v';
        case 'W': case 'w': return 'w';
        case 'X': case 'x': return 'x';
        case 'Y': case 'y': return 'y';
        case 'Z': case 'z': return 'z';

        /* Numbers */
        case '0': return '0';
        case '1': return '1';
        case '2': return '2';
        case '3': return '3';
        case '4': return '4';
        case '5': return '5';
        case '6': return '6';
        case '7': return '7';
        case '8': return '8';
        case '9': return '9';

        /* Special keys */
        case 27:  return KEY_ESCAPE;    /* ESC */
        case 13:  return KEY_ENTER;     /* Enter/CR */
        case 10:  return KEY_ENTER;     /* Newline/LF */
        case 9:   return KEY_TAB;       /* Tab */
        case 32:  return ' ';           /* Space */
        case 127: return KEY_BACKSPACE; /* Backspace/DEL */
        case 8:   return KEY_BACKSPACE; /* Backspace */

        /* Symbols */
        case '-': return KEY_MINUS;
        case '=': return KEY_EQUALS;
        case '+': return KEY_EQUALS;    /* Shift+= */
        case '[': return '[';
        case ']': return ']';
        case ',': return ',';
        case '.': return '.';
        case '/': return '/';
        case '\\': return '\\';
        case '\'': return '\'';
        case ';': return ';';
        case '`': return '`';

        /* Control characters for modifiers */
        case 1:   return KEY_RCTRL;     /* Ctrl+A - use as Ctrl */
        case 6:   return KEY_RALT;      /* Ctrl+F - use as Alt */

        default:
            if (c >= 32 && c < 127) {
                return c;  /* Printable ASCII */
            }
            return 0;  /* Unknown */
    }
}

/*
 * Post a key event to DOOM
 */
static void post_key_event(int key, int pressed)
{
    event_t event;

    if (key == 0 || key >= 256) return;

    event.type = pressed ? ev_keydown : ev_keyup;
    event.data1 = key;
    event.data2 = 0;
    event.data3 = 0;

    D_PostEvent(&event);
}

/*
 * Press a key with auto-release after KEY_HOLD_FRAMES frames
 */
static void press_key(int key)
{
    if (key == 0 || key >= 256) return;

    if (!key_state[key]) {
        /* Key not currently pressed - send keydown */
        post_key_event(key, 1);
        key_state[key] = 1;
    }
    /* Reset/extend hold timer */
    key_hold_timer[key] = KEY_HOLD_FRAMES;
}

/*
 * Process auto-release of held keys
 */
static void process_key_releases(void)
{
    int i;
    for (i = 0; i < 256; i++) {
        if (key_state[i] && key_hold_timer[i] > 0) {
            key_hold_timer[i]--;
            if (key_hold_timer[i] == 0) {
                /* Timer expired - release key */
                post_key_event(i, 0);
                key_state[i] = 0;
            }
        }
    }
}

/*
 * Escape sequence state machine with timeout
 */
static int esc_state = 0;       /* 0=normal, 1=got ESC, 2=got ESC [ */
static int esc_timeout = 0;     /* Frames since ESC received */
#define ESC_TIMEOUT_FRAMES 10   /* Process pending ESC after this many frames (~0.3s) */

void I_InitGraphics(void)
{
    video_uart_puts("I_InitGraphics: Initializing...\r\n");

    /* Clear key state and hold timers */
    memset(key_state, 0, sizeof(key_state));
    memset(key_hold_timer, 0, sizeof(key_hold_timer));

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

    video_uart_puts("I_InitGraphics: Input enabled (UART).\r\n");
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
    int c;
    int key;
    int got_input = 0;

    /* Process auto-release of held keys first */
    process_key_releases();

    /* Check for escape sequence timeout */
    if (esc_state > 0) {
        esc_timeout++;
        if (esc_timeout >= ESC_TIMEOUT_FRAMES) {
            /* Timeout - treat pending ESC as standalone ESC key */
            press_key(KEY_ESCAPE);
            esc_state = 0;
            esc_timeout = 0;
        }
    }

    /* Poll UART for input */
    while ((c = uart_getchar()) != -1) {
        got_input = 1;
        /* Handle escape sequences for arrow keys */
        if (esc_state == 0) {
            if (c == 27) {
                esc_state = 1;  /* Got ESC */
                esc_timeout = 0;  /* Reset timeout */
                continue;
            }
        } else if (esc_state == 1) {
            esc_timeout = 0;  /* Got continuation, reset timeout */
            if (c == '[' || c == 'O') {
                esc_state = 2;  /* Got ESC [ or ESC O */
                continue;
            } else {
                /* ESC followed by something else - send ESC */
                press_key(KEY_ESCAPE);
                esc_state = 0;
                /* Fall through to process this character */
            }
        } else if (esc_state == 2) {
            /* Arrow keys: ESC [ A/B/C/D */
            esc_state = 0;
            esc_timeout = 0;
            switch (c) {
                case 'A': key = KEY_UPARROW;    break;
                case 'B': key = KEY_DOWNARROW;  break;
                case 'C': key = KEY_RIGHTARROW; break;
                case 'D': key = KEY_LEFTARROW;  break;
                default:  key = 0; break;
            }
            if (key) {
                press_key(key);
            }
            continue;
        }

        /* Regular key - translate and send with hold */
        key = translate_key(c);
        if (key) {
            press_key(key);
        }
    }
}

/* I_BeginRead and I_EndRead are defined in i_system_baremetal.c */
