/* DipStick hal (GPL v3 or later): I2C on two ordinary pins, for the NanoVNA V2's Si5351.
 * See hal/README.md.
 *
 * The lines are driven the open-drain way: low = output driving 0, high = released to the
 * pull-up. Each step waits one Delay() (the board passes a cycle-counted delay).
 * write(): 0 = done; -1 = the chip did not answer its address, -2/-3 = a later byte was refused.
 * read_si5351(): the register value (0-255), or a negative number as for write(). */
#pragma once
#include <stdint.h>
#include <mculib/fastwiring.hpp>

namespace mculib {

template<class Delay>
class SoftI2C {
public:
	Pad clk, sda;

	explicit SoftI2C(const Delay &d) : wait_(d) {}

	/* Both lines released (high), the bus idle */
	void init() {
		digitalWrite(sda, 0);              /* the latch holds 0 for whenever a line is driven */
		digitalWrite(clk, 0);
		release(clk); pause(3);
		release(sda); pause(3);
	}

	int write(uint8_t dev, uint8_t reg, uint8_t value) {
		start();
		if (!sendByte(dev)) { stop(); return -1; }
		if (!sendByte(reg)) { stop(); return -2; }
		if (!sendByte(value)) { stop(); return -3; }
		stop();
		return 0;
	}

	/* dev, then data[0] (the first register) and the values that follow it */
	int write(uint8_t dev, const uint8_t *data, int len) {
		start();
		if (!sendByte(dev)) { stop(); return -1; }
		for (int i = 0; i < len; i++)
			if (!sendByte(data[i])) { stop(); return -2; }
		stop();
		return 0;
	}

	/* The Si5351's read: set the register, stop, then a second transfer that reads it */
	int read_si5351(uint8_t dev, uint8_t reg) {
		start();
		if (!sendByte(dev)) { stop(); return -1; }
		if (!sendByte(reg)) { stop(); return -2; }
		stop();
		start();
		if (!sendByte(dev | 1)) { stop(); return -3; }
		int value = recvByte();
		stop();
		return value;
	}

	bool probe(uint8_t dev) {
		start();
		bool there = sendByte(dev);
		stop();
		return there;
	}

private:
	Delay wait_;

	void pause(int n) { while (n-- > 0) wait_(); }
	static void drive_low(Pad p) { digitalWrite(p, 0); pinMode(p, OUTPUT); }
	static void release(Pad p) { pinMode(p, INPUT_PULLUP); }

	/* START: data falls while the clock is high, then the clock goes low */
	void start() { drive_low(sda); pause(3); drive_low(clk); pause(3); }
	/* STOP: data rises while the clock is high */
	void stop() { drive_low(sda); pause(3); release(clk); pause(3); release(sda); pause(10); }

	/* One clock pulse with the data line already set; returns the data line seen while high */
	int clockPulse() {
		wait_();
		release(clk);
		wait_();
		int bit = digitalRead(sda);
		wait_();
		drive_low(clk);
		wait_();
		return bit;
	}

	/* Eight bits, most significant first; true if the chip pulled the ninth (ACK) low */
	bool sendByte(uint8_t b) {
		for (int i = 7; i >= 0; i--) {
			if ((b >> i) & 1) release(sda); else drive_low(sda);
			clockPulse();
		}
		release(sda);
		return clockPulse() == 0;
	}

	/* Eight bits in, then a NACK: the last byte wanted */
	int recvByte() {
		release(sda);
		int v = 0;
		for (int i = 0; i < 8; i++) v = (v << 1) | clockPulse();
		release(sda);                       /* NACK */
		clockPulse();
		return v;
	}
};

} // namespace mculib
