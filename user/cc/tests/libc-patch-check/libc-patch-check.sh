#!/bin/sh
# Builds the libc stdio2/printf.c and scanf.c (with the Mac Plus fixes) for the host and
# compares them with glibc (libc-patch-check.c).  Used by host-check.sh.
#
# usage: libc-patch-check.sh <libc dir with stdio2/ and misc/> [work dir]
#   (build-libc.sh passes its shadow copy of uClinux/lib/libc)
# Exit status 0 when all comparisons agree.

LIBC=${1:?libc directory}
W=${2:-/tmp/libc-patch-check}
H=$(cd "$(dirname "$0")" && pwd)

rm -rf $W
mkdir -p $W || exit 1
# compile copies: printf.c includes "stdio.h" with quotes, and the libc
# directory has its own stdio.h, which would win over the one in shim/
cp $LIBC/stdio2/printf.c $LIBC/stdio2/scanf.c $LIBC/misc/ltostr.c $W/ || exit 1
gcc -m32 -std=gnu89 -O -w -I$H/shim -DL_vfnprintf -DFLOATS=0 -Dvfnprintf=shim_vfnprintf \
    -c $W/printf.c -o $W/printf.o || exit 1
gcc -m32 -std=gnu89 -O -w -I$H/shim -DL_vfscanf -DFLOATS=0 -Dvfscanf=shim_vfscanf \
    -c $W/scanf.c -o $W/scanf.o || exit 1
gcc -m32 -std=gnu89 -O -w -c $W/ltostr.c -o $W/ltostr.o || exit 1
gcc -m32 -std=gnu89 -O -w $H/libc-patch-check.c $W/printf.o $W/scanf.o $W/ltostr.o \
    -o $W/check || exit 1
$W/check
