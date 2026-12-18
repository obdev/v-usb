/* Name: usbdrvasm195-xm.inc
 * Project: AVRxt V-USB, virtual USB port for Atmel's(r) AVR(r) AVRxt microcontrollers
 * Author: 12oClocker
 * Based on usbdrvasm code from Christian Starkjohann
 * Creation Date: 2026-12-14
 * Tabsize: 4
 * Copyright: (c) 2026 by 12oClocker and OBJECTIVE DEVELOPMENT Software GmbH
 * License: GNU GPL v2 (see License.txt) or GNU GPL v3
 */

/* Do not link this file! Link usbdrvasm.S instead, which includes the
 * appropriate implementation!
 */

/*
General Description:
This file is the 19.5 MHz version of the USB driver for AVRxm. It is derived
from the 16.5 MHz version (11 cycles per bit), stretched to 13 cycles per bit
using only nop and nop2 padding. This version contains a phase locked loop in
the receiver routine to cope with slight clock rate deviations of up to +/- 1%.

See usbdrv.h for a description of the entire driver.

Since almost all of this code is timing critical, don't change unless you
really know what you are doing! Many parts require not only a maximum number
of CPU cycles, but even an exact number of cycles!
*/

;Software-receiver engine. Strict timing! Don't change unless you can preserve timing!
;interrupt response time: 4 cycles + insn running = 7 max if interrupts always enabled
;max allowable interrupt latency: about 69 cycles -> max about 62 cycles interrupt disable
;max stack usage: [ret(2), r0, SREG, YL, YH, shift, x1, x2, x3, x4, cnt] = 12 bytes
;nominal frequency: 19.5 MHz -> 13 cycles per bit
; 19.3125 MHz < F_CPU < 19.6875 MHz (+/- 1.0%)
; Numbers in brackets are clocks counted from center of last sync bit
; when instruction starts


USB_INTR_VECTOR:
;order of registers pushed: YL, SREG [sofError], r0, YH, shift, x1, x2, x3, x4, cnt
    sbi     USB_INTR_PENDING, USB_INTR_PENDING_BIT ;[-23] ;IMPORTANT AVRxt AVRxm must clear pending interrupt flag 
    push    YL                  ;[-22] push only what is necessary to sync with edge ASAP ;IMPORTANT AVRxt -1 cycle (1 cycle)
    in      YL, SREG            ;[-21]
    push    YL                  ;[-20] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    ldi     YL, 0               ;[-19] ;IMPORTANT I flag stays set on AVRxt, so reset timeout counter 
;----------------------------------------------------------------------------
; Synchronize with sync pattern:
;----------------------------------------------------------------------------
;sync byte (D-) pattern LSb to MSb: 01010100 [1 = idle = J, 0 = K]
;sync up with J to K edge during sync pattern -- use fastest possible loops
;The first part waits at most 1 bit long since we must be in sync pattern.
;YL is guaranteed to be 0 because we clear it for AVRxt. When we jump to
;waitForJ, ensure that this prerequisite is met.
waitForJ:
    inc     YL
    sbis    USBIN, USBMINUS
    brne    waitForJ        ; just make sure we have ANY timeout
waitForK:
;The following code results in a sampling window of < 1/4 bit (7 pairs = 14 cycles cover one 13 cycle bit) which meets the spec.
    sbis    USBIN, USBMINUS     ;[-18]
    rjmp    foundK              ;[-17]
    sbis    USBIN, USBMINUS
    rjmp    foundK
    sbis    USBIN, USBMINUS
    rjmp    foundK
    sbis    USBIN, USBMINUS
    rjmp    foundK
    sbis    USBIN, USBMINUS
    rjmp    foundK
    sbis    USBIN, USBMINUS
    rjmp    foundK
    sbis    USBIN, USBMINUS
    rjmp    foundK
#if USB_COUNT_SOF
    lds     YL, usbSofCount ; ;IMPORTANT AVRxt +1 cycle (3 cycles)
    inc     YL
    sts     usbSofCount, YL
#endif  /* USB_COUNT_SOF */
#ifdef USB_SOF_HOOK
    USB_SOF_HOOK
#endif
    rjmp    sofError
foundK:                         ;[-15]
;{3, 5} after falling D- edge, average delay: 4 cycles [we want 5 for center sampling]
;we have 1.5 bit times (19.5 cycles) from the edge to the center of the second K
;Numbers in brackets are cycles from center of second sync (double K) bit
    push    r0                      ;[-15] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    YH                      ;[-14] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    nop                             ;[-13,-12] ;IMPORTANT 19.5MHz padding ;1 nop removed because AVRxm sbis uses +1 cycle in waitForK
    nop2                            ;[-11,-10] ;IMPORTANT 19.5MHz padding
    lds     YL, usbInputBufOffset   ;[-9,-8,-7] IMPORTANT AVRxt +1 cycle (3 cycles)
    clr     YH                      ;[-6]
    subi    YL, lo8(-(usbRxBuf))    ;[-5]
    sbci    YH, hi8(-(usbRxBuf))    ;[-4]
    mov     r0, x2                  ;[-3] ;[rx loop init]
    sbis    USBIN, USBMINUS         ;[-2] ;we want two bits K (sample 2 cycles too early)
    rjmp    haveTwoBitsK            ;[-1,0]
    pop     YH                      ;[0,1] ;undo the pushes from before
    pop     r0                      ;[2,3]
    rjmp    waitForK                ;[4,5] ;this was not the end of sync, retry
; The entire loop from waitForK until rjmp waitForK above must not exceed two
; bit times (= 26 cycles).

;----------------------------------------------------------------------------
; push more registers and initialize values while we sample the first bits:
;----------------------------------------------------------------------------
haveTwoBitsK:
    push    shift                   ;[1] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    x1                      ;[2] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    x2                      ;[3] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    x3                      ;[4] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    nop2                            ;[5,6] ;IMPORTANT AVRxt added nop2 for timing
    nop2                            ;[7,8] ;IMPORTANT AVRxt added nop2 for timing
    nop2                            ;[9,10] ;IMPORTANT 19.5MHz padding
    ldi     shift, 0xff             ;[11] ;[rx loop init]
    ori     x3, 0xff                ;[12] ;[rx loop init] == ser x3, clear zero flag

    in      x1, USBIN               ;[13] ;<-- sample bit 0 (center of bit 0)
    bst     x1, USBMINUS            ;[14]
    bld     shift, 0                ;[15]
    push    x4                      ;[16] ;== phase ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    cnt                     ;[17] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    nop2                            ;[18,19] ;IMPORTANT AVRxt added nop2 for timing
    ldi     phase, 0                ;[20] ;[rx loop init]
    ldi     cnt, USB_BUFSIZE        ;[21] ;[rx loop init]
    nop2                            ;[22,23] ;IMPORTANT 19.5MHz padding
    rjmp    rxbit1                  ;[24,25]

;----------------------------------------------------------------------------
; Receiver loop (numbers in brackets are cycles within byte, counted from the
; bit 0 sample, when the instruction starts, 13 cycles per bit)
;----------------------------------------------------------------------------
/*
byte oriented operations done during loop:
bit 0: store data
bit 1: SE0 check
bit 2: overflow check
bit 3: catch up
bit 4: rjmp to achieve conditional jump range
bit 5: PLL
bit 6: catch up
bit 7: jump, fixup bitstuff
; 103 [+ 2] cycles
The phase sample is taken 7 cycles after a bit sample, 6 cycles before the
next one (half a bit, just after the nominal edge at 6.5 cycles).
------------------------------------------------------------------
*/
continueWithBit5:
    nop                             ;[064] IMPORTANT 19.5MHz padding
    in      x2, USBIN               ;[065] <-- bit 5
    eor     r0, x2                  ;[066]
    or      phase, r0               ;[067]
    sbrc    phase, USBMINUS         ;[068]
    lpm                             ;[069] optional nop3; modifies r0
    nop                             ;[070] IMPORTANT 19.5MHz padding
    in      phase, USBIN            ;[071] <-- phase
    eor     x1, x2                  ;[072]
    bst     x1, USBMINUS            ;[073]
    bld     shift, 5                ;[074]
    andi    shift, 0x3f             ;[075]
    nop                             ;[076] IMPORTANT 19.5MHz padding
    in      x1, USBIN               ;[077] <-- bit 6
    breq    unstuff5                ;[078] *** unstuff escape
    eor     phase, x1               ;[079]
    eor     x2, x1                  ;[080]
    bst     x2, USBMINUS            ;[081]
    bld     shift, 6                ;[082]
didUnstuff6:
    nop                             ;[083] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[084] <-- phase
    cpi     shift, 0x02             ;[085]
    brlo    unstuff6                ;[086] *** unstuff escape
didUnstuff5:
    nop2                            ;[087]
    nop                             ;[089] IMPORTANT 19.5MHz padding
    in      x2, USBIN               ;[090] <-- bit 7
    eor     x1, x2                  ;[091]
    bst     x1, USBMINUS            ;[092]
    bld     shift, 7                ;[093]
didUnstuff7:
    eor     r0, x2                  ;[094]
    or      phase, r0               ;[095]
    nop                             ;[096] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[097] <-- phase
    nop                             ;[098] IMPORTANT 19.5MHz padding
    cpi     shift, 0x04             ;[099]
    brsh    rxLoop                  ;[100]
unstuff7:
    andi    x3, ~0x80               ;[101]
    ori     shift, 0x80             ;[102]
    in      x2, USBIN               ;[103] <-- sample stuffed bit 7
    nop                             ;[104]
    rjmp    didUnstuff7             ;[105]

unstuff5:
    eor     phase, x1               ;[080]
    andi    x3, ~0x20               ;[081]
    ori     shift, 0x20             ;[082]
    nop                             ;[083] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[084] <-- phase
    mov     x2, x1                  ;[085]
    nop2                            ;[087]
    nop2                            ;[089] IMPORTANT 19.5MHz padding
    in      x1, USBIN               ;[090] <-- bit 6
    eor     r0, x1                  ;[091]
    or      phase, r0               ;[092]
    eor     x2, x1                  ;[093]
    bst     x2, USBMINUS            ;[094]
    bld     shift, 6                ;[095] no need to check bitstuffing, we just had one
    nop                             ;[096] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[097] <-- phase
    rjmp    didUnstuff5             ;[098]

unstuff6:
    andi    x3, ~0x40               ;[088]
    nop                             ;[089] IMPORTANT 19.5MHz padding
    in      x1, USBIN               ;[090] <-- bit 6 again
    ori     shift, 0x40             ;[091]
    nop2                            ;[092]
    rjmp    didUnstuff6             ;[094]

rxLoop:
    eor     x3, shift           ;reconstruct: x3 is 0 at bit locations we changed, 1 at others
    in      x1, USBIN               ;[000] <-- bit 0
    st      y+, x3                  ;[001] IMPORTANT AVRxt -1 cycle (1 cycle)
    nop                             ;[002] IMPORTANT AVRxt added nop for timing
    eor     r0, x1                  ;[003]
    or      phase, r0               ;[004]
    eor     x2, x1                  ;[005]
    nop                             ;[006] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[007] <-- phase
    ser     x3                      ;[008]
    bst     x2, USBMINUS            ;[009]
    bld     shift, 0                ;[010]
    andi    shift, 0xf9             ;[011]
    nop                             ;[012] IMPORTANT 19.5MHz padding
rxbit1:
    in      x2, USBIN               ;[013] <-- bit 1
    breq    unstuff0                ;[014] *** unstuff escape
    andi    x2, USBMASK             ;[015] SE0 check for bit 1
didUnstuff0:                    ;Z only set if we detected SE0 in bitstuff
    breq    nse0                    ;[016]
    eor     r0, x2                  ;[017]
    or      phase, r0               ;[018]
    nop                             ;[019] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[020] <-- phase
    eor     x1, x2                  ;[021]
    bst     x1, USBMINUS            ;[022]
    bld     shift, 1                ;[023]
    andi    shift, 0xf3             ;[024]
    nop                             ;[025] IMPORTANT 19.5MHz padding
didUnstuff1:
    in      x1, USBIN               ;[026] <-- bit 2
    breq    unstuff1                ;[027] *** unstuff escape
    eor     r0, x1                  ;[028]
    or      phase, r0               ;[029]
    subi    cnt, 1                  ;[030] overflow check
    brcs    nOverflow               ;[031]
    nop                             ;[032] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[033] <-- phase
    eor     x2, x1                  ;[034]
    bst     x2, USBMINUS            ;[035]
    bld     shift, 2                ;[036]
    andi    shift, 0xe7             ;[037]
    nop                             ;[038] IMPORTANT 19.5MHz padding
didUnstuff2:
    in      x2, USBIN               ;[039] <-- bit 3
    breq    unstuff2                ;[040] *** unstuff escape
    eor     r0, x2                  ;[041]
    or      phase, r0               ;[042]
    eor     x1, x2                  ;[043]
    bst     x1, USBMINUS            ;[044]
    nop                             ;[045] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[046] <-- phase
    bld     shift, 3                ;[047]
    andi    shift, 0xcf             ;[048]
didUnstuff3:
    breq    unstuff3                ;[049] *** unstuff escape
    nop2                            ;[051] IMPORTANT 19.5MHz padding
    in      x1, USBIN               ;[052] <-- bit 4
    eor     x2, x1                  ;[053]
    bst     x2, USBMINUS            ;[054]
    bld     shift, 4                ;[055]
didUnstuff4:
    eor     r0, x1                  ;[056]
    or      phase, r0               ;[057]
    nop                             ;[058] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[059] <-- phase
    andi    shift, 0x9f             ;[060]
    breq    unstuff4                ;[061] *** unstuff escape
    rjmp    continueWithBit5        ;[062]

; the avr branch instructions allow an offset of +63 instructions only, so we
; need these local copies of se0 and overflow
nse0:
    rjmp    se0
nOverflow:
    rjmp    overflow

unstuff0:
    eor     r0, x2                  ;[016]
    or      phase, r0               ;[017]
    andi    x2, USBMASK             ;[018] check for SE0
    nop                             ;[019] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[020] <-- phase
    breq    nse0                    ;[021] stuffed bit is SE0: end of packet
    andi    x3, ~0x01               ;[022]
    ori     shift, 0x01             ;[023]
    mov     x1, x2                  ;[024] mov existing sample
    nop                             ;[025] IMPORTANT 19.5MHz padding
    in      x2, USBIN               ;[026] <-- bit 1 again
    rjmp    didUnstuff0             ;[027]

unstuff1:
    eor     r0, x1                  ;[029]
    or      phase, r0               ;[030]
    andi    x3, ~0x02               ;[031]
    nop                             ;[032] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[033] <-- phase
    ori     shift, 0x02             ;[034]
    mov     x2, x1                  ;[035]
    nop                             ;[036] IMPORTANT 19.5MHz padding
    rjmp    didUnstuff1             ;[037]

unstuff2:
    eor     r0, x2                  ;[042]
    or      phase, r0               ;[043]
    andi    x3, ~0x04               ;[044]
    nop                             ;[045] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[046] <-- phase
    ori     shift, 0x04             ;[047]
    mov     x1, x2                  ;[048]
    nop                             ;[049] IMPORTANT 19.5MHz padding
    rjmp    didUnstuff2             ;[050]

unstuff3:
    nop                             ;[051] IMPORTANT 19.5MHz padding
    in      x2, USBIN               ;[052] <-- bit 3 again
    eor     r0, x2                  ;[053]
    or      phase, r0               ;[054]
    andi    x3, ~0x08               ;[055]
    ori     shift, 0x08             ;[056]
    nop2                            ;[058] IMPORTANT 19.5MHz padding
    in      r0, USBIN               ;[059] <-- phase
    rjmp    didUnstuff3             ;[060]

unstuff4:
    andi    x3, ~0x10               ;[063]
    nop                             ;[064] IMPORTANT 19.5MHz padding
    in      x1, USBIN               ;[065] <-- bit 4 again
    ori     shift, 0x10             ;[066]
    rjmp    didUnstuff4             ;[067]



macro POP_STANDARD ; 16 cycles
    pop     cnt
    pop     x4
    pop     x3
    pop     x2
    pop     x1
    pop     shift
    pop     YH
    pop     r0
    endm
macro POP_RETI     ; 5 cycles
    pop     YL
    out     SREG, YL
    pop     YL
    endm

#include "asmcommon.inc"


; USB spec says:
; idle = J
; J = (D+ = 0), (D- = 1)
; K = (D+ = 1), (D- = 0)
; Spec allows 7.5 bit times from EOP to SOP for replies

bitstuff7:
    eor     x1, x4          ;[6]
    ldi     x2, 0           ;[7]
    nop2                    ;[8,9] C is zero (brcc)
    rjmp    didStuff7       ;[10,11]

bitstuffN:
    eor     x1, x4          ;[5]
    ldi     x2, 0           ;[6]
    lpm                     ;[7,8,9] 3 cycle NOP, modifies r0
    nop2                    ;[10,11] IMPORTANT 19.5MHz padding
    out     USBOUT, x1      ;[12] <-- out
    rjmp    didStuffN       ;[0,1]

#define bitStatus   x3

sendNakAndReti:
    ldi     cnt, USBPID_NAK ;[-19]
    rjmp    sendCntAndReti  ;[-18]
sendAckAndReti:
    ldi     cnt, USBPID_ACK ;[-17]
sendCntAndReti:

	;IMPORTANT only works on AVRe
    ;mov     r0, cnt         ;[-16]
    ;ldi     YL, 0           ;[-15] R0 address is 0
    ;ldi     YH, 0           ;[-14]
    ;ldi     cnt, 2          ;[-13]

	;IMPORTANT this works on AVRxt
    out     GPIO_REG1, cnt     ;[-16]
    ldi     YL, lo8(GPIO_REG1) ;[-15] only on AVRe is R0 address is 0, so we use GPIO_REG1 for AVRxt
    ldi     YH, hi8(GPIO_REG1) ;[-14]
    ldi     cnt, 2             ;[-13] 
    
;   rjmp    usbSendAndReti      fallthrough

;usbSend:
;pointer to data in 'Y'
;number of bytes in 'cnt' -- including sync byte [range 2 ... 12]
;uses: x1...x4, shift, cnt, Y
;Numbers in brackets are time since first bit of sync pattern is sent
usbSendAndReti:             ; 12 cycles until SOP
    in      x2, USBDDR      ;[-12]
    ori     x2, USBMASK     ;[-11]
    sbi     USBOUT, USBMINUS;[-10] prepare idle state; D+ and D- must have been 0 (no pullups) ;IMPORTANT AVRxt -1 cycle (1 cycle)
    nop                     ;[-9]  ;IMPORTANT AVRxt added nop for timing
    in      x1, USBOUT      ;[-8] port mirror for tx loop
    out     USBDDR, x2      ;[-7] <- acquire bus
; need not init x2 (bitstuff history) because sync starts with 0
    ldi     x4, USBMASK     ;[-6] exor mask
    ldi     shift, 0x80     ;[-5] sync byte is first byte sent
    ldi     bitStatus, 0xff ;[-4] init bit loop counter, works for up to 12 bytes
byteloop:
bitloop:
    sbrs    shift, 0        ;[10] [-3]
    eor     x1, x4          ;[11] [-2]
    out     USBOUT, x1      ;[12] [-1] <-- out
    ror     shift           ;[0]
    ror     x2              ;[1]
didStuffN:
    cpi     x2, 0xfc        ;[2]
    brcc    bitstuffN       ;[3]
    nop                     ;[4]
    nop2                    ;[5,6] IMPORTANT 19.5MHz padding
    subi    bitStatus, 37   ;[7] 256 / 7 ~=~ 37
    brcc    bitloop         ;[8] when we leave the loop, bitStatus has almost the initial value
    sbrs    shift, 0        ;[9]
    eor     x1, x4          ;[10]
    ror     shift           ;[11]
didStuff7:
    out     USBOUT, x1      ;[12] <-- out
    ror     x2              ;[0]
    nop2                    ;[1,2] IMPORTANT 19.5MHz padding
    cpi     x2, 0xfc        ;[3]
    brcc    bitstuff7       ;[4]
    ld      shift, y+       ;[5,6]
    dec     cnt             ;[7]
    brne    byteloop        ;[8,9]
;make SE0:
    cbr     x1, USBMASK     ;[9] prepare SE0 [spec says EOP may be 25 to 30 cycles]
    in      x2, usbNewDeviceAddr;[10] ;IMPORTANT was lds 2 cycles on AVRe, now "in" 1 cycle on AVRxt and usbNewDeviceAddr is GPIO_GPIOR0
    nop                     ;[11] ;IMPORTANT added nop for AVRxt & AVRxm 
    lsl     x2              ;[12] we compare with left shifted address
    out     USBOUT, x1      ;[13] <-- out SE0 -- from now 2 bits = 26 cycles until bus idle
;2006-03-06: moved transfer of new address to usbDeviceAddr from C-Code to asm:
;set address only after data packet was sent, not after handshake

	;IMPORTANT this only works on AVRe
    ;subi    YL, 2           ;[0] Only assign address on data packets, not ACK/NAK in r0
    ;sbci    YH, 0           ;[1]

    ;IMPORTANT AVRxt general-purpose register file has its own separate address space, does NOT map to 0x00 as AVRe does
    subi    YL, lo8(GPIO_REG1 + 2)    ;[0] Only assign address on data packets, not ACK/NAK in GPIO_REG1
    sbci    YH, hi8(GPIO_REG1 + 2)    ;[1]
    
    breq    skipAddrAssign  ;[2]
    sts     usbDeviceAddr, x2; if not skipped: SE0 is one cycle longer
skipAddrAssign:
;end of usbDeviceAddress transfer
    ldi     x2, 1<<USB_INTR_PENDING_BIT;[4] int0 occurred during TX -- clear pending flag
    USB_STORE_PENDING(x2)   ;[5]
    ori     x1, USBIDLE     ;[6]
    in      x2, USBDDR      ;[7]
    cbr     x2, USBMASK     ;[8] set both pins to input
    mov     x3, x1          ;[9]
    cbr     x3, USBMASK     ;[10] configure no pullup on both pins
    nop                     ;[11] IMPORTANT 19.5MHz padding, SE0 now 28 cycles (about 1.44 us)
    ldi     x4, 5           ;[12]
se0Delay:
    dec     x4              ;[13] [16] [19] [22] [25]
    brne    se0Delay        ;[14] [17] [20] [23] [26]
    out     USBOUT, x1      ;<-- out J (idle) -- end of SE0 (EOP signal)
    out     USBDDR, x2      ;<-- release bus now
    out     USBOUT, x3      ;<-- ensure no pull-up resistors are active
    rjmp    doReturn
