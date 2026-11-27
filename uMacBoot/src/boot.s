* The actual bootloader For the Macintosh

    section text
    xdef begin

begin:
    bra   start
    dc.l    $554d4254 ; 'UMBT' Magic number

start:
    nop
    nop
    nop

