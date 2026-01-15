/*
 * DOOM Baremetal RISC-V Syscall Stubs
 *
 * Minimal syscall implementations for newlib
 */

#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

/* Linker-provided symbols */
extern char _heap_start[];
extern char _heap_end[];

/* Current break position for sbrk */
static char *heap_ptr = 0;

/* Increase program data space (heap) */
void *_sbrk(ptrdiff_t incr)
{
    char *prev_heap_ptr;

    if (heap_ptr == 0) {
        heap_ptr = _heap_start;
    }

    prev_heap_ptr = heap_ptr;

    if (heap_ptr + incr > _heap_end) {
        /* Out of memory */
        errno = ENOMEM;
        return (void *)-1;
    }

    heap_ptr += incr;
    return (void *)prev_heap_ptr;
}

/* UART base address for QEMU virt machine */
#ifndef UART_BASE
#define UART_BASE ((volatile unsigned char *)0x10000000)
#endif

/* Write to file descriptor - outputs to UART for debugging */
int _write(int fd, const void *buf, size_t count)
{
    (void)fd;
    const unsigned char *p = (const unsigned char *)buf;
    for (size_t i = 0; i < count; i++) {
        *UART_BASE = p[i];
    }
    return count;
}

/* Read from file descriptor (stub - no I/O) */
int _read(int fd, void *buf, size_t count)
{
    (void)fd;
    (void)buf;
    (void)count;
    return 0;
}

/* Close file descriptor (stub) */
int _close(int fd)
{
    (void)fd;
    return -1;
}

/* Get file status (stub) */
int _fstat(int fd, struct stat *st)
{
    (void)fd;
    st->st_mode = S_IFCHR;
    return 0;
}

/* Check if fd is a terminal (stub) */
int _isatty(int fd)
{
    (void)fd;
    return 1;
}

/* Seek in file (stub) */
off_t _lseek(int fd, off_t offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return 0;
}

/* Open file (stub) */
int _open(const char *path, int flags, int mode)
{
    (void)path;
    (void)flags;
    (void)mode;
    errno = ENOENT;
    return -1;
}

/* Get process ID (stub) */
int _getpid(void)
{
    return 1;
}

/* Send signal to process (stub) */
int _kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}

/* Exit program */
extern void _halt(void);

void _exit(int status)
{
    (void)status;
    _halt();
    __builtin_unreachable();
}

/* mkdir stub - always fail in baremetal */
int mkdir(const char *path, int mode)
{
    (void)path;
    (void)mode;
    errno = ENOENT;
    return -1;
}

/*
 * Compiler runtime stubs for soft-float and 64-bit operations
 * These are normally provided by compiler-rt/libgcc but we stub them
 * since DOOM doesn't actually use floating point heavily
 */

/* 64-bit division */
unsigned long long __udivdi3(unsigned long long a, unsigned long long b)
{
    unsigned long long result = 0;
    if (b == 0) return 0;
    while (a >= b) {
        a -= b;
        result++;
    }
    return result;
}

long long __divdi3(long long a, long long b)
{
    int neg = 0;
    if (a < 0) { a = -a; neg = !neg; }
    if (b < 0) { b = -b; neg = !neg; }
    long long result = (long long)__udivdi3((unsigned long long)a, (unsigned long long)b);
    return neg ? -result : result;
}

unsigned long long __umoddi3(unsigned long long a, unsigned long long b)
{
    if (b == 0) return 0;
    while (a >= b) {
        a -= b;
    }
    return a;
}

long long __moddi3(long long a, long long b)
{
    int neg = 0;
    if (a < 0) { a = -a; neg = 1; }
    if (b < 0) { b = -b; }
    long long result = (long long)__umoddi3((unsigned long long)a, (unsigned long long)b);
    return neg ? -result : result;
}

/* Floating point stubs - DOOM uses fixed-point math so these may not be called */
double __floatdidf(long long a)
{
    (void)a;
    return 0.0;
}

long long __fixdfdi(double a)
{
    (void)a;
    return 0;
}

double __trunctfdf2(long double a)
{
    (void)a;
    return 0.0;
}

/* Extend double to long double */
long double __extenddftf2(double a)
{
    (void)a;
    return 0.0L;
}
