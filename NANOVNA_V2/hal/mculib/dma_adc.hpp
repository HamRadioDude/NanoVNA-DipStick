/* DipStick hal (GPL v3 or later): DMA channels, and the ADC sampling into a ring buffer,
 * for the NanoVNA V2 (GD32F303 / STM32F103 family). See hal/README.md.
 *
 * Written from the STM32F10x reference manual (RM0008): chapter 13, DMA, and chapter 11,
 * ADC. The class and member names are the ones the V2 firmware calls (board_v2_1/board.cpp
 * and main2.cpp), so those files do not change.
 *
 * Two users on the V2:
 *  - the receiver: ADC1 converts one channel without stopping, and DMA1 channel 1 puts each
 *    16-bit result into a ring buffer that the sweep reads behind the write position;
 *  - the screen: DMA1 channel 3 feeds bytes to SPI1, one block at a time. */
#pragma once
#include <stdint.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/adc.h>

namespace mculib {

// One DMA controller. Only DMA1 is fitted with what the V2 uses.
struct DMADriver {
	uint32_t device;
	explicit DMADriver(uint32_t dev) : device(dev) {}
};

enum class DMADirection : uint8_t { MEMORY_TO_PERIPHERAL, PERIPHERAL_TO_MEMORY };

// One end of a transfer: where it is, how wide a word is, and whether the address moves on.
struct DMATransferParams {
	volatile void *address = nullptr;
	uint8_t bytesPerWord = 1;      // 1, 2 or 4
	bool increment = false;
};

class DMAChannel {
public:
	DMADriver &driver;
	uint8_t channel;               // 1 to 7, as in the reference manual

	DMAChannel(DMADriver &d, int ch) : driver(d), channel((uint8_t)ch) {}

	// Switch the controller's clock on. Nothing else works before this.
	void enable() { rcc_periph_clock_enable(driver.device == DMA1 ? RCC_DMA1 : RCC_DMA2); }

	// Describe a transfer of nWords words. Whichever of src and dst is the peripheral is given
	// by dir. With repeat the channel starts again from the first word when it reaches the end
	// (a ring), otherwise it stops there. The channel is left switched off: start() begins it.
	void setTransferParams(const DMATransferParams &src, const DMATransferParams &dst,
	                       DMADirection dir, int nWords, bool repeat) {
		const bool toPeriph = dir == DMADirection::MEMORY_TO_PERIPHERAL;
		const DMATransferParams &mem = toPeriph ? src : dst;
		const DMATransferParams &per = toPeriph ? dst : src;
		stop();                                          // CNDTR, CPAR and CMAR only take a value while EN is 0
		// Priority stays "low" on every channel, so the channel number decides: channel 1, the
		// receiver's samples, is served before channel 3, the screen.
		uint32_t ccr = DMA_CCR_PL_LOW;
		ccr |= widthBits(mem.bytesPerWord) << DMA_CCR_MSIZE_SHIFT;
		ccr |= widthBits(per.bytesPerWord) << DMA_CCR_PSIZE_SHIFT;
		if(mem.increment) ccr |= DMA_CCR_MINC;
		if(per.increment) ccr |= DMA_CCR_PINC;
		if(repeat) ccr |= DMA_CCR_CIRC;
		if(toPeriph) ccr |= DMA_CCR_DIR;                 // DIR = 1: read from memory
		DMA_CCR(driver.device, channel) = ccr;
		DMA_CPAR(driver.device, channel) = (uint32_t)per.address;
		DMA_CMAR(driver.device, channel) = (uint32_t)mem.address;
		DMA_CNDTR(driver.device, channel) = (uint32_t)nWords;
	}

	void start() { DMA_CCR(driver.device, channel) |= DMA_CCR_EN; }
	void stop() { DMA_CCR(driver.device, channel) &= ~DMA_CCR_EN; }

	// Words still to go. In a ring it counts down and reloads.
	uint32_t remaining() const { return DMA_CNDTR(driver.device, channel); }
	// True when a one-off transfer has moved its last word.
	bool finished() const { return remaining() == 0; }

private:
	static uint32_t widthBits(uint8_t bytes) { return bytes == 4 ? 2u : bytes == 2 ? 1u : 0u; }
};

// An ADC converting without stopping into a ring buffer of 16-bit words.
class DMAADC {
public:
	DMAChannel &dmaChannel;
	uint32_t adcDevice;
	volatile uint16_t *buffer = nullptr;   // set both before init()
	uint32_t bufferSizeBytes = 0;

	DMAADC(DMAChannel &ch, uint32_t adc) : dmaChannel(ch), adcDevice(adc) {}

	// Set the ADC up for the listed channels (1 to 16 of them, converted in that order, round
	// and round) and point the DMA channel at the buffer. Nothing runs yet. The caller may
	// set another sample time afterwards, then calls start().
	void init(const uint8_t *channels, int nChannels) {
		dmaChannel.enable();
		DMATransferParams src, dst;
		src.address = &ADC_DR(adcDevice);
		src.bytesPerWord = 2;
		src.increment = false;
		dst.address = buffer;
		dst.bytesPerWord = 2;
		dst.increment = true;
		dmaChannel.setTransferParams(src, dst, DMADirection::PERIPHERAL_TO_MEMORY,
		                             (int)(bufferSizeBytes / 2), true);

		rcc_periph_clock_enable(adcDevice == ADC1 ? RCC_ADC1 : RCC_ADC2);
		ADC_CR2(adcDevice) = 0;                          // off while it is set up
		ADC_CR1(adcDevice) = ADC_CR1_SCAN;               // the sequence below, independent mode, no interrupts
		ADC_CR2(adcDevice) = ADC_CR2_CONT;               // one conversion after another, right aligned
		ADC_SMPR2(adcDevice) = SMP_ALL_7P5;               // 7.5 cycles on every channel until the caller says otherwise
		ADC_SMPR1(adcDevice) = SMP_ALL_7P5;
		uint32_t sq[3] = {0, 0, 0};                      // SQR3 holds the first six, SQR2 the next six, SQR1 the rest
		for(int i = 0; i < nChannels && i < 16; i++)
			sq[i / 6] |= (uint32_t)(channels[i] & 31) << (5 * (i % 6));
		ADC_SQR1(adcDevice) = sq[2] | ((uint32_t)(nChannels - 1) << 20);
		ADC_SQR2(adcDevice) = sq[1];
		ADC_SQR3(adcDevice) = sq[0];
		ADC_CR2(adcDevice) |= ADC_CR2_DMA;               // each result raises a DMA request
	}

	// Power the ADC on, calibrate it, start converting, then let the DMA channel run.
	void start() {
		ADC_CR2(adcDevice) |= ADC_CR2_ADON;              // the first write of ADON only wakes the ADC
		for(volatile uint32_t i = 0; i < STAB_LOOPS; i++) {}   // let it settle before calibrating: some tens of ms
		ADC_CR2(adcDevice) |= ADC_CR2_RSTCAL;
		while(ADC_CR2(adcDevice) & ADC_CR2_RSTCAL) {}
		ADC_CR2(adcDevice) |= ADC_CR2_CAL;
		while(ADC_CR2(adcDevice) & ADC_CR2_CAL) {}
		// Bit 23 switches the chip's temperature sensor and reference on. The V2 does not read
		// them, but every unit has always run with the bit set, so the ADC is left in the state
		// those units were tested in.
		ADC_CR2(adcDevice) |= ADC_CR2_TSVREFE;
		// With no external trigger chosen, writing ADON again while nothing else in CR2 changes
		// starts the conversions (RM0008, 11.3.1). CONT keeps them going.
		ADC_CR2(adcDevice) |= ADC_CR2_ADON;
		dmaChannel.start();
	}
	void stop() {
		dmaChannel.stop();
		ADC_CR2(adcDevice) &= ~ADC_CR2_ADON;
	}

	// Index, in words, of the next word the DMA will write: 0 to bufferSizeBytes/2 - 1.
	uint32_t position() const {
		uint32_t words = bufferSizeBytes / 2, left = dmaChannel.remaining();
		return left >= words ? 0 : words - left;
	}

private:
	static constexpr uint32_t SMP_ALL_7P5 = 0x09249249;   // sample-time code 1 in every 3-bit field
	static constexpr uint32_t STAB_LOOPS = 350000;         // the ADC needs microseconds; the V2 has always waited about this long
};

}
