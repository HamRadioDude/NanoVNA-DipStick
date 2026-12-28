/* DipStick hal (GPL v3 or later): the Si5351 clock generator. See mculib/si5351.hpp and
 * hal/README.md. Register numbers and formulas follow AN619; the order the registers are
 * written in, and the values left in registers the V2 does not use, are kept as the V2
 * firmware has always set them, so the chip ends up in the same state as before. */
#include <mculib/si5351.hpp>

namespace mculib {
namespace Si5351 {

namespace {
/* AN619 register numbers */
enum : uint8_t {
	R_STATUS = 0, R_STICKY = 1, R_INT_MASK = 2, R_OUTPUT_ENABLE = 3,
	R_PLL_INPUT = 15,                 /* bits 7:6 CLKIN divider, bit 3 PLL B input, bit 2 PLL A input */
	R_CLK_CONTROL = 16,               /* 16 + n: power down, integer mode, MS source, invert, source, drive */
	R_FB_MODE = 22,                   /* 22 + PLL: bit 6 = feedback multisynth in integer mode */
	R_DISABLE_STATE = 24,             /* 24 (CLK0..3) and 25 (CLK4..7), two bits each */
	R_PLL_PARAMS = 26,                /* 26 + 8 * PLL: eight registers of P3, P1, P2 */
	R_MS_PARAMS = 42,                 /* 42 + 8 * n: eight registers of P3, P1 (with R divider), P2 */
	R_R67 = 92,                       /* R dividers of CLK6 (bits 2:0) and CLK7 (bits 6:4) */
	/* spread spectrum: 149 bit 7 enable; up P1 160 and 161 bits 3:0, P2 157 and 156 bits 6:0,
	   P3 159 and 158 bits 6:0; down P1 153 and 154 bits 3:0, P2 150 and 149 bits 6:0, P3 152 and
	   151 bits 6:0; 151 bit 7 center spread; SSUDP 155 and 154 bits 7:4; SS_NCLK 161 bits 7:4 */
	R_SS_ENABLE = 149, R_SSDN_P2_HI = 149, R_SSDN_P2_LO = 150, R_SS_MODE = 151, R_SSDN_P3_HI = 151,
	R_SSDN_P3_LO = 152, R_SSDN_P1_LO = 153, R_SSDN_P1_HI = 154, R_SSUDP_HI = 154, R_SSUDP_LO = 155,
	R_SSUP_P2_HI = 156, R_SSUP_P2_LO = 157, R_SSUP_P3_HI = 158, R_SSUP_P3_LO = 159,
	R_SSUP_P1_LO = 160, R_SSUP_P1_HI = 161, R_SS_NCLK = 161,
	R_VCXO = 162,                     /* 162 to 164 */
	R_PHASE = 165,                    /* 165 + n, n up to 5 */
	R_PLL_RESET = 177,                /* bit 7 PLL B, bit 5 PLL A */
	R_LOAD_CAP = 183,                 /* bits 7:6 crystal load; the rest left as found except the PLL bits */
	R_FANOUT = 187,                   /* bit 7 CLKIN, bit 6 XO, bit 4 multisynth fanout */
};
constexpr uint32_t STARTUP_POLLS = 2000;   /* status reads allowed for the chip to come ready and lock */
} // namespace

uint8_t Si5351Driver::modify(uint8_t reg, uint8_t clear, uint8_t set) {
	uint8_t v = (uint8_t)((ReadRegister(reg) & ~clear) | set);
	WriteRegister(reg, v);
	return v;
}

bool Si5351Driver::waitStatusClear(uint8_t bits) {
	while (ReadRegister(R_STATUS) & bits)
		if (--timeout_ == 0) return false;
	return true;
}

void Si5351Driver::SetFieldsToDefault() {
	f_CLKIN = 0;
	f_XTAL = 26000000;
	Interrupt_Mask_CLKIN = Interrupt_Mask_PLLA = Interrupt_Mask_PLLB = ON;
	Interrupt_Mask_SysInit = Interrupt_Mask_XTAL = ON;
	Fanout_CLKIN_EN = Fanout_MS_EN = Fanout_XO_EN = ON;
	OSC.CLKIN_Div = CLKINDiv_Div1;
	OSC.OSC_XTAL_Load = XTAL_Load_10_pF;
	OSC.VCXO_Pull_Range_ppm = 0;
	for (auto &p : PLL) {
		p.PLL_Clock_Source = PLL_Clock_Source_XTAL;
		p.PLL_Multiplier_Integer = 32;
		p.PLL_Multiplier_Numerator = 0;
		p.PLL_Multiplier_Denominator = 1;
		p.PLL_Capacitive_Load = PLL_Capacitive_Load_0;
	}
	for (int i = 0; i < 8; i++) {
		MS[i].MS_Clock_Source = MS_Clock_Source_PLLA;
		MS[i].MS_Divider_Integer = 4;
		MS[i].MS_Divider_Numerator = 0;
		MS[i].MS_Divider_Denominator = 1;
		CLK[i].CLK_Clock_Source = CLK_Clock_Source_MS_Own;
		CLK[i].CLK_Disable_State = CLK_Disable_State_HIGH_Z;
		CLK[i].CLK_Enable = OFF;
		CLK[i].CLK_I_Drv = CLK_I_Drv_8mA;
		CLK[i].CLK_Invert = OFF;
		CLK[i].CLK_QuarterPeriod_Offset = 0;
		CLK[i].CLK_R_Div = CLK_R_Div1;
		CLK[i].CLK_Use_OEB_Pin = OFF;
	}
}

void Si5351Driver::OSCConfig() {
	modify(R_LOAD_CAP, 0xC0 | 0x36,
	       (uint8_t)((OSC.OSC_XTAL_Load & 0xC0) | ((PLL[0].PLL_Capacitive_Load << 1) & 0x36) |
	                 ((PLL[1].PLL_Capacitive_Load << 4) & 0x36)));
	modify(R_PLL_INPUT, 0xC0, (uint8_t)(OSC.CLKIN_Div & 0xC0));
	modify(R_FANOUT, 0x80 | 0x40 | 0x10,
	       (uint8_t)((Fanout_CLKIN_EN == ON ? 0x80 : 0) | (Fanout_XO_EN == ON ? 0x40 : 0) |
	                 (Fanout_MS_EN == ON ? 0x10 : 0)));
	modify(R_SS_NCLK, 0xF0, 0);
	/* The V2 has no VCXO: its pull parameter is written as 0 */
	WriteRegister(R_VCXO + 0, 0);
	WriteRegister(R_VCXO + 1, 0);
	WriteRegister(R_VCXO + 2, 0);
}

void Si5351Driver::InterruptConfig() {
	modify(R_INT_MASK, 0xF8,
	       (uint8_t)((Interrupt_Mask_SysInit == ON ? StatusBit_SysInit : 0) |
	                 (Interrupt_Mask_PLLB == ON ? StatusBit_PLLB : 0) |
	                 (Interrupt_Mask_PLLA == ON ? StatusBit_PLLA : 0) |
	                 (Interrupt_Mask_CLKIN == ON ? StatusBit_CLKIN : 0) |
	                 (Interrupt_Mask_XTAL == ON ? StatusBit_XTAL : 0)));
}

void Si5351Driver::SSConfig() {
	/* Spread spectrum stays off. Its settings are still written the way the V2 firmware has always
	   left them: center spread, a modulation rate of 31.5 kHz (AN619: SSUDP = input clock /
	   (4 * 31500)) and a step of zero up and down (P1 = P2 = 0, P3 = 0x7FFF), so no spread at all */
	const uint32_t f_in = PLL[0].PLL_Clock_Source == PLL_Clock_Source_CLKIN ? f_CLKIN : f_XTAL;
	const uint32_t udp = f_in / (4 * 31500);
	modify(R_SS_ENABLE, 0x80, 0);
	modify(R_SS_NCLK, 0xF0, 0);
	modify(R_SS_MODE, 0x80, 0x80);
	WriteRegister(R_SSUDP_LO, (uint8_t)udp);
	modify(R_SSUDP_HI, 0xF0, (uint8_t)((udp >> 4) & 0xF0));
	WriteRegister(R_SSUP_P1_LO, 0);
	modify(R_SSUP_P1_HI, 0x0F, 0);
	WriteRegister(R_SSUP_P2_LO, 0);
	modify(R_SSUP_P2_HI, 0x7F, 0);
	WriteRegister(R_SSUP_P3_LO, 0xFF);
	modify(R_SSUP_P3_HI, 0x7F, 0x7F);
	WriteRegister(R_SSDN_P1_LO, 0);
	modify(R_SSDN_P1_HI, 0x0F, 0);
	WriteRegister(R_SSDN_P2_LO, 0);
	modify(R_SSDN_P2_HI, 0x7F, 0);
	WriteRegister(R_SSDN_P3_LO, 0xFF);
	modify(R_SSDN_P3_HI, 0x7F, 0x7F);
}

void Si5351Driver::PLLConfig(PLLChannel ch) {
	const PLLStruct &p = PLL[ch];
	const uint8_t input_bit = (uint8_t)(0x04 << ch);
	modify(R_PLL_INPUT, input_bit, (uint8_t)(input_bit & p.PLL_Clock_Source));

	/* Integer mode only for an even integer multiplier (AN619: FBA_INT) */
	const bool integer = p.PLL_Multiplier_Numerator == 0 && (p.PLL_Multiplier_Integer & 127) == 0;
	if (!integer) modify((uint8_t)(R_FB_MODE + ch), 0x40, 0);

	const uint32_t p1 = p.PLL_Multiplier_Integer - 512;
	const uint32_t p2 = p.PLL_Multiplier_Numerator;
	const uint32_t p3 = p.PLL_Multiplier_Denominator;
	const uint8_t b = (uint8_t)(R_PLL_PARAMS + 8 * ch);
	/* registers b+0 P3[15:8], b+1 P3[7:0], b+2 P1[17:16], b+3 P1[15:8], b+4 P1[7:0],
	   b+5 P3[19:16] in bits 7:4 and P2[19:16] in bits 3:0, b+6 P2[15:8], b+7 P2[7:0] */
	WriteRegister(b + 4, (uint8_t)p1);
	WriteRegister(b + 3, (uint8_t)(p1 >> 8));
	WriteRegister(b + 2, (uint8_t)((p1 >> 16) & 0x03));
	WriteRegister(b + 7, (uint8_t)p2);
	WriteRegister(b + 6, (uint8_t)(p2 >> 8));
	modify(b + 5, 0x0F, (uint8_t)((p2 >> 16) & 0x0F));
	WriteRegister(b + 1, (uint8_t)p3);
	WriteRegister(b + 0, (uint8_t)(p3 >> 8));
	modify(b + 5, 0xF0, (uint8_t)(((p3 >> 16) << 4) & 0xF0));

	if (integer) modify((uint8_t)(R_FB_MODE + ch), 0, 0x40);
}

void Si5351Driver::PLLReset(PLLChannel ch) { modify(R_PLL_RESET, 0, ch == PLL_A ? 0x20 : 0x80); }

void Si5351Driver::PLLReset2() { WriteRegister(R_PLL_RESET, (uint8_t)(pll_reset_reg_ | 0x20 | 0x80)); }

void Si5351Driver::MSDividerConfig(MSChannel ch) {
	const uint32_t a = MS[ch].MS_Divider_Integer, b = MS[ch].MS_Divider_Numerator, c = MS[ch].MS_Divider_Denominator;
	uint32_t p1, p2, p3, by4 = 0;
	if (a == 4) {                                   /* AN619: divide by 4 has its own mode */
		by4 = 0x0C; p1 = 0; p2 = 0; p3 = 1;
	} else if (b == 0) {                            /* integer divider */
		p1 = 128 * a - 512; p2 = 0; p3 = 1;
	} else {                                        /* a + b / c */
		const uint32_t f = (128 * b) / c;
		p1 = 128 * a + f - 512; p2 = 128 * b - c * f; p3 = c;
	}
	/* One write of eight registers from 42 + 8n, the way the V2 firmware has always set every
	   channel (only MS0 to MS2 exist on its three-output Si5351A) */
	uint8_t r[9];
	r[0] = (uint8_t)(R_MS_PARAMS + 8 * ch);
	r[1] = (uint8_t)(p3 >> 8);
	r[2] = (uint8_t)p3;
	r[3] = (uint8_t)(((p1 >> 16) & 0x03) | by4 | (uint32_t)CLK[ch].CLK_R_Div);
	r[4] = (uint8_t)(p1 >> 8);
	r[5] = (uint8_t)p1;
	r[6] = (uint8_t)(((p3 >> 12) & 0xF0) | ((p2 >> 16) & 0x0F));
	r[7] = (uint8_t)(p2 >> 8);
	r[8] = (uint8_t)p2;
	WriteRegisters(r, 9);
}

void Si5351Driver::MSSourceConfig(MSChannel ch) {
	modify((uint8_t)(R_CLK_CONTROL + ch), 0x20, MS[ch].MS_Clock_Source == MS_Clock_Source_PLLB ? 0x20 : 0);
}

void Si5351Driver::MSConfig(MSChannel ch) {
	MSDividerConfig(ch);
	MSSourceConfig(ch);
}

void Si5351Driver::CLKConfig(CLKChannel ch) {
	const CLKStruct &k = CLK[ch];
	const uint8_t ctl = (uint8_t)(R_CLK_CONTROL + ch);
	modify(ctl, 0x0C, (uint8_t)(k.CLK_Clock_Source & 0x0C));
	modify(ctl, 0x10, k.CLK_Invert == ON ? 0x10 : 0);
	const unsigned shift = (ch & 3) * 2;
	modify((uint8_t)(R_DISABLE_STATE + (ch >> 2)), (uint8_t)(0x03 << shift), (uint8_t)((k.CLK_Disable_State & 0x03) << shift));
	modify(ctl, 0x03, (uint8_t)(k.CLK_I_Drv & 0x03));
	/* The output-enable pin register (9) is left alone: the V2 does not wire OEB */
	if (ch <= CLK5) {
		WriteRegister((uint8_t)(R_PHASE + ch), (uint8_t)(k.CLK_QuarterPeriod_Offset & 0x7F));
		modify((uint8_t)(R_MS_PARAMS + 2 + 8 * ch), 0x70, (uint8_t)(k.CLK_R_Div & 0x70));
	} else {
		const unsigned s = (ch - CLK6) * 4;
		modify(R_R67, (uint8_t)(0x07 << s), (uint8_t)(((k.CLK_R_Div >> 4) & 0x07) << s));
	}
}

void Si5351Driver::CLKPowerCmd(CLKChannel ch) {
	const uint8_t ctl = (uint8_t)(R_CLK_CONTROL + ch), bit = (uint8_t)(1 << ch);
	if (CLK[ch].CLK_Enable == ON) {
		modify(ctl, 0x80, 0);                     /* output driver powered */
		modify(R_OUTPUT_ENABLE, bit, 0);          /* output enabled (0 = on) */
	} else {
		modify(R_OUTPUT_ENABLE, 0, bit);
		modify(ctl, 0, 0x80);
	}
}

int Si5351Driver::Init() {
	timeout_ = STARTUP_POLLS;
	if (!waitStatusClear(StatusBit_SysInit)) return 1;

	OSCConfig();
	InterruptConfig();
	for (int ch = PLL_A; ch <= PLL_B; ch++) {
		PLLConfig((PLLChannel)ch);
		PLLReset((PLLChannel)ch);
	}
	SSConfig();
	for (int ch = MS0; ch <= MS7; ch++) MSConfig((MSChannel)ch);
	for (int ch = CLK0; ch <= CLK7; ch++) CLKConfig((CLKChannel)ch);

	if (!waitStatusClear(StatusBit_SysInit | StatusBit_PLLA | StatusBit_PLLB)) return 1;
	modify(R_STICKY, StatusBit_SysInit | StatusBit_PLLA | StatusBit_PLLB, 0);
	if (f_CLKIN != 0) {
		if (!waitStatusClear(StatusBit_CLKIN)) return 1;
		modify(R_STICKY, StatusBit_CLKIN, 0);
	}

	for (int ch = CLK0; ch <= CLK7; ch++) CLKPowerCmd((CLKChannel)ch);
	pll_reset_reg_ = ReadRegister(R_PLL_RESET);
	return 0;
}

} // namespace Si5351
} // namespace mculib
