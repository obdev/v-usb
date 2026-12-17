/* Name: usbdrvasm24-xt.inc
 * Project: AVRxt V-USB, virtual USB port for Atmel's(r) AVR(r) AVRxt microcontrollers
 * Author: 12oClocker
 * Based on code from Christian Starkjohann 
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
This is the AVTxt 24 MHz version of the asssembler part of the USB driver. It
requires a 24 MHz crystal (not a ceramic resonator and not a calibrated RC
oscillator).

See usbdrv.h for a description of the entire driver.

Since almost all of this code is timing critical, don't change unless you
really know what you are doing! Many parts require not only a maximum number
of CPU cycles, but even an exact number of cycles!

New design...
This 24MHz code uses one shared receive loop with a counter for bit stuffing,
instead of eight unrolled bits and eight unstuff handlers. It cuts the code
about in half. One loop for bits 0 to 6, a short path for bit 7, and one
shared unstuff handler. It also replaces the separate PID loop.
*/


;max stack usage: [ret(2), YL, SREG, YH, [sofError], bitcnt(x5), shift, x1, x2, x3, x4, cnt, ZL, ZH] = 14 bytes
;nominal frequency: 24 MHz -> 16 cycles per bit
; Numbers in brackets are clocks counted from center of last sync bit
; when instruction starts
;register use in receive loop to receive the data bytes:
; shift assembles the byte currently being received
; x1 holds the D+ and D- line state
; x2 holds the previous line state
; cnt holds the number of bytes left in the receive buffer
; x4 is used as temporary register
; x3 is used for unstuffing: when unstuffing the last received bit is inverted in shift (to prevent further
;    unstuffing calls. In the same time the corresponding bit in x3 is cleared to mark the bit as beening iverted
; zl lower crc value and crc table index
; zh used for crc table accesses



macro POP_STANDARD ; 14 cycles on AVRxt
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

;macro CRC_CLEANUP_AND_CHECK
;   ; the last byte has already been xored with the lower crc byte, we have to do the table lookup and xor
;   ; x3 is the higher crc byte, zl the lower one
;   ldi     ZH, hi8(usbCrcTableHigh);[+1]  get the new high byte from the table
;   lpm     x2, Z                   ;[+2][+3][+4]
;   ldi     ZH, hi8(usbCrcTableLow) ;[+5]  get the new low xor byte from the table
;   lpm     ZL, Z                   ;[+6][+7][+8]
;   eor     ZL, x3                  ;[+7]  xor the old high byte with the value from the table, x2:ZL now holds the crc value
;   cpi     ZL, 0x01                ;[+8]  if the crc is ok we have a fixed remainder value of 0xb001 in x2:ZL (see usb spec)
;   brne    ignorePacket            ;[+9]  detected a crc fault -> packet is ignored and retransmitted by the host
;   cpi     x2, 0xb0                ;[+10]
;   brne    ignorePacket            ;[+11] detected a crc fault -> packet is ignored and retransmitted by the host
;    endm
        

USB_INTR_VECTOR:
;order of registers pushed: YL, SREG, YH, [sofError], x4, shift, x1, x2, x3, x5, cnt, ZL, ZH
    sbi     USB_INTR_PENDING, USB_INTR_PENDING_BIT ;[-28] ;AVRxt AVRxm must clear pending interrupt flag 
    push    YL                  ;[-27] push only what is necessary to sync with edge ASAP ;IMPORTANT AVRxt -1 cycle (1 cycle)
    in      YL, SREG            ;[-26]
    push    YL                  ;[-25] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    push    YH                  ;[-24] ;IMPORTANT AVRxt -1 cycle (1 cycle)
    ldi     YL, 0               ;[-23] ;IMPORTANT I flag stays set on AVRxt, so reset timeout counter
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
;The following code results in a sampling window of < 1/8 bit which meets the spec.
;rept macro means the code physically repeats itself 12 times for 24MHz, for 18MHz it is 9 times
.rept 12                        ;physical code repeat macro, actually writes out the assembly code 12 times
    sbis    USBIN, USBMINUS     ;check for K
    rjmp    foundK              ;3 cycles when we finally rjmp to "foundK"
.endr

#if USB_COUNT_SOF
    lds     YL, usbSofCount ; ;IMPORTANT AVRxt +1 cycle (3 cycles)
    inc     YL
    sts     usbSofCount, YL
#endif  /* USB_COUNT_SOF */
#ifdef USB_SOF_HOOK
    USB_SOF_HOOK
#endif
    rjmp    sofError

foundK:                         ; {3,5} cycles after the falling edge, average 4
; Brackets: cycle where the instruction starts, 0 = center of second K
    push    bitcnt              ;[-20]  (bitcnt is x5)
    lds     YL, usbInputBufOffset ;[-19,-18,-17]
    clr     YH                  ;[-16]
    subi    YL, lo8(-(usbRxBuf));[-15]
    sbci    YH, hi8(-(usbRxBuf));[-14]
    push    shift               ;[-13]
    ldi     shift, 0x40         ;[-12]  marker: falls out after 7 bits
    ldi     bitcnt, 5           ;[-11]  ones left before a stuff bit (sync ended in a 1)
    nop2                        ;[-10,-9]
    nop2                        ;[-8,-7]
    nop2                        ;[-6,-5]
    nop                         ;[-4]
    sbis    USBIN, USBMINUS     ;[-3]   second K?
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
    nop2                        ;[7,8]
    nop2                        ;[9,10]
    nop2                        ;[11,12]
    nop2                        ;[13,14]
    nop                         ;[15]

;----------------------------------------------------------------------------
; receive loop, 16 cycles per bit. Bits 0-6 use bitloop, bit 7 is separate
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
    nop2                        ;[8,9]
    nop2                        ;[10,11]
    nop                         ;[12]
    dec     bitcnt              ;[13] count ones
    brne    bitloop             ;[14,15]
    ldi     x1, 0               ;[15] six ones after bit 0-5
    in      bitcnt, USBIN       ;[0]  sample stuff bit
    rjmp    unstuff             ;[1,2]

rxSe0:                          ; reply turnaround delay, 24 cycles
    ldi     x2, 8
rxSe0Wait:
    dec     x2
    brne    rxSe0Wait
    rjmp    se0

handle0:
    mov     x2, x1              ;[6]
    ldi     bitcnt, 6           ;[7]
    lsr     shift               ;[8]
    brcs    bit7                ;[9]
    nop2                        ;[10,11]
    nop2                        ;[12,13]
    rjmp    bitloop             ;[14,15]

b6checkUnstuff:
    dec     bitcnt              ;[9]
    breq    unstuff6            ;[10]
bit7:
    subi    cnt, 1              ;[11]
    brcs    rxOverflow          ;[12]
    nop2                        ;[13,14]
    nop                         ;[15]
    in      x1, USBIN           ;[0]  sample bit 7
    andi    x1, USBMASK         ;[1]
    cpse    x1, x2              ;[2]
    rjmp    b7handle0           ;[3,4]
    sec                         ;[4]
    ror     shift               ;[5]
    st      y+, shift           ;[6]
    ldi     shift, 0x40         ;[7]
    nop2                        ;[8,9]
    nop2                        ;[10,11]
    nop                         ;[12]
    dec     bitcnt              ;[13]
    brne    bitloop             ;[14,15]
    ldi     x1, 1               ;[15] six ones after bit 7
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
    nop2                        ;[10,11]
    nop2                        ;[12,13]
    rjmp    bitloop             ;[14,15]

unstuff6:                       ; six ones ending at bit 6
    ldi     x1, 0xFF            ;[12]
    nop2                        ;[13,14]
    nop                         ;[15]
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
    nop                         ;[13]
    rjmp    bitloop             ;[14,15]

#include "asmcommon.inc"

; USB spec says:
; idle = J
; J = (D+ = 0), (D- = 1)
; K = (D+ = 1), (D- = 0)
; Spec allows 7.5 bit times from EOP to SOP for replies
; 7.5 bit times is 120 cycles. ...there is plenty of time

sendNakAndReti:
    ldi     x3, USBPID_NAK  ;[-19]
    rjmp    sendX3AndReti   ;[-18,-17]
sendAckAndReti:
    ldi     cnt, USBPID_ACK ;[-18]
sendCntAndReti:
    mov     x3, cnt         ;[-17]
sendX3AndReti:

	;IMPORTANT works only on AVRe
    ;ldi     YL, 20          ;[-15] x3==r20 address is 20
    ;ldi     YH, 0           ;[-14]
    ;ldi     cnt, 2          ;[-13]

	;IMPORTANT AVRxt general-purpose register file has its own separate address space, does NOT map to 0x00 as AVRe does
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
    sbi     USBOUT, USBMINUS;[-10] prepare idle state; D+ and D- must have been 0 (no pullups) ;IMPORTANT AVRxt -1 cycle (1 cycle)
    nop                     ;[-9] ;IMPORTANT added nop for AVTxt
    in      x1, USBOUT      ;[-8] port mirror for tx loop
    out     USBDDR, x2      ;[-7] <- acquire bus
    ldi     x2, 0           ;[-6] init x2 (bitstuff history) because sync starts with 0
    ldi     x4, USBMASK     ;[-5] exor mask
    ldi     shift, 0x80     ;[-4] sync byte is first byte sent
txByteLoop:
    ldi     bitcnt, 0x40    ;[-3]=[13]    binary 01000000
txBitLoop:                  ; the loop sends the first 7 bits of the byte
    sbrs    shift, 0        ;[-2]=[14] if we have to send a 1 don't change the line state
    eor     x1, x4          ;[-1]=[15]
    out     USBOUT, x1      ;[0]
    ror     shift           ;[1]
    ror     x2              ;[2] transfers the last sent bit to the stuffing history
didStuffN:
    nop                     ;[3]
    nop                     ;[4]
    nop2                    ;[5,6]   ;IMPORTANT added nop2 for 24MHz
    nop2                    ;[7,8]   ;IMPORTANT added nop2 for 24MHz
    cpi     x2, 0xfc        ;[9] if we sent six consecutive ones
    brcc    bitstuffN       ;[10]
    lsr     bitcnt          ;[11]
    brne    txBitLoop       ;[12,13] restart the loop while the 1 is still in the bitcount

; transmit bit 7
    sbrs    shift, 0        ;[13]
    eor     x1, x4          ;[14]
didStuff7:
    ror     shift           ;[15]
    out     USBOUT, x1      ;[0] transfer bit 7 to the pins
    ror     x2              ;[1] move the bit into the stuffing history 
    nop2                    ;[2,3]   ;IMPORTANT added nop2 for 24MHz
    nop2                    ;[4,5]   ;IMPORTANT added nop2 for 24MHz
    cpi     x2, 0xfc        ;[6]
    brcc    bitstuff7       ;[7]
    ld      shift, y+       ;[8,9] get next byte to transmit
    dec     cnt             ;[10] decrement byte counter
    brne    txByteLoop      ;[11,12] if we have more bytes start next one
                            
;make SE0:
    cbr     x1, USBMASK     ;[12]       prepare SE0 [2 bits = 32 cycles]
    in      x2, usbNewDeviceAddr;[13] ;IMPORTANT was lds 2 cycles on AVRe, now "in" 1 cycle on AVRxt and usbNewDeviceAddr is GPIO_GPIOR0
    nop                     ;[14]    ;IMPORTANT added nop for AVRxt
    lsl     x2              ;[15]       we compare with left shifted address
    out     USBOUT, x1      ;[0]        <-- out SE0 -- from now 2 bits = 32 cycles until bus idle
    
    ;IMPORTANT for AVRe only
    ;subi    YL, 20 + 2      ;[1]        Only assign address on data packets, not ACK/NAK in x3
    ;sbci    YH, 0           ;[2]

	;IMPORTANT AVRxt general-purpose register file has its own separate address space, does NOT map to 0x00 as AVRe does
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
    ldi     x4, 7           ;[12]
se0Delay:
    dec     x4              ;[13] ... [31]
    brne    se0Delay        ;[14] ... [31,32]
    out     USBOUT, x1      ;[33] <-- out J (idle) -- end of SE0 (EOP signal)
    out     USBDDR, x2      ;[34] <-- release bus now
    out     USBOUT, x3      ;[35] <-- ensure no pull-up resistors are active
    rjmp    doReturn

bitstuffN:
    eor     x1, x4          ;[12] generate a zero
    ldi     x2, 0           ;[13] reset the bit stuffing history
    nop2                    ;[14,15]
    out     USBOUT, x1      ;[0] <-- send the stuffing bit
    rjmp    didStuffN       ;[1,2]

bitstuff7:
    eor     x1, x4          ;[9]
    ldi     x2, 0           ;[10] reset bit stuffing history
    clc                     ;[11] fill a zero into the shift register
    rol     shift           ;[12] compensate for ror shift at branch destination
    rjmp    didStuff7       ;[13,14]

