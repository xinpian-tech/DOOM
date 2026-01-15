/*
 * DOOM Baremetal RISC-V Network Interface
 *
 * Stub implementation - single player only.
 */

#include "doomdef.h"
#include "i_system.h"
#include "d_event.h"
#include "d_net.h"
#include "m_argv.h"
#include "i_net.h"

/* Network command buffer storage */
static doomcom_t doomcom_storage;

/* doomcom pointer is defined in d_net.c */
extern doomcom_t *doomcom;

void I_InitNetwork(void)
{
    doomcom = &doomcom_storage;

    /* Single player mode */
    doomcom->id = DOOMCOM_ID;
    doomcom->numplayers = 1;
    doomcom->numnodes = 1;
    doomcom->deathmatch = 0;
    doomcom->consoleplayer = 0;
    doomcom->ticdup = 1;
    doomcom->extratics = 0;
}

void I_NetCmd(void)
{
    /* No network operations in single-player mode */
}
