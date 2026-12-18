#!/bin/bash

# this file is used for compile.sh and program.sh

# Configuration
CFG_MCU=attiny1614
CFG_OSC=0x01        # 0x02 = Run at 20MHz, 0x01 = Run at 16MHz
CFG_FUSE_5=0xF6     # 0xF6=Updi_pin_normal, 0xF2=change UPDI pin to GPIO
CFG_BOOT_FUSE=0x00  # 0x00=no bootloader, 0x01=256 bytes, 0x02=512 bytes, 0x03=768, ect
CFG_LKBITS=0xFF     # 0xC5=Unlock  0xFF=Locked
CFG_APP_ENT=0x0000  # application entry point