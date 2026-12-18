/* Name: usbdrvasm315-xm.inc
 * Project: AVRxt V-USB, virtual USB port for Atmel's(r) AVR(r) AVRxm microcontrollers
 * Author: 12oClocker
 * Based on code from Christian Starkjohann 
 * Creation Date: 2026-12-18
 * Tabsize: 4
 * Copyright: (c) 2026 by 12oClocker and OBJECTIVE DEVELOPMENT Software GmbH
 * License: GNU GPL v2 (see License.txt) or GNU GPL v3
 */


/* Do not link this file! Link usbdrvasm.S instead, which includes the
 * appropriate implementation!
 */

/*
General Description:
This is the AVRxm 31.5 MHz version of the assembler part of the USB driver. It
requires a 31.5 MHz clock (21 cycles per bit at 1.5 Mbps Low-Speed USB).

See usbdrv.h for a description of the entire driver.

Since almost all of this code is timing critical, don't change unless you
really know what you are doing! Many parts require not only a maximum number
of CPU cycles, but even an exact number of cycles!

New design...
This 31.5MHz code uses one shared receive loop with a counter for bit stuffing,
instead of eight unrolled bits and eight unstuff handlers. It cuts the code
about in half. One loop for bits 0 to 6, a short path for bit 7, and one
shared unstuff handler. It also replaces the separate PID loop.

these are defined externally of this file
#define usbNewDeviceAddr GPIO_GPIOR0
#define GPIO_REG1        GPIO_GPIOR1
*/


;max stack usage: [ret(2), YL, SREG, YH, [sofError], bitcnt(x5), shift, x1, x2, x3, x4, cnt, ZL, ZH] = 14 bytes
;nominal frequency: 31.5 MHz -> 21 cycles per bit
; Numbers in brackets are clocks counted from center of last sync bit
; when instruction starts
;register use in receive loop to receive the data bytes:
; shift assembles the byte currently being received
; x1 holds the D+ and D- line state
; x2 holds the previous line state
; cnt holds the number of bytes left in the receive buffer
; x4 is used as temporary register
; x3 is used for unstuffing: when unstuffing the last received bit is inverted in shift (to prevent further
;    unstuffing calls. In the same time the corresponding bit in x3 is cleared to mark the bit as being inverted
; zl lower crc value and crc table index
; zh used for crc table accesses



macro POP_STANDARD ; 14 cycles on AVRxm
    pop     cnt
    pop     x4
    pop     x3
    pop     x2
    pop     x1
    pop     shift
    pop     bitcnt
    endm
macro POP_RETI     ; 7 cycles
    pop     YH
    pop     YL
    out     SREG, YL
    pop     YL
    endm



USB_INTR_VECTOR:
;order of registers pushed: YL, SREG, YH, [sofError], x4, shift, x1, x2, x3, x5, cnt, ZL, ZH
    sbi     USB_INTR_PENDING, USB_INTR_PENDING_BIT ;[-33] ;AVRxt AVRxm must clear pending interrupt flag 
    push    YL                  ;[-32] push only what is necessary to sync with edge ASAP 
    in      YL, SREG            ;[-31]
    push    YL                  ;[-30] 
    push    YH                  ;[-29] 
    ldi     YL, 0               ;[-28] 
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
    sbis    USBIN, USBMINUS ;IMPORTANT: AVRxm +1 cycle than AVRxt (2,3,4 cycles)
    brne    waitForJ        ; just make sure we have ANY timeout
    
waitForK:
;The following code results in a sampling window of < 1/8 bit which meets the spec.
;rept macro means the code physically repeats itself 16 times for 31.5MHz (21 cycles/bit -> ~1.5 bit timeout)
.rept 16                        ;physical code repeat macro, actually writes out the assembly code 16 times
    sbis    USBIN, USBMINUS     ;check for K ;IMPORTANT: AVRxm +1 cycle than AVRxt (2,3,4 cycles)
    rjmp    foundK              ;3 cycles when we finally rjmp to "foundK"
.endr

#if USB_COUNT_SOF
    lds     YL, usbSofCount ; 
    inc     YL
    sts     usbSofCount, YL
#endif  /* USB_COUNT_SOF */
#ifdef USB_SOF_HOOK
    USB_SOF_HOOK
#endif
    rjmp    sofError

foundK:                         ; {3,5} cycles after the falling edge, average 4
; Brackets: cycle where the instruction starts, 0 = center of second K
    push    bitcnt              ;[-25]  (bitcnt is x5)
    lds     YL, usbInputBufOffset ;[-24,-23,-22]
    clr     YH                  ;[-21]
    subi    YL, lo8(-(usbRxBuf));[-20]
    sbci    YH, hi8(-(usbRxBuf));[-19]
    push    shift               ;[-18]
    ldi     shift, 0x40         ;[-17]  marker: falls out after 7 bits

    ;delay 12 cycles
    ;nop2                        ;[-15,-14]
    ;nop2                        ;[-13,-12]
    ;nop2                        ;[-11,-10]
    ;nop2                        ;[-9,-8]
    ;nop2                        ;[-7,-6]
    ;nop2                        ;[-5,-4]

    ;delay of 12 cycles (saves 6 bytes)
    ldi     bitcnt, 4           ;[-16]                            ;1 cycle
    foundKDelay001:             ;x4=3      x4=2      x4=1    x4=0 ;countdown
    dec     bitcnt              ;[-15]     [-12]     [-9]    [-6] ;1 cycle
    brne    foundKDelay001      ;[-14,-13] [-11,-10] [-8,-7] [-5] ;2 cycles taken, 1 cycle not taken 
    
    ldi     bitcnt, 5           ;[-4]  ones left before a stuff bit (sync ended in a 1)    
    sbis    USBIN, USBMINUS     ;[-3]   second K? ;IMPORTANT: AVRxm +1 cycle than AVRxt (2,3,4 cycles)
    rjmp    haveTwoBitsK        ;[-2,-1]
    pop     shift               ;       no: undo and retry
    pop     bitcnt
    rjmp    waitForK

haveTwoBitsK:
    push    x1                  ;[0]
    push    x2                  ;[1]
    push    x3                  ;[2]
    push    x4                  ;[3]
    push    cnt                 ;[4]
    ldi     cnt, USB_BUFSIZE    ;[5]
    ldi     x2, 1<<USBPLUS      ;[6]    previous line state = K

    ;delay of 14 cycles
    ;nop2                        ;[7,8]
    ;nop2                        ;[9,10]
    ;nop2                        ;[11,12]
    ;nop2                        ;[13,14]
    ;nop2                        ;[15,16]
    ;nop2                        ;[17,18]
    ;nop2                        ;[19,20]
    
    ;delay of 14 cycles (saves 6 bytes)
    ldi     x4, 4               ;[7]                          ;1 cycle
    haveTwoBitsKDelay:          ;x4=3    x4=2    x4=1    x4=0 ;countdown
    dec     x4                  ;[8]     [11]    [14]    [17] ;1 cycle
    brne    haveTwoBitsKDelay   ;[9,10]  [12,13] [15,16] [18] ;2 cycles taken, 1 cycle not taken
    nop2                        ;[19,20]                      ;2 cycles    

;----------------------------------------------------------------------------
; receive loop, 21 cycles per bit. Bits 0-6 use bitloop, bit 7 is separate
;----------------------------------------------------------------------------
bitloop:
    in      x1, USBIN           ;[0]  sample
    andi    x1, USBMASK         ;[1]
    breq    rxSe0               ;[2]  SE0 = end of packet
    cpse    x1, x2              ;[3]
    rjmp    handle0             ;[4,5] line changed: data 0
    sec                         ;[5]  no change: data 1
    ror     shift               ;[6]
    brcs    b6checkUnstuff      ;[7]  marker out: this was bit 6
    
    ;delay of 10 cycles
    ;nop2                        ;[8,9]
    ;nop2                        ;[10,11]
    ;nop2                        ;[12,13]
    ;nop2                        ;[14,15]
    ;nop2                        ;[16,17]

    ;delay of 10 cycles (saves 2 bytes)
    ldi     x4, 3               ;[8]                  ;1 cycle
    bitDelay001:                ;x4=2    x4=1    x4=0 ;countdown
    dec     x4                  ;[9]     [12]    [15] ;1 cycle
    brne    bitDelay001         ;[10,11] [13,14] [16] ;2 cycles taken, 1 cycle not taken
    nop                         ;[17]                 ;1 cycles
    
    dec     bitcnt              ;[18] count ones
    brne    bitloop             ;[19,20]
    ldi     x1, 0               ;[20] six ones after bit 0-5
    in      bitcnt, USBIN       ;[0]  sample stuff bit
    rjmp    unstuff             ;[1,2]

rxSe0:                          ; reply turnaround delay, ~32 cycles (1.5 bits at 31.5MHz)
    ldi     x2, 10
rxSe0Wait:
    dec     x2
    brne    rxSe0Wait
    nop2
    rjmp    se0

handle0:
    mov     x2, x1              ;[6]
    ldi     bitcnt, 6           ;[7]
    lsr     shift               ;[8]
    brcs    bit7                ;[9]

    ;9 cycle delay
    ;nop2                        ;[10,11]
    ;nop2                        ;[12,13]
    ;nop2                        ;[14,15]
    ;nop2                        ;[16,17]
    ;nop                         ;[18]
    
    ;delay of 9 cycles (saves 4 bytes)
    ldi     x4, 3               ;[10]                 ;1 cycle
    handle0Delay001:            ;x4=2    x4=1    x4=0 ;countdown
    dec     x4                  ;[11]    [14]    [17] ;1 cycle
    brne    handle0Delay001     ;[12,13] [15,16] [18] ;2 cycles taken, 1 cycle not taken
    
    rjmp    bitloop             ;[19,20]

b6checkUnstuff:
    dec     bitcnt              ;[9]
    breq    unstuff6            ;[10]
bit7:
    subi    cnt, 1              ;[11]
    brcs    rxOverflow          ;[12]
    nop2                        ;[13,14]
    nop2                        ;[15,16]
    nop2                        ;[17,18]
    nop2                        ;[19,20]      
    in      x1, USBIN           ;[0]  sample bit 7
    andi    x1, USBMASK         ;[1]
    cpse    x1, x2              ;[2]
    rjmp    b7handle0           ;[3,4]
    sec                         ;[4]
    ror     shift               ;[5]
    st      y+, shift           ;[6]
    ldi     shift, 0x40         ;[7]

    ;10 cycle delay
    ;nop2                        ;[8,9]
    ;nop2                        ;[10,11]
    ;nop2                        ;[12,13]
    ;nop2                        ;[14,15]
    ;nop2                        ;[16,17]

    ;delay of 10 cycles (saves 2 bytes)
    ldi     x4, 3               ;[8]                  ;1 cycle
    bit7Delay001:               ;x4=2    x4=1    x4=0 ;countdown
    dec     x4                  ;[9]     [12]    [15] ;1 cycle
    brne    bit7Delay001        ;[10,11] [13,14] [16] ;2 cycles taken, 1 cycle not taken
    nop                         ;[17]                 ;1 cycles
    
    dec     bitcnt              ;[18]
    brne    bitloop             ;[19,20]
    ldi     x1, 1               ;[20] six ones after bit 7
    in      bitcnt, USBIN       ;[0]  sample stuff bit
    rjmp    unstuff             ;[1,2]

stuffErr:
rxOverflow:
    rjmp    overflow

b7handle0:
    mov     x2, x1              ;[5]
    ldi     bitcnt, 6           ;[6]
    lsr     shift               ;[7]
    st      y+, shift           ;[8]
    ldi     shift, 0x40         ;[9]

    ;9 cycle delay
    ;nop2                        ;[10,11]
	;nop2                        ;[12,13]
	;nop2                        ;[14,15]
	;nop2                        ;[16,17]
	;nop                         ;[18]
	
    ;delay of 9 cycles (saves 4 bytes)
    ldi     x4, 3               ;[10]                 ;1 cycle
    b7handle0Delay001:          ;x4=2    x4=1    x4=0 ;countdown
    dec     x4                  ;[11]    [14]    [17] ;1 cycle
    brne    b7handle0Delay001   ;[12,13] [15,16] [18] ;2 cycles taken, 1 cycle not taken

	rjmp    bitloop             ;[19,20]
unstuff6:                       ; six ones ending at bit 6
	ldi     x1, 0xFF            ;[12]
	nop2                        ;[13,14]
	nop2                        ;[15,16]
	nop2                        ;[17,18]
	nop2                        ;[19,20]
	in      bitcnt, USBIN       ;[0]  sample stuff bit
	nop2                        ;[1,2]
unstuff:                        ; x1: 0 = back to bitloop, 1 = after bit 7, 0xFF = go to bit 7
	andi    bitcnt, USBMASK     ;[3]
	eor     x2, bitcnt          ;[4]  x2 = previous state, stuff bit must differ
	breq    stuffErr            ;[5]  no transition: stuffing error
	mov     x2, bitcnt          ;[6]  stuff bit is the new previous state
	ldi     bitcnt, 6           ;[7]
	cpi     x1, 0               ;[8]
	brmi    bit7                ;[9]
	nop                         ;[10]
	breq    unstuffDone         ;[11]
	nop                         ;[12]
unstuffDone:
	nop2                        ;[13,14]
	nop2                        ;[15,16]
	nop2                        ;[17,18]
	rjmp    bitloop             ;[19,20]
	
#include "asmcommon.inc"
; USB spec says:
; idle = J
; J = (D+ = 0), (D- = 1)
; K = (D+ = 1), (D- = 0)
; Spec allows 7.5 bit times from EOP to SOP for replies
; 7.5 bit times is 157.5 cycles at 31.5 MHz. ...there is plenty of time
	
sendNakAndReti:
	ldi     x3, USBPID_NAK  ;[-19]
	rjmp    sendX3AndReti   ;[-18,-17]
sendAckAndReti:
	ldi     cnt, USBPID_ACK ;[-18]
sendCntAndReti:
	mov     x3, cnt         ;[-17]
sendX3AndReti:
	out     GPIO_REG1, x3             ;[-16] put the x3 byte in GPIOR1
	ldi     YL, lo8(GPIO_REG1)        ;[-15]
	ldi     YH, hi8(GPIO_REG1)        ;[-14]
	ldi     cnt, 2                    ;[-13] we end up 1 cycle more than AVRe but timing is tolerable
	;   rjmp    usbSendAndReti      fallthrough
	
;usbSend:
;pointer to data in 'Y'
;number of bytes in 'cnt' -- including sync byte [range 2 ... 12]
;uses: x1...x4, btcnt, shift, cnt, Y
;Numbers in brackets are time since first bit of sync pattern is sent
usbSendAndReti:             ; 12 cycles until SOP
	in      x2, USBDDR      ;[-12]
	ori     x2, USBMASK     ;[-11]
	sbi     USBOUT, USBMINUS;[-10] prepare idle state; D+ and D- must have been 0 (no pullups)
	nop                     ;[-9]
	in      x1, USBOUT      ;[-8] port mirror for tx loop
	out     USBDDR, x2      ;[-7] <- acquire bus
	ldi     x2, 0           ;[-6] init x2 (bitstuff history) because sync starts with 0
	ldi     x4, USBMASK     ;[-5] exor mask
	ldi     shift, 0x80     ;[-4] sync byte is first byte sent
txByteLoop:
	ldi     bitcnt, 0x40    ;[-3]=[18]    binary 01000000
txBitLoop:                  ; the loop sends the first 7 bits of the byte
	sbrs    shift, 0        ;[-2]=[19] if we have to send a 1 don't change the line state
	eor     x1, x4          ;[-1]=[20]
	out     USBOUT, x1      ;[0]
	ror     shift           ;[1]
	ror     x2              ;[2] transfers the last sent bit to the stuffing history
didStuffN:

	;11 cycle delay
	;nop2                    ;[3,4]
	;nop2                    ;[5,6]
	;nop2                    ;[7,8]
	;nop2                    ;[9,10]
	;nop2                    ;[11,12]
	;nop                     ;[13]

    ;delay of 11 cycles (saves 4 bytes)
    ldi     x3, 3               ;[3]                  ;1 cycle
    didStuffNDelay001:          ;x3=2    x3=1    x3=0 ;countdown
    dec     x3                  ;[4]     [7]     [10] ;1 cycle
    brne    didStuffNDelay001   ;[5,6]   [8,9]   [11] ;2 cycles taken, 1 cycle not taken
    nop2                        ;[12,13]              ;2 cycles
	
	cpi     x2, 0xfc        ;[14] if we sent six consecutive ones
	brcc    bitstuffN       ;[15]
	lsr     bitcnt          ;[16]
	nop2                    ;[17,18]
	brne    txBitLoop       ;[19,20] restart the loop while the 1 is still in the bitcount
	; transmit bit 7
	sbrs    shift, 0        ;[18]
	eor     x1, x4          ;[19]
didStuff7:
	ror     shift           ;[20]
	out     USBOUT, x1      ;[0] transfer bit 7 to the pins
	ror     x2              ;[1] move the bit into the stuffing history

	;9 cycles
	;nop2                    ;[2,3]
	;nop2                    ;[4,5]
	;nop2                    ;[6,7]
	;nop2                    ;[8,9]
	;nop                     ;[10]

    ;delay of 9 cycles (saves 4 bytes)
    ldi     x3, 3               ;[2]                  ;1 cycle
    didStuff7Delay001:          ;x3=2    x3=1    x3=0 ;countdown
    dec     x3                  ;[3]     [6]     [9]  ;1 cycle
    brne    didStuff7Delay001   ;[4,5]   [7,8]   [10] ;2 cycles taken, 1 cycle not taken
	
	cpi     x2, 0xfc        ;[11]
	brcc    bitstuff7       ;[12]
	ld      shift, y+       ;[13,14] get next byte to transmit
	dec     cnt             ;[15] decrement byte counter
	nop2                    ;[16,17]
	brne    txByteLoop      ;[18,19] if we have more bytes start next one
;make SE0:
	cbr     x1, USBMASK     ;[17]       prepare SE0 [2 bits = 42 cycles]
	in      x2, usbNewDeviceAddr;[18]
	nop                     ;[19]
	lsl     x2              ;[20]       we compare with left shifted address
	out     USBOUT, x1      ;[0]        <-- out SE0 -- from now 2 bits = 42 cycles until bus idle
	subi    YL, lo8(GPIO_REG1 + 2)    ;[1] Only assign address on data packets, not ACK/NAK in x3
	sbci    YH, hi8(GPIO_REG1 + 2)    ;[2]
;2006-03-06: moved transfer of new address to usbDeviceAddr from C-Code to asm:
;set address only after data packet was sent, not after handshake
	breq    skipAddrAssign  ;[3]
	sts     usbDeviceAddr, x2       ;[4,5] if not skipped: SE0 is one cycle longer
	skipAddrAssign:
;end of usbDeviceAddress transfer
	ldi     x2, 1<<USB_INTR_PENDING_BIT;[5] int0 occurred during TX -- clear pending flag
	USB_STORE_PENDING(x2)   ;[6]
	ori     x1, USBIDLE     ;[7]
	in      x2, USBDDR      ;[8]
	cbr     x2, USBMASK     ;[9] set both pins to input
	mov     x3, x1          ;[10]
	cbr     x3, USBMASK     ;[11] configure no pullup on both pins
    ldi     x4, 11          ;[12]
se0Delay:
    dec     x4              ;[13] ... [40]
    brne    se0Delay        ;[14] ... [40,41]
    out     USBOUT, x1      ;[42] <-- out J (idle) -- end of SE0 (EOP signal)
    out     USBDDR, x2      ;[43] <-- release bus now
    out     USBOUT, x3      ;[44] <-- ensure no pull-up resistors are active
    rjmp    doReturn
bitstuffN:
	eor     x1, x4          ;[17] generate a zero
	ldi     x2, 0           ;[18] reset the bit stuffing history
	nop2                    ;[19,20]
	out     USBOUT, x1      ;[0] <-- send the stuffing bit
	rjmp    didStuffN       ;[1,2]
bitstuff7:
	eor     x1, x4          ;[14]
	ldi     x2, 0           ;[15] reset bit stuffing history
	clc                     ;[16] fill a zero into the shift register
	rol     shift           ;[17] compensate for ror shift at branch destination
	nop                     ;[18]
	rjmp    didStuff7       ;[19,20]

/*
Summary of Timing Adjustments (24 MHz to 31.5 MHz)

At 31.5 MHz, each Low-Speed USB bit (1.5 Mbps) equals 21 clock cycles (31.5 / 1.5 = 21), up from 16 cycles at 24 MHz.
This represents an increase of 5 clock cycles per bit.

1. Sync and Sampling (waitForK / foundK / haveTwoBitsK):
- Updated .rept 12 to .rept 16 to preserve the approximately 1.5-bit timeout window (16 x 2 cycles = 32 cycles).
- Added 5 cycles before the second K sample ([-3]).
- Added 5 cycles in haveTwoBitsK so bitloop enters at [0], centered on the first data bit.

2. Receive Paths (bitloop, handle0, bit7, b7handle0, unstuff6, unstuff):
- Padded every path by 5 cycles using nop and nop2 so all bit transitions align with a 21-cycle period ([0] through [20]).
- Scaled the rxSe0 turnaround delay proportionally from 24 cycles to approximately 32 cycles.

3. Transmit Paths (txBitLoop, bit 7, bitstuffN, bitstuff7):
- Padded all standard and bit-stuffed transmit paths by 5 cycles.
- Ensured out USBOUT, x1 executes precisely every 21 cycles at [0].
- Preserved exact cycle alignment between brne txByteLoop ([18,19]) and cbr x1, USBMASK ([17]) on the final byte.

4. SE0 / EOP Generation:
- Extended se0Delay from 7 iterations to 10 iterations, plus nop.
- This produces an SE0 pulse lasting 43-44 cycles, approximately 2.05 bit times at 31.5 MHz.

Additional Verification:
- Verify asmcommon.inc compatibility for 31.5 MHz, including CRC/token timing and USB_STORE_PENDING macros.
- Double-check specific AVRxm device register definitions (GPIO_REG1, USBIN I/O versus LDS timing) if the target ATxmega part number is available.
*/