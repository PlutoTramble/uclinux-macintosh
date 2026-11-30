/* block reads through the ROM's SCSI Manager, the way SCSIBoot.a's SRead does it:
 * _SCSIGet, _SCSISelect, _SCSICmd (READ(6)), _SCSIRead (polled, TIB: scInc address length, scStop), _SCSIComplete.
 * a check condition or busy status is retried once. */
#include "../include/umacboot.h"

#define SC_PHASE_ERR        5       /* scPhaseErr */
#define SC_COMPL_PHASE_ERR  10      /* scComplPhaseErr: the manager had to skip data to reach the status phase, ignored by the ROM too */
#define SC_INC              1
#define SC_STOP             7
#define ONE_SEC_TICKS       60

struct tib {
    uint16_t op_inc;
    uint32_t addr;
    uint32_t len;
    uint16_t op_stop;
} __attribute__((packed, aligned(2)));

static struct tib tib __attribute__((aligned(4)));
static uint8_t cdb[6] __attribute__((aligned(4)));
static short status_word __attribute__((aligned(4)));
static short message_word __attribute__((aligned(4)));

/* returns 0, a SCSI Manager error (1..255) or 0x100 | the SCSI status byte */
int read_blocks(int id, uint32_t lba, int count, void *buf)
{
    int retried = 0;

    for (;;) {
        short err, status;

        cdb[0] = 8;                         /* READ(6) */
        cdb[1] = (lba >> 16) & 0x1f;
        cdb[2] = (lba >> 8) & 0xff;
        cdb[3] = lba & 0xff;
        cdb[4] = count;                     /* 1..255 */
        cdb[5] = 0;

        err = scsi_get();
        if (err)
            return err;
        err = scsi_select(id);
        if (err)
            return err;
        err = scsi_cmd(cdb, 6);
        if (!err) {
            tib.op_inc = SC_INC;
            tib.addr = (uint32_t) buf;
            tib.len = (uint32_t) count * 512;
            tib.op_stop = SC_STOP;
            err = scsi_read(&tib);
        }
        status_word = 0;
        message_word = 0;
        {
            short c = scsi_complete(&status_word, &message_word, ONE_SEC_TICKS);
            if (err == 0) {
                err = c;
                if (err != SC_COMPL_PHASE_ERR)
                    return err;
            } else if (err != SC_PHASE_ERR)
                return err;
        }
        status = status_word;
        if (status == 0)
            return 0;
        if ((status == 2 || status == 8) && !retried) {
            retried = 1;
            continue;
        }
        return 0x100 | (status & 0xff);
    }
}
