/* DipStick hal (GPL v3 or later): the Si5351 clock generator, for the NanoVNA V2.
 * See hal/README.md. Register map and divider formulas from Skyworks / Silicon Labs AN619
 * ("Manually Generating an Si5351 Register Map").
 *
 * The firmware fills in the settings below (PLL, MS, CLK, OSC), then calls Init() once, and
 * PLLConfig(), MSConfig(), CLKConfig(), PLLReset() or PLLReset2() whenever it retunes.
 * The chip is reached through three hooks the firmware sets: WriteRegister, WriteRegisters
 * (a register address followed by the values for it and the registers after it) and
 * ReadRegister. Registers shared with settings this driver does not own are read, changed and
 * written back, so their other bits are kept.
 *
 * PLL settings are given the way the chip takes them: PLL_Multiplier_Integer is
 * 128 * a + floor(128 * b / c), PLL_Multiplier_Numerator is 128 * b - c * floor(128 * b / c)
 * and PLL_Multiplier_Denominator is c, for a feedback multiplier of a + b / c. (So 32 * 128
 * with a numerator of 0 is a multiplier of 32.) Multisynth settings are given as a + b / c.
 *
 * Spread spectrum is never used by the NanoVNA V2, so it has no settings here: Init() switches
 * it off and gives it a spread of zero. */
#pragma once
#include <stdint.h>
#include <mculib/small_function.hpp>

namespace mculib {
namespace Si5351 {

enum EnableState { OFF = 0, ON = 1 };

/* register 183, bits 7:6: crystal load capacitance */
enum XTALLoad { XTAL_Load_4_pF = 0x00, XTAL_Load_6_pF = 0x40, XTAL_Load_8_pF = 0x80, XTAL_Load_10_pF = 0xC0 };
/* register 183: the PLLs' VCO load setting */
enum PLLCapacitiveLoad { PLL_Capacitive_Load_0 = 0, PLL_Capacitive_Load_1 = 1, PLL_Capacitive_Load_2 = 2 };
/* register 15, bits 7:6: CLKIN pre-divider */
enum CLKINDiv { CLKINDiv_Div1 = 0x00, CLKINDiv_Div2 = 0x40, CLKINDiv_Div4 = 0x80, CLKINDiv_Div8 = 0xC0 };
/* register 15, bit 2 (PLL A) or 3 (PLL B): the PLL's input */
enum PLLClockSource { PLL_Clock_Source_XTAL = 0x00, PLL_Clock_Source_CLKIN = 0x0C };
/* registers 16 to 23, bit 5: the multisynth's PLL */
enum MSClockSource { MS_Clock_Source_PLLA = 0x00, MS_Clock_Source_PLLB = 0x20 };
/* registers 16 to 23, bits 3:2: what drives the output */
enum CLKClockSource {
	CLK_Clock_Source_XTAL = 0x00, CLK_Clock_Source_CLKIN = 0x04,
	CLK_Clock_Source_MS0_MS4 = 0x08, CLK_Clock_Source_MS_Own = 0x0C
};
/* the output's R divider, as register bits 6:4 */
enum CLKRDiv {
	CLK_R_Div1 = 0x00, CLK_R_Div2 = 0x10, CLK_R_Div4 = 0x20, CLK_R_Div8 = 0x30,
	CLK_R_Div16 = 0x40, CLK_R_Div32 = 0x50, CLK_R_Div64 = 0x60, CLK_R_Div128 = 0x70
};
/* registers 24 and 25: what a disabled output does */
enum CLKDisableState {
	CLK_Disable_State_LOW = 0, CLK_Disable_State_HIGH = 1,
	CLK_Disable_State_HIGH_Z = 2, CLK_Disable_State_ALWAYS_ON = 3
};
/* registers 16 to 23, bits 1:0: output drive */
enum CLKIDrv { CLK_I_Drv_2mA = 0, CLK_I_Drv_4mA = 1, CLK_I_Drv_6mA = 2, CLK_I_Drv_8mA = 3 };

enum PLLChannel { PLL_A = 0, PLL_B = 1 };
enum MSChannel { MS0, MS1, MS2, MS3, MS4, MS5, MS6, MS7 };
enum CLKChannel { CLK0, CLK1, CLK2, CLK3, CLK4, CLK5, CLK6, CLK7 };

/* register 0 (status) and register 1 (sticky status) bits */
enum StatusBit {
	StatusBit_SysInit = 0x80, StatusBit_PLLB = 0x40, StatusBit_PLLA = 0x20,
	StatusBit_CLKIN = 0x10, StatusBit_XTAL = 0x08
};

struct OSCStruct {
	XTALLoad OSC_XTAL_Load;
	CLKINDiv CLKIN_Div;
	uint8_t VCXO_Pull_Range_ppm;
};
struct PLLStruct {
	uint32_t PLL_Multiplier_Integer;      /* see the top of this file */
	uint32_t PLL_Multiplier_Numerator;
	uint32_t PLL_Multiplier_Denominator;
	PLLClockSource PLL_Clock_Source;
	PLLCapacitiveLoad PLL_Capacitive_Load;
};
struct MSStruct {
	MSClockSource MS_Clock_Source;
	uint32_t MS_Divider_Integer;          /* a */
	uint32_t MS_Divider_Numerator;        /* b */
	uint32_t MS_Divider_Denominator;      /* c */
};
struct CLKStruct {
	CLKClockSource CLK_Clock_Source;
	uint8_t CLK_QuarterPeriod_Offset;
	CLKRDiv CLK_R_Div;
	EnableState CLK_Invert;
	EnableState CLK_Enable;               /* on: output driver and clock powered up */
	CLKDisableState CLK_Disable_State;
	CLKIDrv CLK_I_Drv;
	EnableState CLK_Use_OEB_Pin;          /* kept for completeness: the V2 has no OEB pin wired */
};

class Si5351Driver {
public:
	small_function<int(uint8_t reg, uint8_t value)> WriteRegister;
	small_function<int(uint8_t *data, int len)> WriteRegisters;
	small_function<uint8_t(uint8_t reg)> ReadRegister;

	uint32_t f_XTAL;
	uint32_t f_CLKIN;                     /* 0 = CLKIN not used */
	/* f_XTAL and f_CLKIN only set the spread spectrum modulation rate, which Init() writes even
	   though spread spectrum stays off; the V2 leaves f_XTAL at its default */

	EnableState Interrupt_Mask_SysInit, Interrupt_Mask_PLLB, Interrupt_Mask_PLLA,
	            Interrupt_Mask_CLKIN, Interrupt_Mask_XTAL;
	EnableState Fanout_MS_EN, Fanout_XO_EN, Fanout_CLKIN_EN;

	OSCStruct OSC;
	PLLStruct PLL[2];
	MSStruct MS[8];
	CLKStruct CLK[8];

	void SetFieldsToDefault();            /* safe starting values, all outputs off */
	int Init();                           /* 0 = done; 1 = the chip did not come ready or lock */

	void PLLConfig(PLLChannel ch);        /* input and multiplier of one PLL */
	void PLLReset(PLLChannel ch);         /* reset one PLL */
	void PLLReset2();                     /* reset both PLLs with one write */
	void MSConfig(MSChannel ch);          /* divider and PLL of one multisynth */
	void CLKConfig(CLKChannel ch);        /* source, inversion, disable state, drive, phase, R divider */
	void CLKPowerCmd(CLKChannel ch);      /* power the output up or down (CLK_Enable) */

private:
	uint8_t pll_reset_reg_ = 0;           /* register 177 as read at the end of Init() */
	uint32_t timeout_ = 0;

	uint8_t modify(uint8_t reg, uint8_t clear, uint8_t set);   /* read, change, write back */
	bool waitStatusClear(uint8_t bits);
	void OSCConfig();
	void InterruptConfig();
	void SSConfig();
	void MSDividerConfig(MSChannel ch);
	void MSSourceConfig(MSChannel ch);
};

} // namespace Si5351
} // namespace mculib
