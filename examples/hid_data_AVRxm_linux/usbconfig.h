/* Name: usbconfig.h
 * Project: V-USB, virtual USB port for Atmel's(r) AVR(r) microcontrollers
 * Author: Christian Starkjohann
 * Creation Date: 2005-04-01
 * Tabsize: 4
 * Copyright: (c) 2005 by OBJECTIVE DEVELOPMENT Software GmbH
 * License: GNU GPL v2 (see License.txt), GNU GPL v3 or proprietary (CommercialLicense.txt)
 */

#ifndef __usbconfig_h_included__
#define __usbconfig_h_included__

/*
General Description:
This file configures V-USB for an ATxmega64A1 (AVRxm) running at 31.5 MHz,
with USB D- connected to PA1 and USB D+ connected to PA2 using PORTA_INT0_vect
for pin-change interrupt detection.
*/

/* ---------------------------- Architecture Config ---------------------------- */

/*
 * Things to Know...
 * AVRxt AVRxm architecture differences (vs AVRe legacy architecture)
 * - Does NOT clear flags on ISR exit.
 * - Have different cycle counts for many opcodes.
 * - You must use VPORT for bit access routines.
 * - general-purpose register file has its own separate address space,
 *   it does NOT map to 0x0000 as legacy AVR does.
 * - Does have four new GPIO registers, GPIO_GPIOR0 through GPIO_GPIOR3
 *
 * NOTE:
 * DO NOT use GPIO_GPIOR0 or GPIO_GPIOR1 (GPR_GPR0 or GPR_GPR1) in your program,
 * because we are using them for V-USB in this library.
 * 
 * Architecture Config
 * If you are using gcc-avr you do NOT need to manually define your ARCH_XXXX
 * ARCH_ will automatically be figured out and defined based on your MCU.
 * For __IAR_SYSTEMS_ICC__ or __CODEVISIONAVR__ you MUST use a define below
 * Research what your architecture your AVR uses.
 * Architecture info can also be found in AVR-Instruction-Set-Manual-DS40002198A.pdf
 * 
 * #define ARCH_AVRE  1
 * ARCH_AVRE is legacy AVR architecture
 * Attiny, Atmega, AT90S
 * 
 * #define ARCH_AVRXT 1
 * ARCH_AVRXT is new AVR architecture
 * tinyAVR 0,1,2-Series,
 * megaAVR 0-Series,
 * AVR Dx Family (24 MHz, up to 128 KB Flash)
 * AVR Ex, SD, and LA Families
 * 
 * #define ARCH_AVRXM 1
 * ARCH_AVRXM is XMEGA AVR architecture
 * ATxmega A, B, C, D, E Families (up to 32 MHz)
 * 
 * #define ARCH_AVRRC 1
 * ARCH_AVRRC is reduced instruction AVR architecture
 * attiny4, attiny5, attiny9, attiny10, attiny20, attiny40, attiny102, attiny104
 * NOTE: This Architecture is NOT YET supported.
 */ 

#define USB_CFG_IOPORTNAME      A
/* This is the port where the USB bus is connected. On AVRxm/AVRxt, VPORTA
 * registers (VPORTA_DIR, VPORTA_OUT, VPORTA_IN) are used for single-cycle
 * sbi/cbi/in/out access.
 */
#define USB_CFG_DMINUS_BIT      1 
/* Typically you put a 1.5k pullup to 3.3V on this pin (goes to USB wire color WHITE)
 * If USB_COUNT_SOF is 1, then ISR will connect to this pin, falling edge trigger.
 * This is the bit number in USB_CFG_IOPORT where the USB D- line is connected.
 * This may be any bit in the port.
 */
#define USB_CFG_DPLUS_BIT       2
/* Typically ISR connected to this pin, use 1M pulldown if possible. (GREEN usb wire)
 * If USB_COUNT_SOF is 0, then ISR will connect to this pin (rising edge or both-edge pin change).
 * This is the bit number in USB_CFG_IOPORT where the USB D+ line is connected.
 * This may be any bit in the port.
 */
#define USB_CFG_CLOCK_KHZ       (F_CPU/1000)
/* Clock rate of the AVR in kHz (31500 for 31.5 MHz AVRxm build).
 * Since F_CPU should be defined to your actual clock rate anyway, you should
 * not need to modify this setting.
 */
#define USB_CFG_CHECK_CRC       0
/* Define this to 1 if you want that the driver checks integrity of incoming
 * data packets (CRC checks).
 */

/* ----------------------- Optional Hardware Config ------------------------ */

/* #define USB_CFG_PULLUP_IOPORTNAME   A */
/* If you connect the 1.5k pullup resistor from D- to a port pin instead of
 * V+, you can connect and disconnect the device from firmware by calling
 * the macros usbDeviceConnect() and usbDeviceDisconnect() (see usbdrv.h).
 * This constant defines the port on which the pullup resistor is connected.
 */
/* #define USB_CFG_PULLUP_BIT          3 */
/* This constant defines the bit number in USB_CFG_PULLUP_IOPORT (defined
 * above) where the 1.5k pullup resistor is connected. See description
 * above for details.
 */

/* --------------------------- Functional Range ---------------------------- */

#define USB_CFG_HAVE_INTRIN_ENDPOINT    1
/* Define this to 1 if you want to compile a version with two endpoints: The
 * default control endpoint 0 and an interrupt-in endpoint (any other endpoint
 * number).
 */
#define USB_CFG_HAVE_INTRIN_ENDPOINT3   1                                             //changed to 1, default was 3
/* Define this to 1 if you want to compile a version with three endpoints: The
 * default control endpoint 0, an interrupt-in endpoint 3 (or the number
 * configured below) and a catch-all default interrupt-in endpoint as above.
 * You must also define USB_CFG_HAVE_INTRIN_ENDPOINT to 1 for this feature.
 */
#define USB_CFG_EP3_NUMBER              2 //3                                         //changed to 2, default was 3
/* If the so-called endpoint 3 is used, it can now be configured to any other
 * endpoint number (except 0) with this macro. Default if undefined is 3.
 */
/* #define USB_INITIAL_DATATOKEN           USBPID_DATA1 */
/* The above macro defines the startup condition for data toggling on the
 * interrupt/bulk endpoints 1 and 3. Defaults to USBPID_DATA1.
 * Since the token is toggled BEFORE sending any data, the first packet is
 * sent with the oposite value of this configuration!
 */
#define USB_CFG_IMPLEMENT_HALT          0
/* Define this to 1 if you also want to implement the ENDPOINT_HALT feature
 * for endpoint 1 (interrupt endpoint). Although you may not need this feature,
 * it is required by the standard. We have made it a config option because it
 * bloats the code considerably.
 */
#define USB_CFG_SUPPRESS_INTR_CODE      0                                            //this was 1 in old code with embded EEPROM reading and HID descriptors
/* Define this to 1 if you want to declare interrupt-in endpoints, but don't
 * want to send any data over them. If this macro is defined to 1, functions
 * usbSetInterrupt() and usbSetInterrupt3() are omitted. This is useful if
 * you need the interrupt-in endpoints in order to comply to an interface
 * (e.g. HID), but never want to send any data. This option saves a couple
 * of bytes in flash memory and the transmit buffers in RAM.
 */
#define USB_CFG_INTR_POLL_INTERVAL      10
/* If you compile a version with endpoint 1 (interrupt-in), this is the poll
 * interval. The value is in milliseconds and must not be less than 10 ms for
 * low speed devices.
 */
#define USB_CFG_IS_SELF_POWERED         0
/* Define this to 1 if the device has its own power supply. Set it to 0 if the
 * device is powered from the USB bus.
 */
#define USB_CFG_MAX_BUS_POWER           100
/* Set this variable to the maximum USB bus power consumption of your device.
 * The value is in milliamperes. [It will be divided by two since USB
 * communicates power requirements in units of 2 mA.]
 */
#define USB_CFG_IMPLEMENT_FN_WRITE      0
/* Set this to 1 if you want usbFunctionWrite() to be called for control-out
 * transfers. Set it to 0 if you don't need it and want to save a couple of
 * bytes.
 */
#define USB_CFG_IMPLEMENT_FN_READ       0
/* Set this to 1 if you need to send control replies which are generated
 * "on the fly" when usbFunctionRead() is called. If you only want to send
 * data from a static buffer, set it to 0 and return the data from
 * usbFunctionSetup(). This saves a couple of bytes.
 */
#define USB_CFG_IMPLEMENT_FN_WRITEOUT   1                                             //changed to 1, default was 0
/* Define this to 1 if you want to use interrupt-out (or bulk out) endpoints.
 * You must implement the function usbFunctionWriteOut() which receives all
 * interrupt/bulk data sent to any endpoint other than 0. The endpoint number
 * can be found in 'usbRxToken'.
 */
#define USB_CFG_HAVE_FLOWCONTROL        0
/* Define this to 1 if you want flowcontrol over USB data. See the definition
 * of the macros usbDisableAllRequests() and usbEnableAllRequests() in
 * usbdrv.h.
 */
#define USB_CFG_DRIVER_FLASH_PAGE       0
/* If the device has more than 64 kBytes of flash, define this to the 64 k page
 * where the driver's constants (descriptors) are located. Or in other words:
 * Define this to 1 for boot loaders on the ATMega128.
 */
#define USB_CFG_LONG_TRANSFERS          0
/* Define this to 1 if you want to send/receive blocks of more than 254 bytes
 * in a single control-in or control-out transfer. Note that the capability
 * for long transfers increases the driver size.
 */
/* #define USB_RX_USER_HOOK(data, len)     if(usbRxToken == (uchar)USBPID_SETUP) blinkLED(); */
/* This macro is a hook if you want to do unconventional things. If it is
 * defined, it's inserted at the beginning of received message processing.
 * If you eat the received message and don't want default processing to
 * proceed, do a return after doing your things. One possible application
 * (besides debugging) is to flash a status LED on each packet.
 */
#ifndef __ASSEMBLER__
extern void usbHadReset(void);
#endif
#define USB_RESET_HOOK(resetStarts)     if(!resetStarts){usbHadReset();}              //USB reset handler added
/* This macro is a hook if you need to know when an USB RESET occurs. It has
 * one parameter which distinguishes between the start of RESET state and its
 * end.
 */
/* #define USB_SET_ADDRESS_HOOK()              hadAddressAssigned(); */
/* This macro (if defined) is executed when a USB SET_ADDRESS request was
 * received.
 */
#define USB_COUNT_SOF                   0
/* define this macro to 1 if you need the global variable "usbSofCount" which
 * counts SOF packets. This feature requires that the hardware interrupt is
 * connected to D- instead of D+.
 */
/* #ifdef __ASSEMBLER__
 * macro myAssemblerMacro
 *     in      YL, TCNT0
 *     sts     timer0Snapshot, YL
 *     endm
 * #endif
 * #define USB_SOF_HOOK                    myAssemblerMacro
 */
#define USB_CFG_CHECK_DATA_TOGGLING     0
/* define this macro to 1 if you want to filter out duplicate data packets
 * sent by the host. Duplicates occur only as a consequence of communication
 * errors, when the host does not receive an ACK.
 */
#define USB_CFG_HAVE_MEASURE_FRAME_LENGTH   1                                       //changed to 1, was 0
/* define this macro to 1 if you want the function usbMeasureFrameLength()
 * compiled in. This function can be used to calibrate the AVR's RC oscillator.
 */
#define USB_USE_FAST_CRC                0
/* The assembler module has two implementations for the CRC algorithm. One is
 * faster, the other is smaller. This CRC routine is only used for transmitted
 * messages where timing is not critical.
 */

/* -------------------------- Device Description --------------------------- */

#define  USB_CFG_VENDOR_ID       0xc0, 0x16 /* = 0x16c0 = 5824 = voti.nl */
#define  USB_CFG_DEVICE_ID       0xdf, 0x05 /* = 0x05dc = 1500 */       
#define USB_CFG_DEVICE_VERSION  0x00, 0x01
#define USB_CFG_VENDOR_NAME     'o', 'b', 'd', 'e', 'v', '.', 'a', 't'  
#define USB_CFG_VENDOR_NAME_LEN  8
#define USB_CFG_DEVICE_NAME     'T', 'e', 'm', 'p', 'l', 'a', 't', 'e'
#define USB_CFG_DEVICE_NAME_LEN  8
/*#define USB_CFG_SERIAL_NUMBER   'N', 'o', 'n', 'e' */
/*#define USB_CFG_SERIAL_NUMBER_LEN   0 */
#define USB_CFG_DEVICE_CLASS        0  //0xff    /* set to 0 if deferred to interface */      //changed to 0, was 0xff
#define USB_CFG_DEVICE_SUBCLASS     0
#define USB_CFG_INTERFACE_CLASS     3  //0   /* define class here if not at device level */   //changed to 3, was 0
#define USB_CFG_INTERFACE_SUBCLASS  0
#define USB_CFG_INTERFACE_PROTOCOL  0
#define USB_CFG_HID_REPORT_DESCRIPTOR_LENGTH    34                                            //changed to 34, was undefined. Used in usb_desc.h and in usbdrv.c

/* #define USB_PUBLIC static */

/* ------------------- Fine Control over USB Descriptors ------------------- */

#define USB_CFG_DESCR_PROPS_DEVICE                  0
#define USB_CFG_DESCR_PROPS_CONFIGURATION           USB_PROP_LENGTH( 41 ) //using custom usbDescriptorHidReport in usb_desc.h
#define USB_CFG_DESCR_PROPS_STRINGS                 0
#define USB_CFG_DESCR_PROPS_STRING_0                0
#define USB_CFG_DESCR_PROPS_STRING_VENDOR           0
#define USB_CFG_DESCR_PROPS_STRING_PRODUCT          0
#define USB_CFG_DESCR_PROPS_STRING_SERIAL_NUMBER    0
#define USB_CFG_DESCR_PROPS_HID                     USB_PROP_LENGTH( 9 ) //using custom in usb_desc.h
#define USB_CFG_DESCR_PROPS_HID_REPORT              USB_PROP_LENGTH( USB_CFG_HID_REPORT_DESCRIPTOR_LENGTH ) //using custom usbDescriptorHidReport in usb_desc.h
#define USB_CFG_DESCR_PROPS_UNKNOWN                 0

#define usbMsgPtr_t unsigned short

/* ----------------------- Optional MCU Description ------------------------ */

/* XMEGA ATxmega64A1 Pin-Change Interrupt Configuration:
 * Configure PORTA.PIN2CTRL, PORTA.INT0MASK, and PORTA.INTCTRL in usbMyInit():
 *   PORTA.DIRCLR    = (1 << USB_CFG_DMINUS_BIT) | (1 << USB_CFG_DPLUS_BIT);
 *   PORTA.PIN2CTRL  = PORT_ISC_BOTHEDGES_gc; // 0x00 = pin change (both edges)
 *   PORTA.INT0MASK  = (1 << USB_CFG_DPLUS_BIT);
 *   PORTA.INTCTRL   = PORT_INT0LVL_HI_gc;
 *   VPORTA.INTFLAGS = PORT_INT0IF_bm;
 */
#define USB_INTR_CFG            0                   // Handled manually in usbMyInit()
#define USB_INTR_CFG_SET        0
#define USB_INTR_CFG_CLR        0
#define USB_INTR_ENABLE         PORTA_INTCTRL       // Port interrupt control register
#define USB_INTR_ENABLE_BIT     PORT_INT0LVL1_bp    // Bit 1 enables INT0 interrupt level
#define USB_INTR_PENDING        VPORTA_INTFLAGS     // Virtual port flags in legacy I/O space
#define USB_INTR_PENDING_BIT    PORT_INT0IF_bp      // Bit 0 = INT0IF flag on XMEGA
#define USB_INTR_VECTOR         PORTA_INT0_vect     // XMEGA PORTA Interrupt 0 vector

// Map VPORTA aliases to XMEGA's VPORT0 (VPORT0 defaults to PORTA on reset)
#define VPORTA_DIR      VPORT0_DIR
#define VPORTA_OUT      VPORT0_OUT
#define VPORTA_IN       VPORT0_IN
#define VPORTA_INTFLAGS VPORT0_INTFLAGS

#endif /* __usbconfig_h_included__ */
