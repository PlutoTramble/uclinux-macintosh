
ENTRY(entry)

SECTIONS
{
    .text : {
        *boot.o(.text)
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    }
    .data : {
        *(.data)
        . = ALIGN(4);
    }
    .bss : {
        __bss_start = .;
        *(.bss)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    }
}
