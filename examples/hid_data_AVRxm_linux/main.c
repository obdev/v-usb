/////////////////////////////////////////////////////////////////////
//
// Author:  12oClocker
// License: GNU GPLv3
// Date:    12-18-2026
// MCU:     ATxmega64A1
//
/////////////////////////////////////////////////////////////////////
//
// The "beginners guide" to Xmega for those coming from tiny/mega is basically:
// DDRx  -> PORTx.DIR
// PINx  -> PORTx.IN
// PORTx -> PORTx.OUT
// xxSET, xxxCLR, xxxTGL options will prevent disturbing other bits
//
// Key AVRxm (XMEGA) differences from AVRxt (tinyAVR 0/1/2):
// - Clock control uses OSC.CTRL, OSC.STATUS, CLK.CTRL, CLK.PSCTRL (not CLKCTRL)
// - Interrupts require enabling PMIC.CTRL (LOLVLEN / MEDLVLEN / HILVLEN) before sei()
// - Timers are TCC0/TCC1/TCD0/TCE0 (not TCA0)
//
/////////////////////////////////////////////////////////////////////

//system includes
#include <avr/pgmspace.h>   //for PROGMEM
#include <inttypes.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <stdlib.h>         //for itoa()
#include <string.h>         //for strlen()
#include <util/delay.h>     //_delay_ms() or _delay_us()
#include <util/atomic.h>
#include <avr/wdt.h>        //watchdog timer
#include <stdio.h>          //snprintf (snprintf uses about 1560 bytes of flash)
#include "defines.h"
#include "usb.h"

// ATxmega32A4U Safe Operating Area (datasheet section 37.1):
// 1.6V -> up to 12 MHz
// 2.7V to 3.6V -> up to 32 MHz (linear derating between 1.6V and 2.7V)
// Note: XMEGA is strictly 1.6V - 3.6V max (not 5V tolerant). Run at 3.3V for 31.5 MHz.

static inline void test_freq_out(void)
{
	// On ATxmega32A4U, PORTC pin 0 (PC0) is TCC0 OC0A output
	PORTC.DIRSET = PIN0_bm;
	// Generate max frequency = F_CPU / 2 (15.75 MHz when F_CPU = 31.5 MHz)
	TCC0.CNT   = 0;
	TCC0.PER   = 0; // Top = 0 -> toggles every tick -> F_CPU / 2
	TCC0.CTRLB = TC_WGMODE_FRQ_gc | TC0_CCAEN_bm;
	TCC0.CTRLA = TC_CLKSEL_DIV1_gc;
	while(1);
}

static inline void use_ext_clk(void)
{
	// Configure external crystal (12-16 MHz) or external clock on XTAL1/XTAL2
	OSC.XOSCCTRL = OSC_FRQRANGE_12TO16_gc | OSC_XOSCSEL_XTAL_16KCLK_gc;
	OSC.CTRL |= OSC_XOSCEN_bm;
	while((OSC.STATUS & OSC_XOSCRDY_bm) == 0); // Wait for external oscillator to stabilize

	// Optional: if using 16 MHz crystal with 2x PLL to reach 32 MHz:
	// OSC.PLLCTRL = OSC_PLLSRC_XOSC_gc | (2 << OSC_PLLFAC_gp);
	// OSC.CTRL |= OSC_PLLEN_bm;
	// while((OSC.STATUS & OSC_PLLRDY_bm) == 0);

	_PROTECTED_WRITE(CLK.PSCTRL, CLK_PSADIV_1_gc | CLK_PSBCDIV_1_1_gc); // No prescalers (1:1:1)
	_PROTECTED_WRITE(CLK.CTRL, CLK_SCLKSEL_XOSC_gc);                     // Switch system clock to XOSC
}

// Internal 32MHz RC oscillator is trimmed to 31.5MHz inside usb_calibrate_osc_AVRxm()
static inline void use_internal_osc(void)
{
	// Enable internal 32 MHz RC oscillator (XMEGA boots on 2 MHz RC oscillator by default)
	OSC.CTRL |= OSC_RC32MEN_bm;
	while((OSC.STATUS & OSC_RC32MRDY_bm) == 0); // Wait for 32 MHz oscillator to become stable

	// Ensure no peripheral/CPU clock prescalers are active (1:1:1)
	_PROTECTED_WRITE(CLK.PSCTRL, CLK_PSADIV_1_gc | CLK_PSBCDIV_1_1_gc);

	// Switch main system clock to internal 32 MHz RC oscillator
	_PROTECTED_WRITE(CLK.CTRL, CLK_SCLKSEL_RC32M_gc);

	// Optional: disable unused 2 MHz boot oscillator to save power
	OSC.CTRL &= ~OSC_RC2MEN_bm;
}

int main(void) __attribute__((noreturn));
int main(void)
{
	#if F_CPU == 24000000UL || F_CPU == 32000000UL
	use_ext_clk();
	#elif F_CPU == 31500000UL
	use_internal_osc(); // usb.c will trim DFLLRC32M.CALA to 31.5 MHz
	#else
	#error "F_CPU is not valid for main.c"
	#endif

	// Just for testing...
	// test_freq_out(); // Outputs F_CPU / 2 (15.75 MHz) on PC0

	// Handy code for init tracing ports on XMEGA (PORTB only has PB0..PB3 on ATxmega32A4U):
	// PORTB.DIRSET = PIN2_bm | PIN1_bm;
	// PORTB.OUTSET = PIN2_bm | PIN1_bm;
	// PORTB.OUTCLR = PIN1_bm;

	// Enable Programmable Multilevel Interrupt Controller (PMIC) levels BEFORE sei()!
	// Without this, XMEGA will NEVER execute any ISR even when Global Interrupts (I-bit) are enabled.
	PMIC.CTRL |= PMIC_HILVLEN_bm | PMIC_MEDLVLEN_bm | PMIC_LOLVLEN_bm;

	// USB init...
	usbMyInit();
	sei(); // Enable global interrupts (must be done AFTER PMIC.CTRL and usbMyInit)

	for(;;)
	{
		// PORTB.OUTTGL = PIN1_bm;
		usbMyPolling();
	}
}
