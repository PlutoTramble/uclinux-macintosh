.global _start
.global _boot_stack
.global boot_entry        
.global command_line_from_bootloader
.global machine_info_from_bootloader
.global mac_memtop
.global mac_rombase

    .text

.equ MemTop, 0x0108             /* Mac low memory global: address of the end of RAM */
.equ ROMBase, 0x02ae            /* Mac low memory global: address of the start of the ROM */
.equ VideoSoundArea, 0xe000     /* screen + sound buffers at the end of RAM. See def of memory_end in uClinux/linux-2.0.x/arch/m68knommu/kernel/setup.c */

_start:
    /* interrupts should already be disabled and bss should be cleared by the bootloader */

    movew #0x2700, %sr
    movel 12(%sp), command_line_from_bootloader
    movel 16(%sp), machine_info_from_bootloader /* ROM version (31:16), FPU (15:8) and CPU (7:0) */

    /* 0x0-0x3ff is the kernel's vector table once trap_init() has run, so the Mac low memory globals have to be saved
       here, before anything overwrites them. Nothing after _start may read MemTop or ROMBase directly */
    movel (MemTop), mac_memtop
    movel (ROMBase), mac_rombase

    /* Move the stack below the video and sound buffers as it is not yet set at the end of RAM */
    movel mac_memtop, %d0
    subl #VideoSoundArea + 4, %d0
    movel %d0, %sp

    jsr start_kernel

_exit:
    bra _exit
    .data
    .align 4
command_line_from_bootloader:
    .long 0
machine_info_from_bootloader:
    .long 0
mac_memtop:
    .long 0
mac_rombase:
    .long 0
