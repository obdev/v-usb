#!/bin/bash

#####################################
# Program Script (AVRxm PDI)
#
# Date:    12-18-2026
# Author:  12oClocker
# License: GNU GPL v2 (see License.txt)
#####################################

if [[ -f ./compile_config.sh ]]; then
    source ./compile_config.sh
fi

MCU=${CFG_MCU,,}

# Detect architecture & port (used if your PDI programmer connects via serial/TTY)
PORT="usb"
ARCH=$(dpkg --print-architecture)
if [ "$ARCH" == "armhf" ]; then
    echo "Detected ARM Raspberry Pi"
else
    echo "Detected x86 or amd64 Linux"
fi

# Directories
HEX_DIR="./out_${MCU}"
FLASH="$HEX_DIR/main.hex"
EEPROM="$HEX_DIR/main.eep"

F01=$CFG_FUSE_1
F02=$CFG_FUSE_2
F04=$CFG_FUSE_4
F05=$CFG_FUSE_5
LKB=$CFG_LKBITS

# XMEGA A4U fuse arguments for avrdude (fuse0 and fuse3 do not exist on ATxmega32A4U)
FUSES=(
    -U "fuse1:w:${F01}:m"
    -U "fuse2:w:${F02}:m"
    -U "fuse4:w:${F04}:m"
    -U "fuse5:w:${F05}:m"
    -U "lock:w:${LKB}:m"
)

# Erase chip (-e), write flash, and write fuses via PDI
avrdude -c "$CFG_PROG" -p "$MCU" -P "$PORT" -e \
    -U "flash:w:${FLASH}:i" \
    "${FUSES[@]}"

# Uncomment below if you also want to write EEPROM:
# avrdude -c "$CFG_PROG" -p "$MCU" -P "$PORT" -e \
#     -U "flash:w:${FLASH}:i" \
#     -U "eeprom:w:${EEPROM}:i" \
#     "${FUSES[@]}"

#read -p "Press [Enter] key to continue..."

exit
