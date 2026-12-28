/* DipStick hal (GPL v3 or later): the ADF4350 synthesizer's registers, for the NanoVNA V2.
 * See hal/README.md. Register layout from the ADF4350 datasheet (Analog Devices, Rev. B).
 *
 * The firmware sets the fields below, then sendConfig() writes registers 5, 4, 3, 2 and 1 and
 * sendN() writes register 0 (INT and FRAC), the order the datasheet asks for. Settings that
 * never change in the V2: digital lock detect on the LD pin, MUXOUT = DVDD, 8/9 prescaler,
 * positive phase detector, low-spur mode, no reference doubler or divide-by-2. */
#pragma once
#include <stdint.h>

namespace mculib {
namespace ADF4350 {

template<class SendWord>
class ADF4350Driver {
public:
	SendWord sendWord;              /* sends one 32-bit word, most significant bit first */

	int N = 1;                      /* integer part of the feedback divider (register 0, INT) */
	int numerator = 0;              /* register 0, FRAC */
	int denominator = 32;           /* register 1, MOD */
	int O = 1;                      /* output divider: 1, 2, 4 ... 64 */
	int R = 1;                      /* reference divider (register 2, R counter) */
	bool pdwn = false;              /* powered down (register 2) */
	uint8_t rfPower = 0b01;         /* main output power, 0 ... 3 (register 4) */
	int auxPower = 0b00;            /* auxiliary output power (register 4) */
	int bsDivider = 255;            /* band select clock divider (register 4) */
	int cpCurrent = 15;             /* charge pump current setting, 0 ... 15 (register 2) */
	int clkDivDivider = 6;          /* 12-bit clock divider (register 3) */
	enum { CLKDIVMODE_OFF = 0, CLKDIVMODE_FASTLOCK = 1, CLKDIVMODE_RESYNC = 2 } clkDivMode = CLKDIVMODE_OFF;
	bool rfEnable = true;
	bool auxEnable = false;
	bool feedbackFromDivided = false;  /* false: feedback taken before the output divider */

	explicit ADF4350Driver(const SendWord &s) : sendWord(s) {}

	void sendConfig() {
		pdwn = false;
		sendWord(reg5());
		sendWord(reg4());
		sendWord(reg3());
		sendWord(reg2());
		sendWord(reg1());
	}
	void sendN() { sendWord(reg0()); }
	void sendPowerDown() { if (!pdwn) { pdwn = true; sendWord(reg2()); } }
	void sendPowerUp() { if (pdwn) { pdwn = false; sendWord(reg2()); } }

private:
	static uint32_t outputDividerCode(int o) {
		uint32_t code = 0;
		while (code < 6 && (1 << code) < o) code++;
		return (1 << code) == o ? code : 0;   /* not a power of two up to 64: divide by 1 */
	}

	uint32_t reg0() const { return ((uint32_t)N << 15) | ((uint32_t)numerator << 3) | 0; }
	uint32_t reg1() const {
		const uint32_t prescaler_8_9 = 1u << 27, phase = 0;
		return prescaler_8_9 | (phase << 15) | ((uint32_t)denominator << 3) | 1;
	}
	uint32_t reg2() const {
		const uint32_t low_spur = 3u << 29, muxout_dvdd = 1u << 26, ref_mode = 0;
		const uint32_t double_buffer = 0, ldf = 0, ldp = 0, pd_positive = 1u << 6;
		return low_spur | muxout_dvdd | (ref_mode << 24) | ((uint32_t)R << 14) |
		       ((uint32_t)cpCurrent << 9) | double_buffer | ldf | ldp | pd_positive |
		       ((pdwn ? 1u : 0u) << 5) | 2;
	}
	uint32_t reg3() const { return ((uint32_t)clkDivMode << 15) | ((uint32_t)clkDivDivider << 3) | 3; }
	uint32_t reg4() const {
		const uint32_t fundamental = feedbackFromDivided ? 0 : 1;
		return (fundamental << 23) | (outputDividerCode(O) << 20) | ((uint32_t)bsDivider << 12) |
		       ((auxEnable ? 1u : 0u) << 8) | ((uint32_t)auxPower << 6) |
		       ((rfEnable ? 1u : 0u) << 5) | ((uint32_t)rfPower << 3) | 4;
	}
	uint32_t reg5() const {
		const uint32_t ld_digital = 1u << 22;
		return ld_digital | 5;
	}
};

} // namespace ADF4350
} // namespace mculib
