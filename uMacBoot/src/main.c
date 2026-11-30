/*
 *  umacboot is called by the bootloader
 *
 *  Author : PlutoTramble
 */


#include "../include/umacboot.h"

#define LM32(a)     (*(volatile uint32_t *) (a))
#define LM16(a)     (*(volatile uint16_t *) (a))

#define LM_MEMTOP   0x108
#define LM_HEAPEND  0x114
#define LM_SYSZONE  0x2a6
#define LM_APPLZONE 0x2aa
#define LM_ROMBASE  0x2ae
#define LM_SCRNBASE 0x824

#define MAX_MAP_ENTRIES 16
#define CHUNK_BLOCKS    32

extern char blob_start[];   // Where the copy of the blob is located in the perspective of boot.s, the bootloader

static uint8_t blk[512] __attribute__((aligned(4)));
static uint8_t hdr[512] __attribute__((aligned(4)));

static void fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));

static void fatal(const char *fmt, ...)
{
    va_list ap;

    cprintf("\numacboot: error: ");
    va_start(ap, fmt);
    console_vprintf(fmt, ap);
    va_end(ap);
    cprintf("\n");
    for (;;)
        ;
}

static uint32_t sum_longs(const uint8_t *p, uint32_t n)
{
    uint32_t sum = 0, i;

    for (i = 0; i < n; i += 4)
        sum += *(const uint32_t *) (p + i);
    return sum;
}

/* sum of the image as big-endian longs, the last one zero-padded */
static uint32_t image_sum(const uint8_t *p, uint32_t n)
{
    uint32_t sum = 0, i;

    for (i = 0; i + 4 <= n; i += 4)
        sum += *(const uint32_t *) (p + i);
    if (i < n) {
        uint32_t t = 0;
        int k;

        for (k = 0; i + k < n; k++)
            t |= (uint32_t) p[i + k] << (24 - 8 * k);
        sum += t;
    }
    return sum;
}

static void read_or_die(int id, uint32_t lba, void *buf, const char *what)
{
    int err = read_blocks(id, lba, 1, buf);

    if (err)
        fatal("can't read %s, block %u (SCSI error %x)", what, lba, err);
}

void umacboot(const struct rom_state *rs)
{
    int id = rs->d5 & 7;
    uint32_t memtop = LM32(LM_MEMTOP);
    uint32_t syszone = LM32(LM_SYSZONE);
    uint32_t i, mapcnt, boot_start = 0, boot_count = 0;
    int found = 0;
    int local;

    console_init();

    cprintf("uMacBoot - uClinux loader for the Macintosh Plus and SE\n");

    cprintf("ROM %04x  MemTop %08x  BufPtr %08x\n", LM16(LM32(LM_ROMBASE) + 8), memtop, LM32(0x10c));
    cprintf("ScrnBase %08x  SysZone %08x  ApplZone %08x\n", LM32(LM_SCRNBASE), syszone, LM32(LM_APPLZONE));
    cprintf("HeapEnd %08x  bkLim(SysZone) %08x\n", LM32(LM_HEAPEND), syszone < memtop ? LM32(syszone) : 0);
    cprintf("ROM sp %08x  a5 %08x  sr %04x\n", rs->sp, rs->a5, rs->sr);
    cprintf("d5 %08x  a0 %08x", rs->d5, rs->a0);
    if (rs->a0 && rs->a0 < memtop && !(rs->a0 & 1))
        cprintf(" [%04x]", LM16(rs->a0));
    cprintf("\nloader %08x  stack %08x  SCSI id %d\n", (uint32_t) umacboot, (uint32_t) &local, id);

    /* block 0: driver descriptor map */
    read_or_die(id, 0, blk, "the driver descriptor map");
    if (*(uint16_t *) blk != 0x4552)
        fatal("block 0 isn't a driver descriptor map (signature %04x)", *(uint16_t *) blk);
    cprintf("block 0: ER, %u blocks, driver %u+%u type %u\n", *(uint32_t *) (blk + 4), *(uint32_t *) (blk + 18),
            *(uint16_t *) (blk + 22), *(uint16_t *) (blk + 24));

    /* the partition map */
    read_or_die(id, 1, blk, "the partition map");
    if (*(uint16_t *) blk != 0x504d)
        fatal("block 1 isn't a partition map entry (signature %04x)", *(uint16_t *) blk);
    mapcnt = *(uint32_t *) (blk + 4);
    if (mapcnt < 1 || mapcnt > MAX_MAP_ENTRIES)
        fatal("bad partition map size (%u entries)", mapcnt);
    for (i = 1; i <= mapcnt; i++) {
        char *name = (char *) blk + 16, *type = (char *) blk + 48;

        if (i > 1)
            read_or_die(id, i, blk, "the partition map");
        if (*(uint16_t *) blk != 0x504d)
            fatal("map block %u has no signature (%04x)", i, *(uint16_t *) blk);
        blk[47] = 0;
        blk[79] = 0;
        cprintf("map %u: %s, %s, %u+%u\n", i, name, type, *(uint32_t *) (blk + 8), *(uint32_t *) (blk + 12));
        if (!found && !strcmp(name, "uClinux boot") && !strcmp(type, "Apple_HFS")) {
            found = 1;
            boot_start = *(uint32_t *) (blk + 8);
            boot_count = *(uint32_t *) (blk + 12);
        }
    }
    if (!found)
        fatal("no Apple_HFS partition named 'uClinux boot' in the partition map");
    cprintf("boot partition: blocks %u..%u\n", boot_start, boot_start + boot_count - 1);

    /* its header */
    read_or_die(id, boot_start, hdr, "the boot header");
    {
        struct umacboot_header *h = (struct umacboot_header *) hdr;

        if (h->magic != UMACBOOT_MAGIC_IMAGE)
            fatal("bad boot header magic (%08x)", h->magic);
        if (h->version != UMACBOOT_VERSION)
            fatal("unsupported boot header version (%u)", h->version);
        if (sum_longs(hdr, 32 + UMACBOOT_CMDLINE_MAX) != h->header_sum)
            fatal("boot header checksum mismatch (%08x, expected %08x)", sum_longs(hdr, 32 + UMACBOOT_CMDLINE_MAX),
                  h->header_sum);
        h->cmdline[UMACBOOT_CMDLINE_MAX - 1] = 0;
        cprintf("header: load %08x  entry %08x\n", h->load_addr, h->entry);
        cprintf("image %u bytes, %u in memory\n", h->file_size, h->mem_size);
        cprintf("command line: %s\n", h->cmdline);
    }

    {
        struct umacboot_header *h = (struct umacboot_header *) hdr;
        struct mem_plan mp;
        uint32_t nblocks = (h->file_size + 511) >> 9, done, rom_version = LM16(LM32(LM_ROMBASE) + 8);
        uint32_t heap_end = LM32(LM_HEAPEND), sys_lim = syszone < memtop ? LM32(syszone) : 0;
        int plan;

        if (h->load_addr < 0x1000 || h->mem_size < h->file_size || h->entry < h->load_addr
            || h->entry >= h->load_addr + h->mem_size || h->image_block < 1 || !h->file_size
            || h->image_block + nblocks > boot_count)
            fatal("bad boot header values (load %08x, entry %08x, %u/%u bytes)", h->load_addr, h->entry,
                  h->file_size, h->mem_size);

        plan = plan_memory((uint32_t) blob_start, h->file_size, h->load_addr, h->mem_size, heap_end, sys_lim, rs->sp, &mp);
        cprintf("kernel %08x-%08x, staging %08x-%08x\n", h->load_addr, h->load_addr + h->mem_size, mp.stage_lo,
                mp.stage_hi);
        if (plan == PLAN_NO_MEMORY)
            fatal("not enough memory: staging %08x, needs %08x (MemTop %08x, loader %08x)", mp.stage_lo, mp.min_lo,
                  memtop, (uint32_t) blob_start);
        if (plan == PLAN_ROM_STACK)
            fatal("the ROM stack (%08x) is in the staging area %08x-%08x", rs->sp, mp.stage_lo, mp.stage_hi);

        for (done = 0; done < nblocks;) {
            uint32_t n = nblocks - done;
            int err;

            if (n > CHUNK_BLOCKS)
                n = CHUNK_BLOCKS;
            err = read_blocks(id, boot_start + h->image_block + done, n, (void *) (mp.image_addr + (done << 9)));
            if (err)
                fatal("read error at block %u of the image (SCSI error %x)", done, err);
            done += n;
            cprintf("reading %5u/%5u blocks\r", done, nblocks);
        }
        cprintf("\n");
        {
            uint32_t sum = image_sum((const uint8_t *) mp.image_addr, h->file_size);

            if (sum != h->image_sum)
                fatal("image checksum mismatch (%08x, expected %08x)", sum, h->image_sum);
        }
        cprintf("image checksum ok\n");
        memcpy((void *) mp.stage_lo, h->cmdline, strlen(h->cmdline) + 1);
        cprintf("starting kernel at %08x\n", h->entry);
        handoff((void *) mp.image_addr, h->load_addr, h->file_size, h->mem_size, h->entry, (const char *) mp.stage_lo,
                rom_version << 16);
    }
}