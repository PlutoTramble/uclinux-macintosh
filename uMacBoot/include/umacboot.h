
#ifndef UMACBOOT_H
#define UMACBOOT_H

#include "stdint.h"

// disk layout (512-byte blocks)
#define UMACBOOT_BLOCK_SIZE     512
#define UMACBOOT_MAP_BLOCKS     3           /* partition map entries in blocks 1..3 */
#define UMACBOOT_LOADER_BLOCK   64          /* first block of the Apple_Driver partition (the umacboot blob) */
#define UMACBOOT_LOADER_MAX     64          /* blocks: the ROM allocates the blob in the system heap */
#define UMACBOOT_BOOT_START     128         /* first block of the "uClinux boot" Apple_HFS partition */
#define UMACBOOT_BOOT_BLOCKS    2048        /* 1 MB */
#define UMACBOOT_ROOT_START     4096        /* first block of the ext2 root partition (Linux sda1) */

#define UMACBOOT_MAGIC_IMAGE    0x554d4254  /* 'UMBT' */
#define UMACBOOT_BLOB_MAGIC     0x554d4c42  /* 'UMLB' */
#define UMACBOOT_VERSION        1
#define UMACBOOT_CMDLINE_MAX      256


struct rom_state { uint32_t d5, a0, sp, a5, sr; };  /* filled by entry.S */

#endif //UMACBOOT_H
