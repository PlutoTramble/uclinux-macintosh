/* umacdisk: writes the Macintosh disk layout (see umacboot/README.md) into a disk image.
 *
 *   umacdisk -l <umacboot.bin> -k <kernel ELF> -c <cmdline file> -o <image>
 *
 * only blocks 0..UMACBOOT_BOOT_START+UMACBOOT_BOOT_BLOCKS-1 are written, so running it again on the same image is safe.
 * the layout follows what the ROM's SCSIBoot.a accepts: a driver descriptor map with one driver (type 1), an
 * Apple_Driver entry named 'Macintosh...' at the driver's block with the ROM checksum, and an Apple_HFS entry. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "../include/umacboot.h"

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));

#include <stdarg.h>
static void die(const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "umacdisk: error: ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(1);
}

static void put16(uint8_t *p, uint32_t v) { p[0] = v >> 8; p[1] = v; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static uint32_t get16(const uint8_t *p) { return (p[0] << 8) | p[1]; }
static uint32_t get32(const uint8_t *p) { return ((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

/* SCSIBoot.a DoCksum: add each byte, rotate the word left by 1, 0 becomes 0xffff */
uint16_t rom_driver_checksum(const uint8_t *p, uint32_t n)
{
    uint16_t sum = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        sum = (uint16_t) (sum + p[i]);
        sum = (uint16_t) ((sum << 1) | (sum >> 15));
    }
    return sum == 0 ? 0xffff : sum;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long n;
    if (!f)
        die("can't open %s: %s", path, strerror(errno));
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc(n ? n : 1);
    if (!buf || fread(buf, 1, n, f) != (size_t) n)
        die("can't read %s", path);
    fclose(f);
    *size = n;
    return buf;
}

static uint32_t sum_longs(const uint8_t *p, size_t n)
{
    uint32_t sum = 0;
    size_t i;
    for (i = 0; i < n; i += 4) {
        uint8_t t[4] = { 0, 0, 0, 0 };
        memcpy(t, p + i, n - i < 4 ? n - i : 4);
        sum += get32(t);
    }
    return sum;
}

/* flattens the PT_LOAD segments of a big-endian m68k ELF executable into one image that starts at the lowest p_vaddr */
static uint8_t *flatten_elf(const uint8_t *elf, size_t elf_size, uint32_t *load_addr, uint32_t *entry,
                            uint32_t *file_size, uint32_t *mem_size)
{
    uint32_t phoff, phnum, phentsize, i;
    uint32_t lo = 0xffffffff, file_hi = 0, mem_hi = 0;
    uint8_t *image;

    if (elf_size < 52 || memcmp(elf, "\177ELF", 4))
        die("the kernel isn't an ELF file");
    if (elf[4] != 1)
        die("the kernel isn't a 32-bit ELF file");
    if (elf[5] != 2)
        die("the kernel isn't big endian");
    if (get16(elf + 18) != 4)
        die("the kernel isn't an m68k ELF file (e_machine %u)", (unsigned) get16(elf + 18));
    if (get16(elf + 16) != 2)
        die("the kernel isn't an ELF executable (e_type %u)", (unsigned) get16(elf + 16));

    *entry = get32(elf + 24);
    phoff = get32(elf + 28);
    phentsize = get16(elf + 42);
    phnum = get16(elf + 44);
    if (!phnum || phentsize < 32 || phoff + (size_t) phnum * phentsize > elf_size)
        die("bad ELF program header table");

    for (i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + i * phentsize;
        uint32_t off, vaddr, filesz, memsz;
        if (get32(ph) != 1) /* PT_LOAD */
            continue;
        off = get32(ph + 4);
        vaddr = get32(ph + 8);
        filesz = get32(ph + 16);
        memsz = get32(ph + 20);
        if ((size_t) off + filesz > elf_size)
            die("ELF segment %u is beyond the end of the file", (unsigned) i);
        if (vaddr < lo)
            lo = vaddr;
        if (vaddr + filesz > file_hi)
            file_hi = vaddr + filesz;
        if (vaddr + memsz > mem_hi)
            mem_hi = vaddr + memsz;
    }
    if (lo == 0xffffffff || file_hi <= lo)
        die("the kernel has no PT_LOAD segment");

    *load_addr = lo;
    *file_size = file_hi - lo;
    *mem_size = mem_hi - lo;
    image = calloc(*file_size + 4, 1);
    if (!image)
        die("out of memory");
    for (i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + i * phentsize;
        if (get32(ph) != 1)
            continue;
        memcpy(image + (get32(ph + 8) - lo), elf + get32(ph + 4), get32(ph + 16));
    }
    return image;
}

static void write_block(FILE *f, uint32_t block, const void *data, size_t n)
{
    if (fseek(f, (long) block * UMACBOOT_BLOCK_SIZE, SEEK_SET) || fwrite(data, 1, n, f) != n)
        die("write error at block %u: %s", (unsigned) block, strerror(errno));
}

static void map_entry(uint8_t *b, uint32_t start, uint32_t count, const char *name, const char *type)
{
    memset(b, 0, UMACBOOT_BLOCK_SIZE);
    put16(b, 0x504d);                           /* pmSig 'PM' */
    put32(b + 4, UMACBOOT_MAP_BLOCKS);            /* pmMapBlkCnt */
    put32(b + 8, start);                        /* pmPyPartStart */
    put32(b + 12, count);                       /* pmPartBlkCnt */
    strncpy((char *) b + 16, name, 32);         /* pmPartName */
    strncpy((char *) b + 48, type, 32);         /* pmParType */
    put32(b + 80, 0);                           /* pmLgDataStart */
    put32(b + 84, count);                       /* pmDataCnt */
    put32(b + 88, 0x33);                        /* pmPartStatus: valid, allocated (not bootable by Mac OS) */
}

static void usage(void)
{
    fprintf(stderr, "usage: umacdisk -l <umacboot.bin> -k <kernel ELF> -c <cmdline file> -o <image>\n");
    exit(2);
}

int main(int argc, char **argv)
{
    const char *loader_path = NULL, *kernel_path = NULL, *cmdline_path = NULL, *image_path = NULL;
    uint8_t *loader, *elf, *image, *cmdline, *loader_padded;
    size_t loader_size, elf_size, cmdline_size;
    uint32_t loader_blocks, load_addr, entry, file_size, mem_size, image_blocks, total_blocks;
    uint8_t blk[UMACBOOT_BLOCK_SIZE], hdr[UMACBOOT_BLOCK_SIZE];
    struct stat st;
    FILE *f;
    int opt;

    while ((opt = getopt(argc, argv, "l:k:c:o:")) != -1) {
        switch (opt) {
        case 'l': loader_path = optarg; break;
        case 'k': kernel_path = optarg; break;
        case 'c': cmdline_path = optarg; break;
        case 'o': image_path = optarg; break;
        default: usage();
        }
    }
    if (!loader_path || !kernel_path || !cmdline_path || !image_path)
        usage();

    loader = read_file(loader_path, &loader_size);
    if (loader_size == 0)
        die("%s is empty", loader_path);
    loader_blocks = (loader_size + UMACBOOT_BLOCK_SIZE - 1) / UMACBOOT_BLOCK_SIZE;
    if (loader_blocks > UMACBOOT_LOADER_MAX)
        die("the loader is %zu bytes (%u blocks), the maximum is %u blocks (%u KB)", loader_size,
            (unsigned) loader_blocks, UMACBOOT_LOADER_MAX, UMACBOOT_LOADER_MAX * UMACBOOT_BLOCK_SIZE / 1024);
    loader_padded = calloc(loader_blocks, UMACBOOT_BLOCK_SIZE);
    memcpy(loader_padded, loader, loader_size);

    cmdline = read_file(cmdline_path, &cmdline_size);
    while (cmdline_size && (cmdline[cmdline_size - 1] == '\n' || cmdline[cmdline_size - 1] == '\r'))
        cmdline_size--;
    if (cmdline_size >= UMACBOOT_CMDLINE_MAX)
        die("the command line is %zu bytes, the maximum is %d", cmdline_size, UMACBOOT_CMDLINE_MAX - 1);

    elf = read_file(kernel_path, &elf_size);
    image = flatten_elf(elf, elf_size, &load_addr, &entry, &file_size, &mem_size);
    image_blocks = (file_size + UMACBOOT_BLOCK_SIZE - 1) / UMACBOOT_BLOCK_SIZE;
    if (1 + image_blocks > UMACBOOT_BOOT_BLOCKS)
        die("the kernel image is %u bytes, the boot partition holds %u", (unsigned) file_size,
            (UMACBOOT_BOOT_BLOCKS - 1) * UMACBOOT_BLOCK_SIZE);

    /* the image file: it's created if it doesn't exist, and extended if it's too small */
    f = fopen(image_path, "r+b");
    if (!f)
        f = fopen(image_path, "w+b");
    if (!f)
        die("can't open %s: %s", image_path, strerror(errno));
    if (fstat(fileno(f), &st))
        die("can't stat %s", image_path);
    if (st.st_size < (off_t) (UMACBOOT_ROOT_START + 2048) * UMACBOOT_BLOCK_SIZE && ftruncate(fileno(f), (off_t) 32 * 1024 * 1024))
        die("can't extend %s to 32 MB: %s", image_path, strerror(errno));
    fstat(fileno(f), &st);
    total_blocks = st.st_size / UMACBOOT_BLOCK_SIZE;
    if (total_blocks <= UMACBOOT_ROOT_START + 1024)
        die("%s is too small (%u blocks)", image_path, (unsigned) total_blocks);

    /* clear the area we own, then write everything */
    memset(blk, 0, UMACBOOT_BLOCK_SIZE);
    {
        uint32_t b;
        for (b = 0; b < UMACBOOT_BOOT_START + UMACBOOT_BOOT_BLOCKS; b++)
            write_block(f, b, blk, UMACBOOT_BLOCK_SIZE);
    }

    /* block 0: driver descriptor map. the ROM looks for the driver of type 1 (Mac OS) and loads ddSize blocks from ddBlock */
    memset(blk, 0, UMACBOOT_BLOCK_SIZE);
    put16(blk + 0, 0x4552);                     /* sbSig 'ER' */
    put16(blk + 2, UMACBOOT_BLOCK_SIZE);                         /* sbBlkSize */
    put32(blk + 4, total_blocks);               /* sbBlkCount */
    put16(blk + 16, 1);                         /* sbDrvrCount */
    put32(blk + 18, UMACBOOT_LOADER_BLOCK);       /* ddBlock */
    put16(blk + 22, loader_blocks);             /* ddSize (blocks) */
    put16(blk + 24, 1);                         /* ddType: Mac OS */
    write_block(f, 0, blk, UMACBOOT_BLOCK_SIZE);

    /* block 1: the driver, with the checksum the ROM verifies (SCSIBoot.a DoNewPartition) */
    map_entry(blk, UMACBOOT_LOADER_BLOCK, loader_blocks, "Macintosh", "Apple_Driver");
    put32(blk + 96, loader_blocks * UMACBOOT_BLOCK_SIZE);        /* pmBootSize: checksummed bytes, at most what the ROM loads */
    put32(blk + 116, rom_driver_checksum(loader_padded, loader_blocks * UMACBOOT_BLOCK_SIZE)); /* pmBootChecksum */
    strcpy((char *) blk + 120, "68000");        /* pmProcessor */
    write_block(f, 1, blk, UMACBOOT_BLOCK_SIZE);

    /* block 2: Apple_HFS, which the ROM requires before it calls the driver. it's a raw boot partition here */
    map_entry(blk, UMACBOOT_BOOT_START, UMACBOOT_BOOT_BLOCKS, "uClinux boot", "Apple_HFS");
    write_block(f, 2, blk, UMACBOOT_BLOCK_SIZE);

    /* block 3: root (Linux sda3) */
    map_entry(blk, UMACBOOT_ROOT_START, total_blocks - UMACBOOT_ROOT_START, "root", "Apple_UNIX_SVR2");
    write_block(f, 3, blk, UMACBOOT_BLOCK_SIZE);

    write_block(f, UMACBOOT_LOADER_BLOCK, loader_padded, loader_blocks * UMACBOOT_BLOCK_SIZE);

    memset(hdr, 0, UMACBOOT_BLOCK_SIZE);
    put32(hdr + 0, UMACBOOT_MAGIC_IMAGE);
    put32(hdr + 4, UMACBOOT_VERSION);
    put32(hdr + 8, load_addr);
    put32(hdr + 12, entry);
    put32(hdr + 16, file_size);
    put32(hdr + 20, mem_size);
    put32(hdr + 24, 1);                         /* image_block */
    put32(hdr + 28, sum_longs(image, file_size));
    memcpy(hdr + 32, cmdline, cmdline_size);
    put32(hdr + 32 + UMACBOOT_CMDLINE_MAX, sum_longs(hdr, 32 + UMACBOOT_CMDLINE_MAX));
    write_block(f, UMACBOOT_BOOT_START, hdr, UMACBOOT_BLOCK_SIZE);
    write_block(f, UMACBOOT_BOOT_START + 1, image, file_size);

    if (fclose(f))
        die("can't close %s: %s", image_path, strerror(errno));

    printf("umacdisk: %s: %u blocks, root at %u, loader %zu bytes (%u blocks) at %u, kernel %u bytes at 0x%x (entry 0x%x, %u bytes in memory)\n",
           image_path, (unsigned) total_blocks, UMACBOOT_ROOT_START, loader_size, (unsigned) loader_blocks,
           UMACBOOT_LOADER_BLOCK, (unsigned) file_size, (unsigned) load_addr, (unsigned) entry, (unsigned) mem_size);
    return 0;
}
