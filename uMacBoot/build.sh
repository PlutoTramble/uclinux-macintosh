#!/bin/sh

set -e
cd "$(dirname "$0")"

echo "Building uMacBoot..."
docker run --rm --user $(id -u):$(id -u) --mount type=bind,source="$(pwd)",target=/umacboot --workdir /umacboot uclinux-buildenv:0.1 make bootloader

