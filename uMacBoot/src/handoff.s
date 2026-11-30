* void handoff(void *src, uint32_t load, uint32_t file_size, uint32_t mem_size, uint32_t entry,
*              const char *cmdline, uint32_t machine_info)   never returns
*
* the last thing the loader does: no interrupts, copy the kernel image from the staging area down to its load address
* (forward: the source is above the destination and they don't overlap), clear the bss up to mem_size, then call the
* kernel entry the way crt0_ram.S expects it: _start(width, height, cmdline, machine_info), with a stack that is
* above the kernel (the kernel moves it to the end of RAM by itself). the loader's own code and stack are above the
* staging area, so nothing here is overwritten while it runs.

    section .text
    xdef handoff

handoff:
    move.w  #$2700,sr
    move.l  4(sp),a0                ; src
    move.l  8(sp),a1                ; load
    move.l  12(sp),d0               ; file_size
    move.l  16(sp),d1               ; mem_size
    move.l  20(sp),a2               ; entry
    move.l  24(sp),d2               ; cmdline
    move.l  28(sp),d3               ; machine_info

    addq.l  #3,d0
    and.l   #-4,d0                  ; file_size rounded up to a long
    addq.l  #3,d1
    and.l   #-4,d1                  ; mem_size rounded up to a long
    sub.l   d0,d1                   ; d1 = bytes of bss
    lsr.l   #2,d0                   ; d0 = longs to copy
    beq     .clear_bss
.copy:
    move.l  (a0)+,(a1)+
    subq.l  #1,d0
    bne     .copy
.clear_bss:
    lsr.l   #2,d1                   ; d1 = longs of bss, a1 is at the end of the image
    beq     .enter_kernel
    moveq   #0,d0
.zero:
    move.l  d0,(a1)+
    subq.l  #1,d1
    bne     .zero
.enter_kernel:
    move.l  d3,-(sp)                ; machine_info
    move.l  d2,-(sp)                ; cmdline
    move.l  #342,-(sp)              ; height
    move.l  #512,-(sp)              ; width
    jsr     (a2)
.halt:
    bra.s   .halt
