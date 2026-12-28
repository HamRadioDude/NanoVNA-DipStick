/* DipStick (GPL v3 or later): the calls the V2 firmware makes to the DMA and ADC classes, as
 * small functions that run.py runs in an emulator, once built with mculib and once with hal/.
 * The statements are the ones in main2.cpp (adc_setup, adc_read) and board_v2_1/board.cpp
 * (lcd_spi_init, lcd_spi_transfer_bulk, lcd_spi_waitDMA). See README.md. */
#include <stdint.h>
#include <mculib/dma_adc.hpp>
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/adc.h>
#include <libopencm3/stm32/spi.h>
using namespace mculib;

static const int adcBufSize = 1024;
static volatile uint16_t adcBuffer[adcBufSize];
static uint8_t pixels[2048];
static uint8_t channel_array[1] = {1};

extern "C" {
// the receiver: set up and start, as adc_setup() does; returns position() straight after
__attribute__((used)) uint32_t t_adc(uint32_t ratecfg) {
	DMADriver dma(DMA1);
	DMAChannel dmaChannelADC(dma, 1);
	DMAADC dmaADC(dmaChannelADC, ADC1);
	dmaADC.buffer = adcBuffer;
	dmaADC.bufferSizeBytes = sizeof(adcBuffer);
	dmaADC.init(channel_array, 1);
	adc_set_sample_time_on_all_channels(dmaADC.adcDevice, ratecfg);
	dmaADC.start();
	return dmaADC.position() & (adcBufSize - 1);      // adc_read() masks it this way
}
// position() alone, for whatever the emulator put in the channel's counter
__attribute__((used)) uint32_t t_pos(void) {
	DMADriver dma(DMA1);
	DMAChannel dmaChannelADC(dma, 1);
	DMAADC dmaADC(dmaChannelADC, ADC1);
	dmaADC.buffer = adcBuffer;
	dmaADC.bufferSizeBytes = sizeof(adcBuffer);
	return dmaADC.position() & (adcBufSize - 1);
}
// the screen: one block of bytes to SPI1, as lcd_spi_init() and lcd_spi_transfer_bulk() do
__attribute__((used)) uint32_t t_spi(uint32_t bytes) {
	DMADriver dma(DMA1);
	DMAChannel dmaChannelSPI(dma, 3);
	dmaChannelSPI.enable();
	DMATransferParams srcParams, dstParams;
	srcParams.address = pixels;
	srcParams.bytesPerWord = 1;
	srcParams.increment = true;
	dstParams.address = &SPI_DR(SPI1);
	dstParams.bytesPerWord = 1;
	dstParams.increment = false;
	dmaChannelSPI.setTransferParams(srcParams, dstParams, DMADirection::MEMORY_TO_PERIPHERAL, bytes, false);
	dmaChannelSPI.start();
	return 0;
}
// finished() and stop(), as lcd_spi_waitDMA() uses them
__attribute__((used)) uint32_t t_fin(void) {
	DMADriver dma(DMA1);
	DMAChannel dmaChannelSPI(dma, 3);
	uint32_t f = dmaChannelSPI.finished() ? 1 : 0;
	dmaChannelSPI.stop();
	return f;
}
// a second block after the first: lcd_spi_waitDMA() stops the channel in between
__attribute__((used)) uint32_t t_spi2(uint32_t bytes) {
	t_spi(bytes);
	DMADriver dma(DMA1);
	DMAChannel dmaChannelSPI(dma, 3);
	dmaChannelSPI.stop();
	return t_spi(bytes / 2 + 1);
}
}
