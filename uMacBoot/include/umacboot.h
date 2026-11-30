
#ifndef UMACBOOT_H
#define UMACBOOT_H

#if defined(__m68k__) || defined(__mc68000__)
#define UMACBOOT_TARGET 1
#endif

#ifdef UMACBOOT_TARGET
typedef unsigned int uint32_t;
typedef unsigned short uint16_t;
typedef unsigned char uint8_t;
#else
#include "stdint.h"
#endif

/* plan.c: where the loader stages the kernel image (pure C). the command line goes at stage_lo, the image at
 * stage_lo + 512 */
struct mem_plan {
    uint32_t stage_lo, stage_hi;
    uint32_t image_addr;
    uint32_t min_lo;
};
#define PLAN_OK        0
#define PLAN_NO_MEMORY 1
#define PLAN_ROM_STACK 2
int plan_memory(uint32_t base, uint32_t file_size, uint32_t load_addr, uint32_t mem_size, uint32_t heap_end,
                uint32_t sys_lim, uint32_t rom_sp, struct mem_plan *p);


// disk layout (512-byte blocks)
#define UMACBOOT_BLOCK_SIZE     512
#define UMACBOOT_MAP_BLOCKS     3           /* partition map entries in blocks 1..3 */
#define UMACBOOT_LOADER_BLOCK   64          /* first block of the Apple_Driver partition (the umacboot blob) */
#define UMACBOOT_LOADER_MAX     64          /* blocks: the ROM allocates the blob in the system heap */
#define UMACBOOT_BOOT_START     128         /* first block of the "uClinux boot" Apple_HFS partition */
#define UMACBOOT_BOOT_BLOCKS    2048        /* 1 MB */
#define UMACBOOT_ROOT_START     4096        /* first block of the ext2 root partition (Linux sda1) */

#define UMACBOOT_MAGIC_IMAGE    0x554d4254  /* 'UMBT' */
#define UMACBOOT_BLOB_MAGIC     0x554d4c42  /* 'UMLB' */
#define UMACBOOT_VERSION        1
#define UMACBOOT_CMDLINE_MAX      256

struct umacboot_header {                      /* block 0 of the "uClinux boot" partition, zero-padded to 512 bytes */
    uint32_t magic, version;                /* UMACBOOT_MAGIC, 1 */
    uint32_t load_addr, entry;              /* lowest PT_LOAD p_vaddr (0x2000), e_entry */
    uint32_t file_size, mem_size;           /* bytes stored after the header / bytes from load_addr up to the end of bss */
    uint32_t image_block;                   /* first image block relative to the partition (1) */
    uint32_t image_sum;                     /* sum of the image as big-endian longs (zero-padded to a long) */
    char     cmdline[UMACBOOT_CMDLINE_MAX];   /* NUL-terminated, from user/cmdline */
    uint32_t header_sum;                    /* sum of all the longs above */
};

struct rom_state { uint32_t d5, a0, sp, a5, sr; };  /* filled by boot.s */

#ifdef UMACBOOT_TARGET
#include "stdarg.h"

void umacboot(const struct rom_state *rs) __attribute__((noreturn));

/* scsitrap.S: Pascal-convention wrappers around _SCSIDispatch ($A815). they return the SCSI Manager result, 0 = ok */
short scsi_get(void);                                       /* selector 1 */
short scsi_select(short id);                                /* 2 */
short scsi_cmd(const void *cdb, short len);                 /* 3 */
short scsi_complete(short *stat, short *msg, long ticks);   /* 4 */
short scsi_read(const void *tib);                           /* 5, TIB: scInc(1) addr len, scStop(7) */

/* scsi.c: READ(6) of count (1..255) 512-byte blocks, one retry on check condition/busy.
 * returns 0, a SCSI Manager error, or 0x100 | the SCSI status byte */
int read_blocks(int id, uint32_t lba, int count, void *buf);

/* handoff.S: interrupts off, copy the image from src to load, clear the bss up to mem_size, then
 * entry(512, 342, cmdline, machine_info). never returns */
void handoff(void *src, uint32_t load, uint32_t file_size, uint32_t mem_size, uint32_t entry, const char *cmdline,
             uint32_t machine_info) __attribute__((noreturn));

/* console.c: 8x8 text on ScrnBase */
void console_init(void);
void console_putc(int c);
void console_vprintf(const char *fmt, va_list ap);
void cprintf(const char *fmt, ...);

/* util.c */
void *memcpy(void *dst, const void *src, unsigned long n);
void *memmove(void *dst, const void *src, unsigned long n);
void *memset(void *dst, int c, unsigned long n);
int strcmp(const char *a, const char *b);
unsigned long strlen(const char *s);

#endif

#endif //UMACBOOT_H
