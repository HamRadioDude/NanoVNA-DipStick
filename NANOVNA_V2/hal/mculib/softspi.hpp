/* DipStick hal (GPL v3 or later): SPI on ordinary pins, for the NanoVNA V2's ADF4350s.
 * See hal/README.md.
 *
 * Most significant bit first; data is set while the clock is low and taken on the rising
 * edge. 'sel' is low during a transfer; its rise at the end is what latches an ADF4350
 * register. Two chips may share clk and mosi, each with its own sel. */
#pragma once
#include <stdint.h>
#include <mculib/fastwiring.hpp>

namespace mculib {

template<class Delay>
class SoftSPI {
public:
	Pad sel, clk, mosi, miso;

	explicit SoftSPI(const Delay &d) : wait_(d) {}

	void init() {
		digitalWrite(sel, 1);
		pinMode(sel, OUTPUT);
		pinMode(clk, OUTPUT);
		pinMode(mosi, OUTPUT);
		pinMode(miso, INPUT);
		digitalWrite(clk, 0);
		pause(10);
	}
	void beginTransfer() { wait_(); digitalWrite(sel, 0); pause(2); }
	void endTransfer() { pause(2); digitalWrite(clk, 0); digitalWrite(sel, 1); }

	/* Sends the low 'bits' bits of data */
	void doTransfer_send(uint32_t data, int bits) {
		for (int i = bits - 1; i >= 0; i--) {
			digitalWrite(mosi, (data >> i) & 1);
			digitalWrite(clk, 0);
			wait_();
			digitalWrite(clk, 1);
			wait_();
		}
	}
	/* Sends and receives at once; the bit read is the one on miso before the rising edge */
	uint32_t doTransfer(uint32_t data, int bits) {
		uint32_t in = 0;
		for (int i = bits - 1; i >= 0; i--) {
			digitalWrite(mosi, (data >> i) & 1);
			digitalWrite(clk, 0);
			wait_();
			in = (in << 1) | (uint32_t)digitalRead(miso);
			digitalWrite(clk, 1);
			wait_();
		}
		return in;
	}

private:
	Delay wait_;
	void pause(int n) { while (n-- > 0) wait_(); }
};

} // namespace mculib
