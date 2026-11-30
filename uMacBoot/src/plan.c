/* the memory plan of the loader. pure C, no hardware.
 *
 * the loader is relocated to [base, base + its size + 16 KB stack). below it:
 *   stage_hi  = base - 4 KB
 *   stage_lo  = stage_hi - 512 - the image rounded up to blocks, rounded down to 4 KB
 *   [stage_lo, stage_lo + 512)   the command line (the kernel copies it very early, in config_BSP)
 *   [stage_lo + 512, ...)        the kernel image as read from the disk
 * the hand-off copies the image down to load_addr (forward, the source is above the destination), so the staging area has
 * to stay clear of the kernel's final range [load_addr, load_addr + mem_size), of the system heap (which holds the ROM's
 * data until the hand-off) and of the ROM's stack. 16 KB of margin on top of the highest of the first two. */
#include "../include/umacboot.h"

#define MARGIN 0x4000

int plan_memory(uint32_t base, uint32_t file_size, uint32_t load_addr, uint32_t mem_size, uint32_t heap_end,
                uint32_t sys_lim, uint32_t rom_sp, struct mem_plan *p)
{
    uint32_t image_bytes = (file_size + 511) & ~511u;
    uint32_t min_lo = load_addr + mem_size;

    if (heap_end > min_lo)
        min_lo = heap_end;
    if (sys_lim > min_lo)
        min_lo = sys_lim;
    min_lo += MARGIN;

    p->stage_hi = base - 0x1000;
    p->min_lo = min_lo;
    if (p->stage_hi < image_bytes + 512) {
        p->stage_lo = 0;
        return PLAN_NO_MEMORY;
    }
    p->stage_lo = (p->stage_hi - image_bytes - 512) & ~0xfffu;
    p->image_addr = p->stage_lo + 512;
    if (p->stage_lo < min_lo)
        return PLAN_NO_MEMORY;
    if (rom_sp >= p->stage_lo && rom_sp < p->stage_hi)
        return PLAN_ROM_STACK;
    return PLAN_OK;
}
