* The actual bootloader For the Macintosh

    section .text
    xdef entry
    xdef blob_start
    xdef stub_end
    xref umacboot

LM_KEYMAP   equ     $174
LM_MEMTOP   equ     $108    ; Points a pointer that points the end of physical RAM
LM_BUFPTR   equ     $10c    ; Point to the end of usable memory in Macintosh environment
LM_SCRNBASE equ     $824    ; Screen/frame buffer (ScrnBase) (below screen and sound buffer is ScrnBase - 0x800)

entry:
blob_start:
    bra.w   start
    dc.l $554d4c42  ; 'UMLB' Magic number
blob_raw_size:
    dc.l 0
blob_bss_size:
    dc.l 0
blob_reloc_off:
    dc.l 0
blob_reloc_count:
    dc.l 0

start:
    * Option (byte 7 of KeyMap, bit 2) held: return to the ROM so another device can boot
    btst #2,LM_KEYMAP+7
    beq .go
    rts
.go:
    moveq #0,d0
    move.w sr,d0
    move.l sp,a1
    move.l d0,-(sp)
    move.l a5,-(sp)
    move.l a1,-(sp)
    move.l a0,-(sp)
    move.l d5,-(sp)
    move.l sp,a4            ; a4 = pointer to top of saved frame

    lea blob_start(pc),a2   ; a2 = where the ROM put us (offset 0, source of the copy)

    * We don't want to go into the sound/frame buffers
    move.l LM_BUFPTR,d1
    move.l LM_SCRNBASE,d2
    sub.l #$800,d2
    cmp.l d2,d1
    bls .rom_stack_above_MemTop
    move.l d2,d1

.rom_stack_above_MemTop:
    move.l LM_MEMTOP,d0
    lsr.l #1,d0
    move.l a1,d3
    cmp.l d0,d3
    bls .region
    cmp.l d1,d3
    bcc .region
    move.l d3,d1
    sub.l #$2000,d1          ; Stay 8 KB below

.region:
    * region = blob (raw_size) + bss + 16 KB stack, at an address that's a multiple of 256
    move.l blob_raw_size(pc),d4
    move.l blob_bss_size(pc),d0
    add.l d0,d4             ; d4 = blob_bss_size + blob_raw_size
    add.l #$4000,d4         ; d4 += 16 KB
    sub.l d4,d1             ; d1 = top - region size
    and.l #-256,d1
    move.l d1,d3            ; d3 = base = relocation delta
    move.l d1,a3            ; a3 = base
    add.l d3,d4             ; d4 = end of the region = initial sp

    * copy raw_size bytes (a multiple of 4)
    move.l blob_raw_size(pc),d0
    lsr.l #2,d0
    subq.l #1,d0
    move.l a2,a0
    move.l a3,a1
.loop:
    move.l (a0)+,(a1)+
    dbra d0,.loop

    * relocate the copy: add base to the long at every offset in the table
    move.l blob_reloc_off(pc),d0
    move.l a2,a0
    add.l d0,a0
    move.l blob_reloc_count(pc),d1 ; d1 = number of pointers that need patching
    beq .clear_bss
    subq.l #1,d1
.patch_loop:
    move.l (a0)+,d0
    move.l a3,a1
    add.l d0,a1
    add.l d3,(a1)
    dbra d1,.patch_loop

.clear_bss:
    * clear bss (starts right behind raw_size)
    move.l blob_raw_size(pc),d0
    move.l a3,a0
    add.l d0,a0
    move.l blob_bss_size(pc),d0 ; Convert .bss Byte size to long
    addq.l #3,d0
    lsr.l #2,d0
    beq .addr_of_umacboot
    subq.l #1,d0
    moveq #0,d1
.fill_zero:
    move.l d1,(a0)+
    dbra d0,.fill_zero

.addr_of_umacboot:
    lea umacboot(pc),a0
    sub.l a2,a0             ; umacboot addr - where we are
    add.l a3,a0             ; a0 = addr of umacbot = base (umacboot addr - where we are)

    * new stack: a copy of rom_state, then a pointer to it
    move.l d4,sp
    move.l 16(a4),-(sp)
    move.l 12(a4),-(sp)
    move.l 8(a4),-(sp)
    move.l 4(a4),-(sp)
    move.l (a4),-(sp)
    move.l sp,d0
    move.l d0,-(sp)
    jsr (a0)
.halt:
    bra.s   .halt
stub_end:
