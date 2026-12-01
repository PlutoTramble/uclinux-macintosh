#!/bin/bash
set -e

cd "$(dirname "$0")"

ROOTDIR="$(pwd)/rootdir"

rm -fr "${ROOTDIR}"

makeClean() {
  dir=${1}
  wd=$(pwd)

  cd "${dir}"
  make clean || true
  cd "${wd}"
}

makeClean busybox
rm busybox/cat || true
rm busybox/msh || true
rm busybox/df || true
rm busybox/getopt || true
rm busybox/grep || true
rm busybox/pidof || true
rm busybox/hostname || true
rm busybox/sed || true
rm busybox/usleep || true

rm busybox/ps || true
rm busybox/halt || true
rm busybox/insmod || true
rm busybox/rmmod || true
rm busybox/modprobe || true
rm busybox/makedevs || true
rm busybox/reboot || true

rm busybox/test || true

rm busybox/ar || true
rm busybox/cut || true
rm busybox/dc || true
rm busybox/du || true
rm busybox/expr || true
rm busybox/find || true
rm busybox/free || true
rm busybox/head || true
rm busybox/id || true
rm busybox/ifconfig || true
rm busybox/kill || true
rm busybox/md5sum || true
rm busybox/ping || true
rm busybox/printf || true
rm busybox/reset || true
rm busybox/route || true
rm busybox/tail || true
rm busybox/tee || true
rm busybox/telnet || true
rm busybox/time || true
rm busybox/uptime || true
rm busybox/wc || true


makeClean tinylogin
makeClean init
makeClean levee
makeClean sh_utils
makeClean file_utils
makeClean sys_utils
makeClean mount
makeClean mplay
makeClean ../bootloader

rm root.img || true
