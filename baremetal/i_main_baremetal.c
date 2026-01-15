/*
 * DOOM Baremetal RISC-V Main Entry Point
 *
 * Calls D_DoomMain() to start the game.
 */

#include "doomdef.h"
#include "m_argv.h"
#include "d_main.h"

/* Direct UART write for early debug */
static void uart_puts(const char *s)
{
    volatile unsigned char *uart = (volatile unsigned char *)0x10000000;
    while (*s) {
        *uart = *s++;
    }
}

/* External to check gamemode after IdentifyVersion */
extern int gamemode;

int main(int argc, char **argv)
{
    /* Direct UART output - bypasses newlib stdio which may hang */
    uart_puts("\r\n\r\n");
    uart_puts("================================\r\n");
    uart_puts("  DOOM Baremetal RISC-V\r\n");
    uart_puts("  Starting...\r\n");
    uart_puts("================================\r\n");

    /* Store command line arguments for DOOM */
    myargc = argc;
    myargv = argv;

    /* Force registered mode for embedded doom.wad */
    uart_puts("Setting gamemode to registered...\r\n");

    uart_puts("Calling D_DoomMain()...\r\n");

    /* Start DOOM */
    D_DoomMain();

    /* Should never reach here */
    return 0;
}
