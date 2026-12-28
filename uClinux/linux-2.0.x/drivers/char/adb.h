/*
* adb_macse.h: minimal ADB definitions for the Mac SE's VIA based ADB driver (adb_macse.c)
 *
 * Trimmed down from include/linux/adb.h of the Linux kernel (GPLv2)
 */

#ifndef __ADB_H
#define __ADB_H

/* ADB commands */
#define ADB_BUSRESET		0
#define ADB_FLUSH(id)		(0x01 | ((id) << 4))
#define ADB_WRITEREG(id, reg)	(0x08 | (reg) | ((id) << 4))
#define ADB_READREG(id, reg)	(0x0C | (reg) | ((id) << 4))

/* ADB packet type, first byte of adb_request.data */
#define ADB_PACKET		0

struct adb_request {
    unsigned char data[16];
    int nbytes;
    unsigned char reply[16];
    int reply_len;
    unsigned char reply_expected;
    unsigned char sent;
    unsigned char complete;
    void (*done)(struct adb_request *);
    struct adb_request *next;
};

/* adb_macse.c */
int mac_adb_init(void);          /* start the ADB bus and the keyboard polling */
void mac_adb_interrupt(void);    /* VIA shift register interrupt */
void mac_adb_vbl(void);          /* vblank tick: passive watchdog */

/* keyb_mac.c: receives a keyboard Talk R0 reply: buf[0] is the command byte, buf[1..len-1] the device data */
void mac_adb_keyb_input(const unsigned char *buf, int len);
void mac_adb_keyb_reset(void);   /* releases the keys held down, called after a bus recovery */

#endif /* __ADB_H */
