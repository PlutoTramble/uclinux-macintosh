* Pascal-convention wrappers around _SCSIDispatch ($A815), callable from C. the calling sequence is the one the ROM
* uses to read the driver in SCSIBoot.a (SRead): result word, parameters left to right, selector last.
* each returns the SCSI Manager result (0 = ok) sign-extended in d0

    section .text
    xdef scsi_get
    xdef scsi_select
    xdef scsi_cmd
    xdef scsi_complete
    xdef scsi_read

* short scsi_get(void)
scsi_get:
    subq.l  #2,sp
    move.w  #1,-(sp)
    dc.w    $a815
    move.w  (sp)+,d0
    ext.l   d0
    rts

* short scsi_select(short id)
scsi_select:
    subq.l  #2,sp
    move.w  8(sp),-(sp)             ; id (low word of the long that C pushed)
    move.w  #2,-(sp)
    dc.w    $a815
    move.w  (sp)+,d0
    ext.l   d0
    rts

* short scsi_cmd(const void *cdb, short len)
scsi_cmd:
    subq.l  #2,sp
    move.l  6(sp),-(sp)             ; cdb
    move.w  16(sp),-(sp)            ; len
    move.w  #3,-(sp)
    dc.w    $a815
    move.w  (sp)+,d0
    ext.l   d0
    rts

* short scsi_complete(short *stat, short *msg, long ticks)
scsi_complete:
    subq.l  #2,sp
    move.l  6(sp),-(sp)             ; stat
    move.l  14(sp),-(sp)            ; msg
    move.l  22(sp),-(sp)            ; ticks
    move.w  #4,-(sp)
    dc.w    $a815
    move.w  (sp)+,d0
    ext.l   d0
    rts

* short scsi_read(const void *tib)
scsi_read:
    subq.l  #2,sp
    move.l  6(sp),-(sp)             ; tib
    move.w  #5,-(sp)
    dc.w    $a815
    move.w  (sp)+,d0
    ext.l   d0
    rts
