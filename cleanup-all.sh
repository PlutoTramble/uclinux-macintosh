#!/bin/bash
set -e
set -o pipefail
cd "$(dirname "$0")"

echo "### Step 1/3: cleanup kernel"
./uClinux/cleanup.sh

echo "### Setp 2/3: cleanup uMacBoot"
# TODO : Add cleanup script

echo "### Step 3/3: cleanup user programs"
./user/cleanup.sh

