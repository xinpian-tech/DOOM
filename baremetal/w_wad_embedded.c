/*
 * DOOM Baremetal Embedded WAD Support
 *
 * Loads WAD data from memory instead of filesystem.
 * The WAD data is linked directly into the binary.
 */

#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "doomtype.h"
#include "m_swap.h"
#include "i_system.h"
#include "z_zone.h"
#include "w_wad.h"

/* External symbols for embedded WAD data (provided by linker) */
extern const unsigned char _binary_doom_wad_start[];
extern const unsigned char _binary_doom_wad_end[];

/* Globals */
lumpinfo_t *lumpinfo;
int numlumps;
void **lumpcache;

/* Pointer to embedded WAD data */
static const unsigned char *wad_data = NULL;
static int wad_size = 0;

#define strcmpi strcasecmp

void strupr(char *s)
{
    while (*s) {
        *s = toupper(*s);
        s++;
    }
}

/* Extract base filename */
void ExtractFileBase(char *path, char *dest)
{
    char *src;
    int length;

    src = path + strlen(path) - 1;

    while (src != path && *(src - 1) != '\\' && *(src - 1) != '/') {
        src--;
    }

    memset(dest, 0, 8);
    length = 0;

    while (*src && *src != '.') {
        if (++length == 9)
            I_Error("Filename base of %s >8 chars", path);
        *dest++ = toupper((int)*src++);
    }
}

/* Direct UART for debug output */
static void wad_uart_puts(const char *s)
{
    volatile unsigned char *uart = (volatile unsigned char *)0x10000000;
    while (*s) {
        *uart = *s++;
    }
}

/*
 * W_AddEmbeddedWad
 * Add the embedded WAD data to the lump directory
 */
static void W_AddEmbeddedWad(void)
{
    wadinfo_t header;
    lumpinfo_t *lump_p;
    unsigned i;
    int startlump;
    const filelump_t *fileinfo;

    wad_uart_puts("W_AddEmbeddedWad: Loading embedded WAD...\r\n");

    if (!wad_data || wad_size < sizeof(wadinfo_t)) {
        I_Error("No embedded WAD data found");
    }

    /* Read header from memory */
    memcpy(&header, wad_data, sizeof(header));

    if (strncmp(header.identification, "IWAD", 4)) {
        if (strncmp(header.identification, "PWAD", 4)) {
            I_Error("Embedded WAD doesn't have IWAD or PWAD id");
        }
    }

    header.numlumps = LONG(header.numlumps);
    header.infotableofs = LONG(header.infotableofs);

    startlump = numlumps;
    numlumps += header.numlumps;

    /* Get pointer to lump directory in WAD data */
    fileinfo = (const filelump_t *)(wad_data + header.infotableofs);

    /* Allocate lumpinfo */
    lumpinfo = realloc(lumpinfo, numlumps * sizeof(lumpinfo_t));
    if (!lumpinfo)
        I_Error("Couldn't realloc lumpinfo");

    lump_p = &lumpinfo[startlump];

    /* Fill in lumpinfo from embedded data */
    for (i = startlump; i < numlumps; i++, lump_p++, fileinfo++) {
        lump_p->handle = -2;  /* Special marker for embedded WAD */
        lump_p->position = LONG(fileinfo->filepos);
        lump_p->size = LONG(fileinfo->size);
        strncpy(lump_p->name, fileinfo->name, 8);
    }

    wad_uart_puts("W_AddEmbeddedWad: WAD loaded successfully!\r\n");
}

/*
 * W_InitEmbeddedWad
 * Initialize WAD system with embedded data
 */
void W_InitMultipleFiles(char **filenames)
{
    int size;

    (void)filenames;  /* Ignore filenames, use embedded WAD */

    wad_uart_puts("W_InitMultipleFiles: Initializing embedded WAD...\r\n");

    /* Set up embedded WAD data pointer */
    wad_data = _binary_doom_wad_start;
    wad_size = _binary_doom_wad_end - _binary_doom_wad_start;

    numlumps = 0;
    lumpinfo = malloc(1);

    /* Add the embedded WAD */
    W_AddEmbeddedWad();

    if (!numlumps)
        I_Error("W_InitFiles: no lumps found in embedded WAD");

    /* Set up caching */
    size = numlumps * sizeof(*lumpcache);
    lumpcache = malloc(size);

    if (!lumpcache)
        I_Error("Couldn't allocate lumpcache");

    memset(lumpcache, 0, size);
}

void W_InitFile(char *filename)
{
    char *names[2];
    names[0] = filename;
    names[1] = NULL;
    W_InitMultipleFiles(names);
}

int W_NumLumps(void)
{
    return numlumps;
}

int W_CheckNumForName(char *name)
{
    union {
        char s[9];
        int x[2];
    } name8;

    int v1, v2;
    lumpinfo_t *lump_p;

    strncpy(name8.s, name, 8);
    name8.s[8] = 0;
    strupr(name8.s);

    v1 = name8.x[0];
    v2 = name8.x[1];

    lump_p = lumpinfo + numlumps;

    while (lump_p-- != lumpinfo) {
        if (*(int *)lump_p->name == v1 &&
            *(int *)&lump_p->name[4] == v2) {
            return lump_p - lumpinfo;
        }
    }

    return -1;
}

int W_GetNumForName(char *name)
{
    int i;

    i = W_CheckNumForName(name);

    if (i == -1)
        I_Error("W_GetNumForName: %s not found!", name);

    return i;
}

int W_LumpLength(int lump)
{
    if (lump >= numlumps)
        I_Error("W_LumpLength: %i >= numlumps", lump);

    return lumpinfo[lump].size;
}

/*
 * W_ReadLump
 * Read lump data from embedded WAD memory
 */
void W_ReadLump(int lump, void *dest)
{
    lumpinfo_t *l;
    const unsigned char *src;

    if (lump >= numlumps)
        I_Error("W_ReadLump: %i >= numlumps", lump);

    l = lumpinfo + lump;
    src = wad_data + l->position;

    /* Copy from embedded WAD data */
    memcpy(dest, src, l->size);
}

void *W_CacheLumpNum(int lump, int tag)
{
    byte *ptr;

    if ((unsigned)lump >= numlumps)
        I_Error("W_CacheLumpNum: %i >= numlumps", lump);

    if (!lumpcache[lump]) {
        ptr = Z_Malloc(W_LumpLength(lump), tag, &lumpcache[lump]);
        W_ReadLump(lump, lumpcache[lump]);
    } else {
        Z_ChangeTag(lumpcache[lump], tag);
    }

    return lumpcache[lump];
}

void *W_CacheLumpName(char *name, int tag)
{
    return W_CacheLumpNum(W_GetNumForName(name), tag);
}

/* Stubs for unused functions */
void W_Reload(void)
{
    /* Not supported for embedded WAD */
}

void W_Profile(void)
{
    /* Not supported for embedded WAD */
}
