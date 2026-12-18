# What is V-USB-X?

V-USB-X is a firmware-only USB driver adding support for
new AVR microcontroller architectures. (AVRxt & AVRxm)
Original V-USB was designed for legacy AVR architectures (AVRe, AVRe+)
Based on original code from V-USB <http://www.obdev.at/vusb/>.

Their is currently 4 AVR architectures:
- AVRe / AVRe+: Legacy/classic AVR — classic ATmega (e.g., ATmega8, ATmega328P, ATmega2560), classic ATtiny (e.g., ATtiny25/45/85, ATtiny24/44/84, ATtiny2313), and legacy AT90USB/AT90CAN/AT90PWM series.
- AVRxt: Modern AVR — tinyAVR 0/1/2-series, megaAVR 0-series (e.g., ATmega4809), AVR Dx-series (DA, DB, DD, DU), and AVR Ex-series (EA, EB).
- AVRxm: AVR XMEGA — ATxmega A, B, C, D, and E series (e.g., ATxmega128A1U, ATxmega32E5).
- AVRrc: Reduced Core (16 registers R16–R31 and a reduced instruction set) — ATtiny4, ATtiny5, ATtiny9, ATtiny10, ATtiny20, ATtiny40, ATtiny102, and ATtiny104.

# Current Release Status support
- AVRe:  Supported Now
- AVRe+: Supported Now
- AVRxt: Supported Now 
- AVRxm: Supported Now
- AVRrc: Possible future development

## Supported Clock Speeds
| AVR Architecture | External Crystal (XTL) | Internal Oscillator (OSC) |
|:---|:---|:---|
| AVRe / AVRe+ | 12, 16, 18, 18+CRC, 20 MHz | 12.8, 16.5 MHz |
| AVRxt | 12, 16, 18, 18+CRC, 20 MHz | 12.8, 16.5, 19.5 MHz |
| AVRxm | 12, 16, 18, 18+CRC, 20, 24, 31.5 MHz | 12.8, 16.5, 19.5, 24, 31.5 MHz |

# What is so different on new AVR architectures?
AVRxt AVRxm architecture differences (vs AVRe legacy architecture)
- Does NOT clear interrupt flags on ISR entry.
- Has different cycle counts for many opcodes.
- You must use the new VPORT for bit access routines.
- General-purpose register file has its own separate address space,
  it does NOT map to 0x0000 as legacy AVR does. As a result some
  assembly code methods do not work on this architecture.
- Does have four new GPIO registers, GPIO_GPIOR0 though GPIO_GPIOR3
- Entering a normal priority (Level 0) interrupt doesn't even clear
  the Global Interrupt Enable (I) bit in SREG the way classic AVRe did.
  Instead, the CPUINT controller sets the Level 0 Interrupt Executing
  (LVL0EX) status flag, which blocks other Level 0 interrupts until
  RETI runs (while still allowing a Level 1 high-priority interrupt).

# What is in this Repository?

This repository contains the source code of the driver (in the usbdrv
subdirectory), examples (in the examples) subdirectory and other things
you might need when you design a device using V-USB.

When you check out this repository, the resulting directory is *not* equivalent
to the source code package which can be downloaded at
<http://www.obdev.at/vusb/>. Some files in the source code package are generated
by scripts when the package is created. On the other hand, the scripts which
generate source files and the package are not contained in the package itself.

If you want to know more about the files and directories, see the file
Readme.txt in the top level directory.

# How do I Add the Driver to My Project?

## In a Makefile

Simply copy the entire usbdrv subdirectory into your project's firmware
source code directory. Then edit the firmware's Makefile and add the following
object files to your binary:

    usbdrv/usbdrv.o
    usbdrv/usbdrvasm.o
    usbdrv/oddebug.o

Then make sure that your Makefile contains rules to convert *.S and *.c to
object files. See the Makefiles in the examples subdirectory for an
inspiration.

## With PlatformIO

The easiest way to use V-USB in PlatformIO is to just copy the `usbdrv` folder
to the `src` directory of the project:
```
project/
├── platformio.ini
└── src/
    ├── main.c
    ├── usbconfig.h
    └── usbdrv/
        ├── usbdrv.c
        ├── usbdrv.h
        ├── usbdrvasm.S
        ├── usbdrvasm*.inc
        ├── oddebug.c
        └── oddebug.h
```
The `usbconfig.h` is part of your project. Derive it from the template as
usual.

In `platformio.ini` you must make sure that `.S` files are preprocessed by
the "C" preprocessor and then passed to the assembler. `.inc` and `.asm`files
should *not* be touched, they are included as needed.

Here is a minimal example `platformio.ini` for a bare metal ATTiny85:
```
[env:attiny85]
platform = atmelavr
board = attiny85

board_build.f_cpu = 16500000L      ; also reaches usbdrvasm.S as -DF_CPU=...

build_flags =
    -Isrc                          ; explicit, so usbdrv/*.c find usbconfig.h
    -Wall

; keep the IAR-syntax assembly file out of the build
build_src_filter =
    +<*>
    -<usbdrv/usbdrvasm.asm>
```
