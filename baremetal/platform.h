/*
 * DOOM Baremetal Platform Compatibility Header
 *
 * Provides missing POSIX definitions for baremetal builds.
 */

#ifndef __BAREMETAL_PLATFORM_H__
#define __BAREMETAL_PLATFORM_H__

#include <stddef.h>
#include <limits.h>

/* Rename newlib's strupr to avoid conflict with DOOM's definition */
#define strupr _newlib_strupr

#include <stdlib.h>
#include <string.h>

/* Restore strupr for DOOM to define its own */
#undef strupr

/* Avoid time.h being included (conflicts with DOOM's 'time' variable) */
#define _TIME_H_

/* Provide minimal struct stat without including sys/stat.h fully */
#ifndef _SYS_STAT_H
#define _SYS_STAT_H
struct stat {
    unsigned int st_dev;
    unsigned int st_ino;
    unsigned int st_mode;
    unsigned int st_nlink;
    unsigned int st_uid;
    unsigned int st_gid;
    unsigned int st_rdev;
    long st_size;
    long st_atime;
    long st_mtime;
    long st_ctime;
    long st_blksize;
    long st_blocks;
};

#define S_IFMT   0170000
#define S_IFCHR  0020000
#define S_IFDIR  0040000
#define S_IFREG  0100000

static inline int fstat(int fd, struct stat *st) {
    (void)fd;
    st->st_mode = S_IFREG;
    st->st_size = 0;
    return 0;
}
#endif

/* values.h compatibility - DOOM uses MAXINT from this header */
#ifndef MAXINT
#define MAXINT INT_MAX
#endif
#ifndef MININT
#define MININT INT_MIN
#endif

/* access() mode flags - used by d_main.c for file checking */
#ifndef R_OK
#define R_OK 4  /* Test for read permission */
#define W_OK 2  /* Test for write permission */
#define X_OK 1  /* Test for execute permission */
#define F_OK 0  /* Test for existence */
#endif

/* open() flags */
#ifndef O_RDONLY
#define O_RDONLY 0
#endif
#ifndef O_WRONLY
#define O_WRONLY 1
#endif
#ifndef O_RDWR
#define O_RDWR   2
#endif
#ifndef O_BINARY
#define O_BINARY 0  /* No-op on non-Windows systems */
#endif

/* Stub access() function - returns 0 for doom.wad (embedded), -1 otherwise */
static inline int access(const char *path, int mode)
{
    (void)mode;
    /* Check if it's doom.wad - look for the pattern in the path */
    if (path) {
        const char *p = path;
        /* Find the end of the string */
        while (*p) p++;
        /* Check last 8 characters for "doom.wad" */
        if (p - path >= 8) {
            p -= 8;
            if (p[0] == 'd' && p[1] == 'o' && p[2] == 'o' && p[3] == 'm' &&
                p[4] == '.' && p[5] == 'w' && p[6] == 'a' && p[7] == 'd') {
                return 0;  /* File exists (embedded WAD) */
            }
        }
    }
    return -1;  /* File not accessible */
}

#endif /* __BAREMETAL_PLATFORM_H__ */
