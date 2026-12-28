// SPDX-License-Identifier: GPL-2.0
/*
 * Device driver for the via ADB on (many) Mac II-class machines
 *
 * Based on the original ADB keyboard handler Copyright (c) 1997 Alan Cox
 * Also derived from code Copyright (C) 1996 Paul Mackerras.
 *
 * With various updates provided over the years by Michael Schmitz,
 * Guideo Koerber and others.
 *
 * Rewrite for Unified ADB by Joshua M. Thompson (funaho@jurai.org)
 *
 * 1999-08-02 (jmt) - Initial rewrite for Unified ADB.
 * 2000-03-29 Tony Mantler <tonym@mac.linux-m68k.org>
 *            - Big overhaul, should actually work now.
 * 2006-12-31 Finn Thain - Another overhaul.
 *
 * Suggested reading:
 *   Inside Macintosh, ch. 5 ADB Manager
 *   Guide to the Macinstosh Family Hardware, ch. 8 Apple Desktop Bus
 *   Rockwell R6522 VIA datasheet
 *
 * Apple's "ADB Analyzer" bus sniffer is invaluable:
 *   ftp://ftp.apple.com/developer/Tool_Chest/Devices_-_Hardware/Apple_Desktop_Bus/
 *
 * Ported to uClinux 2.0 for the Mac SE (drivers/macintosh/via-macii.c from Linux v6.6): the Unified ADB layer,
 * the IRQ request and the driver registration are gone, the interrupt is called from via_interrupt() in
 * arch/m68knommu/platform/68000/config.c, and packets are handed to the keyboard code in keyb_mac.c.
 * The keyboard (ADB address 2) and the mouse (address 3) are polled, so the transceiver never parks on the mouse;
 * mouse data is dropped. The state machine itself is unchanged.
 * Define ADB_DEBUG to trace every reply on the console.
 */

#include "adb.h"

#include <stdarg.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/sched.h>
#include <asm/system.h>

#include "../../arch/m68knommu/platform/68000/MacPlus/mac_hw.h"
#include "adb.h"

/* compatibility with the 2.6 code */
#define local_irq_save(flags)		do { save_flags(flags); cli(); } while (0)
#define local_irq_restore(flags)	restore_flags(flags)
#define WARN_ON(cond)			adb_warn((cond), __LINE__)
#define ARRAY_SIZE(a)			(sizeof(a) / sizeof((a)[0]))

static volatile unsigned char *via = (volatile unsigned char *) MAC_VIA_BASE;

/* VIA registers - spaced 0x200 bytes apart */
#define RS		0x200		/* skip between registers */
#define B		0		/* B-side data */
#define A		RS		/* A-side data */
#define DIRB		(2*RS)		/* B-side direction (1=output) */
#define DIRA		(3*RS)		/* A-side direction (1=output) */
#define SR		(10*RS)		/* Shift register */
#define ACR		(11*RS)		/* Auxiliary control register */
#define IFR		(13*RS)		/* Interrupt flag register */
#define IER		(14*RS)		/* Interrupt enable register */

/* Bits in B data register: all active low */
#define CTLR_IRQ	MAC_VIA_ADB_INT		/* Controller rcv status (input) */
#define ST_MASK		MAC_VIA_ADB_ST_MASK	/* mask for selecting ADB state bits */

/* Bits in ACR */
#define SR_CTRL		MAC_VIA_ACR_SR_CTRL	/* Shift register control bits */
#define SR_EXT		MAC_VIA_ACR_SR_EXT	/* Shift on external clock */
#define SR_OUT		MAC_VIA_ACR_SR_OUT	/* Shift out if 1 */

/* Bits in IFR and IER */
#define IER_SET		0x80		/* set bits in IER */
#define IER_CLR		0		/* clear bits in IER */
#define SR_INT		MAC_VIA_INT_KBRDY	/* Shift register full/empty */

/* ADB transaction states according to GMHW */
#define ST_CMD		MAC_VIA_ADB_ST_CMD	/* ADB state: command byte */
#define ST_EVEN		MAC_VIA_ADB_ST_EVEN	/* ADB state: even data byte */
#define ST_ODD		MAC_VIA_ADB_ST_ODD	/* ADB state: odd data byte */
#define ST_IDLE		MAC_VIA_ADB_ST_IDLE	/* ADB state: idle, nothing to send */

/* ADB command byte structure */
#define ADDR_MASK	0xF0
#define CMD_MASK	0x0F
#define OP_MASK		0x0C
#define TALK		0x0C

/* the keyboard is the only device polled */
#define ADB_KEYBOARD_ADDR	2
/* polled too so the queue_poll rotation keeps the transceiver from parking on the mouse; its data is dropped */
#define ADB_MOUSE_ADDR		3

/* ticks (1/60 s) without a shift register interrupt before the bus is considered stuck */
#define ADB_WATCHDOG_TICKS	60

static int macii_init_via(void);
static void macii_start(void);
static void macii_interrupt(void);
static void macii_queue_poll(void);

static int macii_write(struct adb_request *req);
static int macii_autopoll(int devs);
static int macii_reset_bus(void);
static void adb_input(unsigned char *buf, int nb);

static enum macii_state {
	idle,
	sending,
	reading,
} macii_state;

static struct adb_request *current_req; /* first request struct in the queue */
static struct adb_request *last_req;     /* last request struct in the queue */
static unsigned char reply_buf[16];        /* storage for autopolled replies */
static unsigned char *reply_ptr;     /* next byte in reply_buf or req->reply */
static int reading_reply;        /* store reply in reply_buf else req->reply */
static int data_index;      /* index of the next byte to send from req->data */
static int reply_len; /* number of bytes received in reply_buf or req->reply */
static int status;          /* VIA's ADB status bits captured upon interrupt */
static int bus_timeout;                    /* no data was sent by the device */
static int srq_asserted;     /* have to poll for the device that asserted it */
static unsigned char last_cmd;   /* the most recent command byte transmitted */
static unsigned char last_talk_cmd; /* the most recent Talk command byte transmitted */
static unsigned char last_poll_cmd; /* the most recent Talk R0 command byte transmitted */
static unsigned int autopoll_devs;  /* bits set are device addresses to poll */
static int idle_ticks;	/* vblanks since the last shift register interrupt */

/* uClinux: WARN_ON() is a rate limited printk */
static int adb_warn(int cond, int line)
{
	static int count = 0;

	if (cond && count < 10) {
		count++;
		printk("adb_macse: warning at line %d (state %d, status %02x)\n", line, (int) macii_state, status);
	}
	return cond;
}

/* uClinux: what Unified ADB's adb_request() did with ADBREQ_NOSEND, for a one byte command */
static void adb_request(struct adb_request *req, int reply, int command)
{
	req->data[0] = ADB_PACKET;
	req->data[1] = command;
	req->nbytes = 2;
	req->reply_expected = reply;
	req->done = NULL;
	req->next = NULL;
	req->sent = 0;
	req->complete = 0;
	req->reply_len = 0;
}

/* Initialize the driver, the bus is reset and the keyboard polled from the interrupt handler */
int mac_adb_init(void)
{
	unsigned long flags;
	int err;

	local_irq_save(flags);

#ifdef ADB_DEBUG
	printk("adb: init, DIRB %02x B %02x ACR %02x IFR %02x IER %02x\n",
	       via[DIRB], via[B], via[ACR], via[IFR], via[IER]);
#endif
	err = macii_init_via();
	if (err)
		goto out;

	macii_state = idle;

	/* wipe any pending interrupt and enable the shift register one, the only one ADB needs */
	via[IFR] = SR_INT;
	via[IER] = IER_SET | SR_INT;

	macii_reset_bus();
	macii_autopoll((1 << ADB_KEYBOARD_ADDR) | (1 << ADB_MOUSE_ADDR));
out:
	local_irq_restore(flags);
	return err;
}

/* initialize the hardware */
static int macii_init_via(void)
{
	unsigned char x;

	/* We want CTLR_IRQ as input and ST_EVEN | ST_ODD as output lines. */
	via[DIRB] = (via[DIRB] | ST_EVEN | ST_ODD) & ~CTLR_IRQ;

	/* Set up state: idle */
	via[B] |= ST_IDLE;

	/* Shift register on input */
	via[ACR] = (via[ACR] & ~SR_CTRL) | SR_EXT;

	/* Wipe any pending data and int */
	x = via[SR];

	return 0;
}

/* Send an ADB poll (Talk Register 0 command prepended to the request queue) */
static void macii_queue_poll(void)
{
	static struct adb_request req;
	unsigned char poll_command;
	unsigned int poll_addr;

	/* This only polls devices in the autopoll list, which assumes that
	 * unprobed devices never assert SRQ. That could happen if a device was
	 * plugged in after the adb bus scan. Unplugging it again will resolve
	 * the problem. This behaviour is similar to MacOS.
	 */
	if (!autopoll_devs)
		return;

	/* The device most recently polled may not be the best device to poll
	 * right now. Some other device(s) may have signalled SRQ (the active
	 * device won't do that). Or the autopoll list may have been changed.
	 * Try polling the next higher address.
	 */
	poll_addr = (last_poll_cmd & ADDR_MASK) >> 4;
	if ((srq_asserted && last_cmd == last_poll_cmd) ||
	    !(autopoll_devs & (1 << poll_addr))) {
		unsigned int higher_devs;

		higher_devs = autopoll_devs & -(1 << (poll_addr + 1));
		higher_devs = higher_devs ? higher_devs : autopoll_devs;
		/* uClinux: ffs() */
		poll_addr = 0;
		while (!(higher_devs & (1 << poll_addr)))
			poll_addr++;
	}

	/* Send a Talk Register 0 command */
	poll_command = ADB_READREG(poll_addr, 0);

	/* No need to repeat this Talk command. The transceiver will do that
	 * as long as it is idle.
	 */
	if (poll_command == last_cmd)
		return;

	/* upstream passes no ADBREQ_REPLY here: the reply goes to reply_buf and is handed to adb_input() */
	adb_request(&req, 0, poll_command);

	req.sent = 0;
	req.complete = 0;
	req.reply_len = 0;
	req.next = current_req;

	if (WARN_ON(current_req != NULL)) {
		current_req = &req;
	} else {
		current_req = &req;
		last_req = &req;
	}
}

/* Send an ADB request (append to request queue) */
static int macii_write(struct adb_request *req)
{
	unsigned long flags;

	if (req->nbytes < 2 || req->data[0] != ADB_PACKET || req->nbytes > 15) {
		req->complete = 1;
		return -EINVAL;
	}

	req->next = NULL;
	req->sent = 0;
	req->complete = 0;
	req->reply_len = 0;

	local_irq_save(flags);

	if (current_req != NULL) {
		last_req->next = req;
		last_req = req;
	} else {
		current_req = req;
		last_req = req;
		if (macii_state == idle)
			macii_start();
	}

	local_irq_restore(flags);

	return 0;
}

/* Start auto-polling */
static int macii_autopoll(int devs)
{
	unsigned long flags;

	local_irq_save(flags);

	/* bit 1 == device 1, and so on. */
	autopoll_devs = (unsigned int)devs & 0xFFFE;

	if (!current_req) {
		macii_queue_poll();
		if (current_req && macii_state == idle)
			macii_start();
	}

	local_irq_restore(flags);

	return 0;
}

/* Reset the bus */
static int macii_reset_bus(void)
{
	static struct adb_request req;

	/* Command = 0, Address = ignored */
	adb_request(&req, 0, ADB_BUSRESET);

	/* uClinux: asynchronous, the first poll goes out when the request is done (no udelay) */
	return macii_write(&req);
}

/* Start sending ADB packet */
static void macii_start(void)
{
	struct adb_request *req;

	req = current_req;

	/* Now send it. Be careful though, that first byte of the request
	 * is actually ADB_PACKET; the real data begins at index 1!
	 * And req->nbytes is the number of bytes of real data plus one.
	 */

	/* Output mode */
	via[ACR] |= SR_OUT;
	/* Load data */
	via[SR] = req->data[1];
	/* set ADB state to 'command' */
	via[B] = (via[B] & ~ST_MASK) | ST_CMD;

	macii_state = sending;
	data_index = 2;

	bus_timeout = 0;
	srq_asserted = 0;
}

/*
 * The notorious ADB interrupt handler - does all of the protocol handling.
 * Relies on the ADB controller sending and receiving data, thereby
 * generating shift register interrupts (SR_INT) for us. This means there has
 * to be activity on the ADB bus. The chip will poll to achieve this.
 *
 * The VIA Port B output signalling works as follows. After the ADB transceiver
 * sees a transition on the PB4 and PB5 lines it will crank over the VIA shift
 * register which eventually raises the SR_INT interrupt. The PB4/PB5 outputs
 * are toggled with each byte as the ADB transaction progresses.
 *
 * Request with no reply expected (and empty transceiver buffer):
 *     CMD -> IDLE
 * Request with expected reply packet (or with buffered autopoll packet):
 *     CMD -> EVEN -> ODD -> EVEN -> ... -> IDLE
 * Unsolicited packet:
 *     IDLE -> EVEN -> ODD -> EVEN -> ... -> IDLE
 */
static void macii_interrupt(void)
{
	int x;
	struct adb_request *req;
	unsigned long flags;

	local_irq_save(flags);

	idle_ticks = 0;

	status = via[B] & (ST_MASK | CTLR_IRQ);

	switch (macii_state) {
	case idle:
		WARN_ON((status & ST_MASK) != ST_IDLE);

		reply_ptr = reply_buf;
		reading_reply = 0;

		bus_timeout = 0;
		srq_asserted = 0;

		x = via[SR];

		if (!(status & CTLR_IRQ)) {
			/* /CTLR_IRQ asserted in idle state means we must
			 * read an autopoll reply from the transceiver buffer.
			 */
			macii_state = reading;
			*reply_ptr = x;
			reply_len = 1;
		} else {
			/* bus timeout */
			reply_len = 0;
			break;
		}

		/* set ADB state = even for first data byte */
		via[B] = (via[B] & ~ST_MASK) | ST_EVEN;
		break;

	case sending:
		req = current_req;

		if (status == (ST_CMD | CTLR_IRQ)) {
			/* /CTLR_IRQ de-asserted after the command byte means
			 * the host can continue with the transaction.
			 */

			/* Store command byte */
			last_cmd = req->data[1];
			if ((last_cmd & OP_MASK) == TALK) {
				last_talk_cmd = last_cmd;
				if ((last_cmd & CMD_MASK) == ADB_READREG(0, 0))
					last_poll_cmd = last_cmd;
			}
		}

		if (status == ST_CMD) {
			/* /CTLR_IRQ asserted after the command byte means we
			 * must read an autopoll reply. The first byte was
			 * lost because the shift register was an output.
			 */
			macii_state = reading;

			reading_reply = 0;
			reply_ptr = reply_buf;
			*reply_ptr = last_talk_cmd;
			reply_len = 1;

			/* reset to shift in */
			via[ACR] &= ~SR_OUT;
			x = via[SR];
		} else if (data_index >= req->nbytes) {
			req->sent = 1;

			if (req->reply_expected) {
				macii_state = reading;

				reading_reply = 1;
				reply_ptr = req->reply;
				*reply_ptr = req->data[1];
				reply_len = 1;

				via[ACR] &= ~SR_OUT;
				x = via[SR];
			} else if ((req->data[1] & OP_MASK) == TALK) {
				macii_state = reading;

				reading_reply = 0;
				reply_ptr = reply_buf;
				*reply_ptr = req->data[1];
				reply_len = 1;

				via[ACR] &= ~SR_OUT;
				x = via[SR];

				req->complete = 1;
				current_req = req->next;
				if (req->done)
					(*req->done)(req);
			} else {
				macii_state = idle;

				req->complete = 1;
				current_req = req->next;
				if (req->done)
					(*req->done)(req);
				break;
			}
		} else {
			via[SR] = req->data[data_index++];
		}

		if ((via[B] & ST_MASK) == ST_CMD) {
			/* just sent the command byte, set to EVEN */
			via[B] = (via[B] & ~ST_MASK) | ST_EVEN;
		} else {
			/* invert state bits, toggle ODD/EVEN */
			via[B] ^= ST_MASK;
		}
		break;

	case reading:
		x = via[SR];
		WARN_ON((status & ST_MASK) == ST_CMD ||
			(status & ST_MASK) == ST_IDLE);

		if (!(status & CTLR_IRQ)) {
			if (status == ST_EVEN && reply_len == 1) {
				bus_timeout = 1;
			} else if (status == ST_ODD && reply_len == 2) {
				srq_asserted = 1;
			} else {
				macii_state = idle;

				if (bus_timeout)
					reply_len = 0;

				if (reading_reply) {
					struct adb_request *req = current_req;

					req->reply_len = reply_len;

					req->complete = 1;
					current_req = req->next;
					if (req->done)
						(*req->done)(req);
				} else if (reply_len && autopoll_devs &&
					   reply_buf[0] == last_poll_cmd) {
					adb_input(reply_buf, reply_len);
				}
				break;
			}
		}

		if (reply_len < (int) ARRAY_SIZE(reply_buf)) {
			reply_ptr++;
			*reply_ptr = x;
			reply_len++;
		}

		/* invert state bits, toggle ODD/EVEN */
		via[B] ^= ST_MASK;
		break;

	default:
		break;
	}

	if (macii_state == idle) {
		if (!current_req)
			macii_queue_poll();

		if (current_req)
			macii_start();

		if (macii_state == idle) {
			via[ACR] &= ~SR_OUT;
			x = via[SR];
			via[B] = (via[B] & ~ST_MASK) | ST_IDLE;
		}
	}

	local_irq_restore(flags);
}

/* uClinux: only the keyboard's Talk R0 replies are handed over, with at least two data bytes */
static void adb_input(unsigned char *buf, int nb)
{
#ifdef ADB_DEBUG
	int i;

	if (buf[0] == ADB_READREG(ADB_KEYBOARD_ADDR, 0)) {
		printk("adb:");
		for (i = 0; i < nb; i++)
			printk(" %02x", buf[i]);
		printk("\n");
	}
#endif
	if (nb >= 3 && buf[0] == ADB_READREG(ADB_KEYBOARD_ADDR, 0))
		mac_adb_keyb_input(buf, nb);
}

/* called from via_interrupt(), which already cleared the VIA's IFR */
void mac_adb_interrupt(void)
{
	macii_interrupt();
}

/*
 * uClinux addition, called every vblank. Passive watchdog: a healthy bus is never touched, the transceiver keeps
 * repeating the last Talk command by itself. Only a transaction that has been stuck for about a second is dropped.
 */
void mac_adb_vbl(void)
{
	unsigned long flags;

	if (++idle_ticks < ADB_WATCHDOG_TICKS)
		return;
	idle_ticks = 0;

	local_irq_save(flags);
	if (macii_state != idle) {
#ifdef ADB_DEBUG
		printk("adb: watchdog recovery, state %d B %02x\n", (int) macii_state, via[B]);
#endif
		/* stuck mid transaction: drop it and start over with a Talk */
		via[B] = (via[B] & ~ST_MASK) | ST_IDLE;
		via[ACR] &= ~SR_OUT;
		(void) via[SR];
		via[IFR] = SR_INT;
		macii_state = idle;
		current_req = NULL;
		last_cmd = 0;
		mac_adb_keyb_reset();
		macii_queue_poll();
		if (current_req)
			macii_start();
	} else if (current_req) {
		/* a request is queued but the start was lost */
		macii_start();
	}
	local_irq_restore(flags);
}
