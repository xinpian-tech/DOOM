/*
 * QEMU ramfb (RAM Framebuffer) Driver
 *
 * Simple framebuffer driver for QEMU's ramfb device.
 * Uses fw_cfg DMA interface to configure the framebuffer.
 */

#include <string.h>
#include "doomdef.h"

/* fw_cfg MMIO addresses for QEMU virt machine */
#define FW_CFG_BASE         0x10100000
#define FW_CFG_CTRL_ADDR    ((volatile unsigned short *)FW_CFG_BASE)
#define FW_CFG_DATA_ADDR    ((volatile unsigned char *)(FW_CFG_BASE + 8))
#define FW_CFG_DMA_ADDR     ((volatile unsigned int *)(FW_CFG_BASE + 16))

/* fw_cfg selectors */
#define FW_CFG_SIGNATURE    0x0000
#define FW_CFG_FILE_DIR     0x0019

/* DMA operations */
#define FW_CFG_DMA_CTL_ERROR   0x01
#define FW_CFG_DMA_CTL_READ    0x02
#define FW_CFG_DMA_CTL_SKIP    0x04
#define FW_CFG_DMA_CTL_SELECT  0x08
#define FW_CFG_DMA_CTL_WRITE   0x10

/* ramfb configuration structure */
struct ramfb_cfg {
    unsigned long long addr;
    unsigned int fourcc;
    unsigned int flags;
    unsigned int width;
    unsigned int height;
    unsigned int stride;
} __attribute__((packed));

/* DMA access structure - must be naturally aligned */
struct fw_cfg_dma_access {
    unsigned int control;   /* BE: control flags */
    unsigned int length;    /* BE: transfer length */
    unsigned long long address; /* BE: buffer address */
} __attribute__((packed, aligned(8)));

/* Swap bytes for big-endian fw_cfg */
static unsigned int bswap32(unsigned int x) {
    return ((x & 0xff) << 24) | ((x & 0xff00) << 8) |
           ((x >> 8) & 0xff00) | ((x >> 24) & 0xff);
}

static unsigned long long bswap64(unsigned long long x) {
    return ((unsigned long long)bswap32(x & 0xffffffff) << 32) |
           bswap32(x >> 32);
}

static unsigned short bswap16(unsigned short x) {
    return ((x & 0xff) << 8) | ((x >> 8) & 0xff);
}

/*
 * Framebuffer memory location.
 * Must not conflict with zone allocator or malloc heap.
 * Place it near end of RAM, before the heap_end.
 */
#define RAMFB_ADDR      0x81C00000  /* 256KB before heap_end */
#define RAMFB_WIDTH     320
#define RAMFB_HEIGHT    200
#define RAMFB_STRIDE    (RAMFB_WIDTH * 4)
#define RAMFB_SIZE      (RAMFB_STRIDE * RAMFB_HEIGHT)  /* ~250KB */

/* DRM fourcc for XRGB8888 */
#define DRM_FORMAT_XRGB8888 0x34325258  /* 'XR24' little-endian */

/* Global framebuffer pointer */
volatile unsigned int *ramfb_base = (volatile unsigned int *)RAMFB_ADDR;

/* DMA buffer - must be 8-byte aligned, placed in a known location */
static struct fw_cfg_dma_access dma_buf __attribute__((aligned(8)));

/* Memory barrier to ensure MMIO ordering */
static inline void mmio_barrier(void) {
    __asm__ volatile ("fence iorw, iorw" ::: "memory");
}

/* Debug UART output */
static void ramfb_debug(const char *s) {
    volatile unsigned char *uart = (volatile unsigned char *)0x10000000;
    while (*s) {
        *uart = *s++;
    }
}

static void ramfb_debug_hex(unsigned int val) {
    static const char hex[] = "0123456789ABCDEF";
    volatile unsigned char *uart = (volatile unsigned char *)0x10000000;
    int i;
    for (i = 28; i >= 0; i -= 4) {
        *uart = hex[(val >> i) & 0xF];
    }
}

/*
 * Perform fw_cfg DMA operation
 * Returns 0 on success, -1 on error
 */
static int fw_cfg_dma(unsigned int control, void *buffer, unsigned int length) {
    unsigned long long dma_addr;
    unsigned int status;

    /* Set up DMA descriptor (all fields are big-endian) */
    dma_buf.control = bswap32(control);
    dma_buf.length = bswap32(length);
    dma_buf.address = bswap64((unsigned long long)(unsigned int)buffer);

    mmio_barrier();

    /* Write DMA address to trigger transfer (64-bit, big-endian) */
    dma_addr = (unsigned long long)(unsigned int)&dma_buf;

    /* Write high 32 bits first, then low 32 bits */
    FW_CFG_DMA_ADDR[0] = bswap32((unsigned int)(dma_addr >> 32));
    mmio_barrier();
    FW_CFG_DMA_ADDR[1] = bswap32((unsigned int)(dma_addr & 0xFFFFFFFF));
    mmio_barrier();

    /* Wait for DMA to complete (control field cleared) */
    int timeout = 100000;
    while (timeout-- > 0) {
        mmio_barrier();
        status = bswap32(dma_buf.control);
        if (status == 0) {
            return 0;  /* Success */
        }
        if (status & FW_CFG_DMA_CTL_ERROR) {
            ramfb_debug("fw_cfg DMA error\r\n");
            return -1;
        }
    }

    ramfb_debug("fw_cfg DMA timeout\r\n");
    return -1;
}

/*
 * Select fw_cfg entry using DMA (avoids direct MMIO read issues)
 */
static int fw_cfg_select_dma(unsigned short selector) {
    unsigned int control = FW_CFG_DMA_CTL_SELECT | ((unsigned int)selector << 16);
    return fw_cfg_dma(control, NULL, 0);
}

/*
 * Read data from selected fw_cfg entry using DMA
 */
static int fw_cfg_read_dma(void *buffer, unsigned int length) {
    return fw_cfg_dma(FW_CFG_DMA_CTL_READ, buffer, length);
}

/*
 * Write data to selected fw_cfg entry using DMA
 */
static int fw_cfg_write_dma(void *buffer, unsigned int length) {
    return fw_cfg_dma(FW_CFG_DMA_CTL_WRITE, buffer, length);
}

/* Check if fw_cfg is available by reading signature via DMA */
static int fw_cfg_check_signature(void) {
    unsigned char sig[4] = {0};

    ramfb_debug("fw_cfg: checking via DMA...\r\n");

    /* Select signature entry */
    if (fw_cfg_select_dma(FW_CFG_SIGNATURE) < 0) {
        ramfb_debug("fw_cfg: select failed\r\n");
        return 0;
    }

    /* Read signature via DMA */
    if (fw_cfg_read_dma(sig, 4) < 0) {
        ramfb_debug("fw_cfg: read failed\r\n");
        return 0;
    }

    ramfb_debug("fw_cfg: sig = ");
    ramfb_debug_hex((sig[0] << 24) | (sig[1] << 16) | (sig[2] << 8) | sig[3]);
    ramfb_debug("\r\n");

    /* Check for "QEMU" */
    if (sig[0] == 'Q' && sig[1] == 'E' && sig[2] == 'M' && sig[3] == 'U') {
        ramfb_debug("fw_cfg: signature OK\r\n");
        return 1;
    }

    return 0;
}

/* fw_cfg file entry structure */
struct fw_cfg_file {
    unsigned int size;      /* BE */
    unsigned short select;  /* BE */
    unsigned short reserved;
    char name[56];
} __attribute__((packed));

/* Find fw_cfg file by name and return its selector */
static int fw_cfg_find_file(const char *name) {
    unsigned int count;
    int i;
    struct fw_cfg_file file;

    /* First check if fw_cfg is even available */
    if (!fw_cfg_check_signature()) {
        return -1;
    }

    /* Select file directory */
    if (fw_cfg_select_dma(FW_CFG_FILE_DIR) < 0) {
        return -1;
    }

    /* Read file count (big-endian) */
    if (fw_cfg_read_dma(&count, 4) < 0) {
        return -1;
    }
    count = bswap32(count);

    ramfb_debug("fw_cfg: file count = ");
    ramfb_debug_hex(count);
    ramfb_debug("\r\n");

    /* Sanity check */
    if (count > 1000) {
        return -1;
    }

    /* Search for file */
    for (i = 0; i < (int)count; i++) {
        if (fw_cfg_read_dma(&file, sizeof(file)) < 0) {
            return -1;
        }

        if (strcmp(file.name, name) == 0) {
            unsigned short sel = bswap16(*(unsigned short *)&file.select);
            ramfb_debug("fw_cfg: found ");
            ramfb_debug(name);
            ramfb_debug(" at selector ");
            ramfb_debug_hex(sel);
            ramfb_debug("\r\n");
            return sel;
        }
    }

    ramfb_debug("fw_cfg: ");
    ramfb_debug(name);
    ramfb_debug(" not found\r\n");
    return -1;
}

/* Initialize ramfb */
int ramfb_init(void) {
    struct ramfb_cfg cfg;
    int selector;

    ramfb_debug("ramfb: initializing...\r\n");

    /* Find the etc/ramfb file */
    selector = fw_cfg_find_file("etc/ramfb");
    if (selector < 0) {
        ramfb_debug("ramfb: not available\r\n");
        return -1;
    }

    /* Clear framebuffer */
    memset((void *)RAMFB_ADDR, 0, RAMFB_SIZE);

    /* Configure ramfb (all values big-endian) */
    cfg.addr = bswap64(RAMFB_ADDR);
    cfg.fourcc = bswap32(DRM_FORMAT_XRGB8888);
    cfg.flags = 0;
    cfg.width = bswap32(RAMFB_WIDTH);
    cfg.height = bswap32(RAMFB_HEIGHT);
    cfg.stride = bswap32(RAMFB_STRIDE);

    /* Select ramfb config */
    if (fw_cfg_select_dma(selector) < 0) {
        ramfb_debug("ramfb: select failed\r\n");
        return -1;
    }

    /* Write configuration via DMA */
    if (fw_cfg_write_dma(&cfg, sizeof(cfg)) < 0) {
        ramfb_debug("ramfb: config write failed\r\n");
        return -1;
    }

    ramfb_debug("ramfb: initialized successfully\r\n");
    return 0;
}

/* Get framebuffer base address */
volatile unsigned int *ramfb_get_base(void) {
    return ramfb_base;
}
