// DipStick (GPL v3 or later), Si5351 comparison test (see README.md).
// Stand-in for the NanoVNA V2 board header: just what synthesizers.cpp needs, with the
// Si5351's I2C replaced by a register file that records every write (see harness.cpp).
#pragma once
#include <stdint.h>
#include <mculib/si5351.hpp>
using namespace mculib;
namespace board {
	struct FakeI2C {
		uint8_t read_si5351(uint8_t dev, uint8_t addr);
		int write(uint8_t dev, uint8_t addr, uint8_t val);
		int write(uint8_t dev, const uint8_t *data, int len);
	};
	extern FakeI2C si5351_i2c;
	extern Si5351::Si5351Driver si5351;
	static constexpr uint32_t xtalFreqHz = 24000000;
	constexpr int si5351_rxPLL = 0, si5351_txPLL = 1;
	constexpr int si5351_rxPort = 0, si5351_txPort = 2, si5351_passthruPort = -1;
}
