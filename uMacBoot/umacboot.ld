
ENTRY(begin)

SECTIONS
{
    .text : {
        *boot.o(.text)      /* Guarantees 'begin' and magic header are at offset 0 */
        *(.text*)
    }
}
