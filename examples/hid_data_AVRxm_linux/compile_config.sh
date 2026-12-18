#!/bin/bash

# this file is used for compile.sh and program.sh

# Configuration (XMEGA uses fuse1, fuse2, fuse4, fuse5 instead of UPDI fuses)
CFG_MCU=atxmega64a1   # avr-gcc / avrdude part name
CFG_FUSE_1=0x00        # Watchdog window/timeout disabled
CFG_FUSE_2=0xFF        # Reset vector = 0x0000 (Application), BOD sampled/disabled
CFG_FUSE_4=0xFE        # RSTDISBL=1 (normal reset), STARTUPTIME=64ms, WDLOCK=0
CFG_FUSE_5=0xFF        # EESAVE=1 (do not preserve EEPROM), BODACT=disabled, BODLEVEL=1.6V
CFG_LKBITS=0xFF        # 0xFF = Unlocked (LB1=1, LB2=1)
CFG_APP_ENT=0x0000     # Application entry point
CFG_PROG=atmelice_pdi  # PDI programmer: atmelice_pdi, snap_pdi, xplainedpro_pdi, avrispmkII, dragon_pdi, etc.