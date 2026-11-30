#!/bin/bash
set -e
set -o pipefail
cd "$(dirname "$0")"

if ! docker image exists uclinux-buildenv:0.1 2>/dev/null && [ -z "$(docker images -q uclinux-buildenv:0.1 2>/dev/null)" ]; then
    echo "### Step 0/4: build environment image"
    ./buildenv/build.sh
fi

echo "### Step 1/4: uMacBoot bootloader -> uMacBoot/umacboot.bin"
./uMacBoot/build.sh

echo "### Step 2/4: kernel -> uClinux/images/kernel"
./uClinux/build.sh

echo "### Step 3/4: userland programs -> user/rootdir"
./user/build.sh

echo "### Step 4/4: disk image -> user/root.img"
./user/buildfs.sh

echo "### Generating compile_commands.json for CLion"
python3 buildenv/gen_compile_commands.py
