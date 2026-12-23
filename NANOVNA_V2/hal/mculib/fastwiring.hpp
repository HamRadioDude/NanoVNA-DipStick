/* DipStick hal (GPL v3 or later): pins and short delays for the NanoVNA V2's GD32F303
 * (an STM32F1-style GPIO block, driven through libopencm3). See hal/README.md.
 *
 *   Pad          a pin: its port and its number, with the addresses of that port's
 *                set/reset (BSRR) and input (IDR) registers worked out at compile time
 *   PA0 ... PE15 every pin
 *   pinMode()    INPUT (floating), INPUT_PULLUP, INPUT_PULLDOWN or OUTPUT (push-pull, 10 MHz)
 *   digitalWrite(), digitalRead()
 *   _delay_8t(n) about 8n processor cycles; delayMicroseconds(), delay() from it, using cpu_mhz
 */
#pragma once
#include <stdint.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/cm3/nvic.h>
#include <mculib/device_selector.hpp>
#include <mculib/small_function.hpp>

extern int cpu_mhz;   /* the core clock in MHz, kept up to date by the firmware (main2.cpp) */

namespace mculib {

static constexpr int INPUT = 0;
static constexpr int OUTPUT = 1;
static constexpr int INPUT_PULLUP = 2;
static constexpr int INPUT_PULLDOWN = 3;
static constexpr int LOW = 0;
static constexpr int HIGH = 1;

struct Pad {
	uint32_t _bank;    /* the port's base address (GPIOA ...) */
	uint32_t _index;   /* 0 ... 15 */
	uint32_t _bsrr;    /* address of the port's BSRR */
	uint32_t _idr;     /* address of the port's IDR */

	constexpr Pad() : _bank(0), _index(0), _bsrr(0), _idr(0) {}
	constexpr Pad(uint32_t bank, uint32_t index)
		: _bank(bank), _index(index), _bsrr(bank + 0x10), _idr(bank + 0x08) {}

	uint32_t bank() const { return _bank; }
	uint32_t index() const { return _index; }
	uint32_t mask() const { return 1u << _index; }
	uint32_t maskUpper() const { return 0x10000u << _index; }
	volatile uint32_t &bsrr() const { return *reinterpret_cast<volatile uint32_t *>(_bsrr); }
	volatile uint32_t &idr() const { return *reinterpret_cast<volatile uint32_t *>(_idr); }
};
static inline bool operator==(const Pad &a, const Pad &b) { return a._bank == b._bank && a._index == b._index; }

#define DT_HAL_PORT(P, BASE) \
	static constexpr Pad P##0{BASE, 0}, P##1{BASE, 1}, P##2{BASE, 2}, P##3{BASE, 3}, \
	                     P##4{BASE, 4}, P##5{BASE, 5}, P##6{BASE, 6}, P##7{BASE, 7}, \
	                     P##8{BASE, 8}, P##9{BASE, 9}, P##10{BASE, 10}, P##11{BASE, 11}, \
	                     P##12{BASE, 12}, P##13{BASE, 13}, P##14{BASE, 14}, P##15{BASE, 15};
DT_HAL_PORT(PA, GPIOA)
DT_HAL_PORT(PB, GPIOB)
DT_HAL_PORT(PC, GPIOC)
DT_HAL_PORT(PD, GPIOD)
DT_HAL_PORT(PE, GPIOE)
#undef DT_HAL_PORT

static inline void pinMode(Pad p, int mode) {
	switch (mode) {
	case OUTPUT:
		gpio_set_mode(p.bank(), GPIO_MODE_OUTPUT_10_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, p.mask());
		break;
	case INPUT_PULLUP:          /* on this GPIO block the output latch picks pull-up or pull-down */
		p.bsrr() = p.mask();
		gpio_set_mode(p.bank(), GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, p.mask());
		break;
	case INPUT_PULLDOWN:
		p.bsrr() = p.maskUpper();
		gpio_set_mode(p.bank(), GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, p.mask());
		break;
	default:
		gpio_set_mode(p.bank(), GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, p.mask());
		break;
	}
}

static inline void digitalWrite(Pad p, int level) { p.bsrr() = level ? p.mask() : p.maskUpper(); }
static inline int digitalRead(Pad p) { return (p.idr() & p.mask()) ? 1 : 0; }

/* Busy wait of about 8 cycles a turn: one subtract, six no-ops and a taken branch (2 cycles,
 * 1 on the last turn). Used for the bit-banged buses' timing, so it does not depend on a timer. */
static inline void _delay_8t(uint32_t turns) {
	if (!turns) return;
	__asm__ volatile (
		"0: subs %0, %0, #1 \n"
		"   nop \n nop \n nop \n nop \n nop \n"
		"   bne 0b \n"
		: "+l" (turns) : : "cc");
}
static inline void delayMicroseconds(uint32_t us) { _delay_8t(us * (uint32_t)cpu_mhz / 8u); }
static inline void delay(int ms) { delayMicroseconds((uint32_t)ms * 1000u); }

} // namespace mculib
