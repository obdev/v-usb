#!/bin/bash

#####################################
# Compile Script
#
# Date:    12-18-2026
# Author:  12oClocker
# License: GNU GPL (see License.txt)
#####################################
#
# for debian 13, install the avr compiler first
# sudo apt update && sudo apt install gcc-avr binutils-avr avr-libc gdb-avr avrdude
#
#####################################


set -e

# Optional external override if compile_config.sh exists
if [[ -f ./compile_config.sh ]]; then
    source ./compile_config.sh
fi

# MCU (force lowercase in case compile_config.sh overrides with uppercase)
MCU=${CFG_MCU,,}

# System AVR toolchain
AVR_GCC=$(command -v avr-gcc)
AVR_OBJCOPY=$(command -v avr-objcopy)
AVR_OBJDUMP=$(command -v avr-objdump)
AVR_SIZE=$(command -v avr-size)

# Check toolchain
for TOOL in AVR_GCC AVR_OBJCOPY AVR_OBJDUMP AVR_SIZE; do
    if [[ -z "${!TOOL}" ]]; then
        echo "ERROR: ${TOOL} not found in PATH"
        exit 1
    fi
done

# Verify MCU support
if ! echo "" | "$AVR_GCC" -mmcu="$MCU" -E -x c - >/dev/null 2>&1; then
    echo "ERROR: $MCU is not supported by avr-gcc"
    exit 1
fi

# Variables
PRE=out_
OUT=${PRE}${MCU}
FM=main

ENT=$CFG_APP_ENT
LKB=$CFG_LKBITS

CUR=$(pwd)

# Compiler options
OPT=(
    -DF_CPU=31500000UL
    -DFUSE1_VAR=$CFG_FUSE_1
    -DFUSE2_VAR=$CFG_FUSE_2
    -DFUSE4_VAR=$CFG_FUSE_4
    -DFUSE5_VAR=$CFG_FUSE_5
    -DLKBITS_VAR=$LKB
    -Os
    -gdwarf-2
    -DDEBUG
    -std=gnu99
    -Wall
    -funsigned-char
    -funsigned-bitfields
    -fpack-struct
    -fshort-enums
    -ffunction-sections
    -fdata-sections
    -ffreestanding
    -finline-limit=3
    -fno-inline-small-functions
    -flto
)

# Include directories
INCS=(
    "-I$CUR"
    "-I$CUR/../../usbdrv"
)

# Assembly files
ASMS=(
    ../../usbdrv/usbdrvasm
)

# C source files
FILES=(
    main
    usb
    ../../usbdrv/usbdrv
    ../../usbdrv/oddebug
)

# Parse F_CPU from OPT array and convert to MHz
for flag in "${OPT[@]}"; do
    if [[ "$flag" == -DF_CPU=* ]]; then
        F_CPU_HZ="${flag#-DF_CPU=}"
        F_CPU_HZ="${F_CPU_HZ%%[!0-9]*}"
        F_CPU_MHZ=$(awk "BEGIN {printf \"%.2f\", $F_CPU_HZ / 1000000}")
        break
    fi
done

# Create output directory
echo "__________________________________________________________"
echo "STARTING COMPILE   MCU = $MCU   EntryPoint = $ENT   F_CPU = ${F_CPU_MHZ} MHz"

mkdir -p "$OUT"
cd "$OUT"

# Object files
OBJS=()

# Compile C files
for FL in "${FILES[@]}"; do

    echo "  C Compiling... $FL.c"

    OBJ=$(basename "$FL")

    "$AVR_GCC" "${OPT[@]}" "${INCS[@]}" \
        -mmcu="$MCU" \
        -c "$CUR/$FL.c" \
        -MD -MP \
        -MF "$OBJ.d" \
        -MT "$OBJ.o" \
        -o "$OBJ.o"

    OBJS+=("$OBJ.o")

done

# Compile assembly files
for FL in "${ASMS[@]}"; do

    echo "  ASM Compiling... $FL.S"

    OBJ=$(basename "$FL")

    "$AVR_GCC" "${OPT[@]}" "${INCS[@]}" \
        -g -x assembler-with-cpp \
        -Wa,-gdwarf2 \
        -mmcu="$MCU" \
        -c "$CUR/$FL.S" \
        -MD -MP \
        -MF "$OBJ.d" \
        -MT "$OBJ.o" \
        -o "$OBJ.o"

    OBJS+=("$OBJ.o")

done

# Link ELF
echo "  Linking ELF..."

"$AVR_GCC" -g -gdwarf-2 \
    -o "$FM.elf" \
    "${OBJS[@]}" \
    -Wl,-Map="$FM.map" \
    -Wl,--start-group -Wl,-lm -Wl,--end-group \
    -Wl,--gc-sections \
    "-Wl,--section-start=.text=$ENT" \
    -mmcu="$MCU"

# Create HEX
"$AVR_OBJCOPY" -O ihex \
    -R .eeprom -R .fuse -R .lock \
    -R .signature -R .user_signatures \
    "$FM.elf" "$FM.hex"

# Create SREC
"$AVR_OBJCOPY" -O srec \
    -R .eeprom -R .fuse -R .lock \
    -R .signature -R .user_signatures \
    "$FM.elf" "$FM.srec"

# Create EEPROM HEX
"$AVR_OBJCOPY" -j .eeprom \
    --set-section-flags=.eeprom=alloc,load \
    --set-start=0 \
    --change-section-lma .eeprom=0 \
    --no-change-warnings \
    -O ihex "$FM.elf" "$FM.eep"

# Generate assembly listing
"$AVR_OBJDUMP" -h -S -C -l -F -d \
    "$FM.elf" > "$FM.lss"

# Compile finished
echo "__________________________________________________________"
echo "COMPILE FINISHED"

# GCC version
"$AVR_GCC" --version

# Display memory usage
echo "__________________________________________________________"
"$AVR_OBJDUMP" -Pmem-usage "$FM.elf"
"$AVR_SIZE" "$FM.elf"

echo "__________________________________________________________"

# Return to project directory
cd "$CUR"
