/* mkreloc: builds umacboot.bin from the same code linked at 0 and at 0x100000.
 *
 *   mkreloc -e <elf linked at 0> -a <bin linked at 0> -b <bin linked at 0x100000> -o <umacboot.bin>
 *
 * every long that differs by exactly 0x100000 is an absolute address: its offset goes into the relocation table that the
 * entry stub applies at run time. any other difference fails (a byte that depends on the link address in some other way
 * can't be relocated). the output is checked: the table is applied to the first image at 0x100000 and the result has to
 * be the second image. the entry stub (everything before the symbol stub_end) must have no relocation: it runs before
 * the table is applied.
 *
 * the output follows the blob layout in include/umacboot.h: header (raw_size, bss_size, reloc_off, reloc_count filled in),
 * code and data padded to a multiple of 4, then the relocation offsets as big-endian longs. */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

#include "../include/umacboot.h"

#define DELTA 0x100000
#define MAX_BLOB (UMACBOOT_LOADER_MAX * UMACBOOT_BLOCK_SIZE)

static void die(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));

static void die(const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "mkreloc: error: ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(1);
}

static uint32_t get16(const uint8_t *p) { return (p[0] << 8) | p[1]; }
static uint32_t get32(const uint8_t *p) { return ((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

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
    buf = malloc(n + 4);
    if (!buf || fread(buf, 1, n, f) != (size_t) n)
        die("can't read %s", path);
    fclose(f);
    *size = n;
    return buf;
}

/* value of a symbol of a 32-bit big-endian ELF file */
static uint32_t elf_symbol(const uint8_t *elf, size_t size, const char *name)
{
    uint32_t shoff, shentsize, shnum, i;

    if (size < 52 || memcmp(elf, "\177ELF", 4) || elf[4] != 1 || elf[5] != 2)
        die("the ELF file isn't 32-bit big endian");
    shoff = get32(elf + 32);
    shentsize = get16(elf + 46);
    shnum = get16(elf + 48);
    for (i = 0; i < shnum; i++) {
        const uint8_t *sh = elf + shoff + i * shentsize;
        if (get32(sh + 4) == 2) { /* SHT_SYMTAB */
            const uint8_t *strsh = elf + shoff + get32(sh + 24) * shentsize;
            const uint8_t *syms = elf + get32(sh + 16), *strtab = elf + get32(strsh + 16);
            uint32_t n = get32(sh + 20) / 16, s;
            for (s = 0; s < n; s++)
                if (!strcmp((const char *) strtab + get32(syms + s * 16), name))
                    return get32(syms + s * 16 + 4);
        }
    }
    die("symbol %s not found in the ELF file", name);
}

int main(int argc, char **argv)
{
    const char *elf_path = NULL, *a_path = NULL, *b_path = NULL, *out_path = NULL;
    uint8_t *elf, *a, *b, *out, *check, *taken;
    size_t elf_size, a_size, b_size, n, i, count = 0, total;
    uint32_t *relocs, bss_start, bss_end, stub_end;
    FILE *f;
    int opt;

    while ((opt = getopt(argc, argv, "e:a:b:o:")) != -1) {
        switch (opt) {
        case 'e': elf_path = optarg; break;
        case 'a': a_path = optarg; break;
        case 'b': b_path = optarg; break;
        case 'o': out_path = optarg; break;
        default:
            fprintf(stderr, "usage: mkreloc -e <elf at 0> -a <bin at 0> -b <bin at 0x100000> -o <umacboot.bin>\n");
            return 2;
        }
    }
    if (!elf_path || !a_path || !b_path || !out_path)
        die("missing arguments");

    elf = read_file(elf_path, &elf_size);
    a = read_file(a_path, &a_size);
    b = read_file(b_path, &b_size);
    if (a_size != b_size)
        die("the two links have different sizes (%zu and %zu bytes)", a_size, b_size);
    if (a_size < 24 || a[0] != 0x60 || a[1] != 0x00 || get32(a + 4) != UMACBOOT_BLOB_MAGIC)
        die("the image doesn't start with the blob header ('bra.w start' and 'UMLB'): boot.o must be linked first");

    bss_start = elf_symbol(elf, elf_size, "__bss_start");
    bss_end = elf_symbol(elf, elf_size, "__bss_end");
    stub_end = elf_symbol(elf, elf_size, "stub_end");

    n = (a_size + 3) & ~3;
    memset(a + a_size, 0, n - a_size);
    memset(b + b_size, 0, n - b_size);
    if (bss_start != n)
        die("bss starts at 0x%x but the code and data end at 0x%zx", bss_start, n);

    relocs = malloc((n / 2 + 1) * sizeof(*relocs));
    taken = calloc(n, 1);
    for (i = 0; i < n; i++) {
        size_t p;
        uint32_t va, vb;

        if (a[i] == b[i] || taken[i])
            continue;
        /* the long's second byte always changes, its first only on a carry: it starts at the even one of i and i - 1 */
        p = i & 1 ? i - 1 : i;
        if (p + 4 > n)
            die("byte 0x%zx differs, but it can't be part of a long", i);
        va = get32(a + p);
        vb = get32(b + p);
        if (vb - va != DELTA)
            die("the long at 0x%zx differs by 0x%x between the links (0x%08x and 0x%08x), not by 0x%x", p, vb - va, va,
                vb, DELTA);
        if (taken[p] || taken[p + 1] || taken[p + 2] || taken[p + 3])
            die("relocations at 0x%zx overlap", p);
        if (p < stub_end)
            die("the entry stub has an absolute address at 0x%zx (stub_end is 0x%x): it must be position independent", p,
                stub_end);
        memset(taken + p, 1, 4);
        relocs[count++] = p;
    }

    /* round trip: the table applied to the first image at 0x100000 has to give the second image */
    check = malloc(n);
    memcpy(check, a, n);
    for (i = 0; i < count; i++)
        put32(check + relocs[i], get32(check + relocs[i]) + DELTA);
    if (memcmp(check, b, n))
        die("round trip failed: the table applied to the first link isn't the second link");

    total = n + count * 4;
    if (total > MAX_BLOB)
        die("umacboot.bin would be %zu bytes, the maximum is %d (%d KB)", total, MAX_BLOB, MAX_BLOB / 1024);

    out = calloc(total, 1);
    memcpy(out, a, n);
    put32(out + 8, n);                          /* raw_size */
    put32(out + 12, bss_end - bss_start);       /* bss_size */
    put32(out + 16, n);                         /* reloc_off */
    put32(out + 20, count);                     /* reloc_count */
    for (i = 0; i < count; i++)
        put32(out + n + i * 4, relocs[i]);

    f = fopen(out_path, "wb");
    if (!f || fwrite(out, 1, total, f) != total || fclose(f))
        die("can't write %s: %s", out_path, strerror(errno));
    printf("mkreloc: %s: %zu bytes (code+data %zu, bss %u, stub %u, %zu relocations), round trip ok\n", out_path, total,
           n, bss_end - bss_start, stub_end, count);
    return 0;
}
