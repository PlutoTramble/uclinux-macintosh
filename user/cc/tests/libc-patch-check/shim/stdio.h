/* Stand-in for the uClinux <stdio.h> when the libc printf.c / scanf.c are
   built for the host (see libc-patch-check.sh): a FILE that writes to a
   memory buffer and reads from a string. */
#ifndef SHIM_STDIO_H
#define SHIM_STDIO_H
#include <stddef.h>

typedef struct { int mode; char *out; const char *in; char *bufwrite; char *bufstart; } FILE;

#define EOF (-1)
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define __MODE_BUF 3
#define __MODE_READ 4
#define stderr ((FILE *) 0)
#define fprintf(...) 0
#define fflush(op) 0
#define putc(c, op) (*(op)->out++ = (c))
#define getc(op) (*(op)->in ? (int) (unsigned char) *(op)->in++ : -1)
#define ungetc(c, op) ((c) >= 1 ? ((op)->in--, (c)) : -1)
#endif
