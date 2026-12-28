// DipStick (GPL v3 or later), Si5351 comparison test (see README.md).
// Runs the NanoVNA V2's own Si5351 code (synthesizers.cpp, unmodified) on one driver, old or
// new, picked by the include path, against a simulated register file, and records every write.
// Usage: t <scenario> <seed> <logfile>   Prints counts and a hash of all writes.
#include <board.hpp>
#include "synthesizers.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>

using namespace mculib::Si5351;

namespace board { FakeI2C si5351_i2c; Si5351Driver si5351; }

static uint8_t regs[256];
static FILE *logfile;
static unsigned long long nwrite, nburst, nread, h = 1469598103934665603ULL;
static void rec(uint8_t kind, uint8_t a, uint8_t v) {
	uint8_t b[3] = {kind, a, v};
	fwrite(b, 1, 3, logfile);
	for (uint8_t x : b) { h ^= x; h *= 1099511628211ULL; }
}
uint8_t board::FakeI2C::read_si5351(uint8_t dev, uint8_t a) {
	if (dev != 0xC0) abort();
	nread++;
	return regs[a];
}
int board::FakeI2C::write(uint8_t dev, uint8_t a, uint8_t v) {
	if (dev != 0xC0) abort();
	nwrite++; regs[a] = v; rec('W', a, v);
	return 0;
}
int board::FakeI2C::write(uint8_t dev, const uint8_t *d, int n) {
	if (dev != 0xC0) abort();
	nburst++; rec('S', d[0], (uint8_t)n);
	for (int i = 1; i < n; i++) { regs[(uint8_t)(d[0] + i - 1)] = d[i]; rec('B', (uint8_t)(d[0] + i - 1), d[i]); }
	return 0;
}

// main2.cpp, BOARD_REVISION 2 with a 24 MHz crystal: IF and the update order
static int lo_freq = 12000;
static int si5351_update(uint32_t f) {
	static uint32_t prev = 0;
	lo_freq = f >= 100000 ? 12000 : 6000;                     // updateIFrequency()
	int ret = synthesizers::si5351_set(f + lo_freq, f);       // si5351_doUpdate()
	if (f < prev) synthesizers::si5351_set(f + lo_freq, f);
	prev = f;
	return ret;
}

int main(int argc, char **argv) {
	if (argc < 4) return 2;
	const char *sc = argv[1];
	std::mt19937_64 rng(strtoull(argv[2], 0, 10));
	logfile = fopen(argv[3], "wb");
	if (!strcmp(sc, "v2") || !strcmp(sc, "quirk")) memset(regs, 0, sizeof regs);
	else for (auto &r : regs) r = (uint8_t)rng();
	regs[0] = 0;                                              // status: ready, both PLLs locked
	unsigned long long rets = 0;

	if (!synthesizers::si5351_setup()) { puts("setup failed"); return 1; }
	rec('I', 0, 0);                                           // end of Init

	if (!strcmp(sc, "v2") || !strcmp(sc, "randinit")) {
		const uint32_t ranges[][2] = {{10000, 140000000}, {1000000, 30000000}, {100000000, 140000000},
			{10000, 1000000}, {50000, 200000}, {400000, 1100000}, {90000000, 110000000}, {3500000, 4000000}};
		for (auto &r : ranges)
			for (int npts : {11, 101, 201, 401, 1024})
				for (int rep = 0; rep < 2; rep++)
					for (int i = 0; i < npts; i++)
						rets += si5351_update(r[0] + (uint32_t)((uint64_t)(r[1] - r[0]) * i / (npts - 1)));
		std::uniform_real_distribution<double> lg(std::log(10000.0), std::log(140000000.0));
		int n = !strcmp(sc, "v2") ? 300000 : 20000;
		for (int i = 0; i < n; i++) rets += si5351_update((uint32_t)std::exp(lg(rng)));
		for (uint32_t edge : {500000u, 1000000u, 100000000u, 140000000u, 100000u})
			for (int d = -50; d <= 50; d++) rets += si5351_update(edge + d * 7);
	} else if (!strcmp(sc, "fuzz")) {
		auto &s = board::si5351;
		for (int i = 0; i < 200000; i++) {
			int what = rng() % 7;
			if (what == 0) {                                  // a PLL, with P2 and P3 under 2^16 (see "quirk")
				int ch = rng() % 2;
				s.PLL[ch].PLL_Clock_Source = rng() % 2 ? PLL_Clock_Source_XTAL : PLL_Clock_Source_CLKIN;
				s.PLL[ch].PLL_Multiplier_Integer = 15 * 128 + rng() % (75 * 128);
				s.PLL[ch].PLL_Multiplier_Numerator = rng() % 4 ? rng() % 65536 : 0;
				s.PLL[ch].PLL_Multiplier_Denominator = 1 + rng() % 65535;
				if (rng() % 8 == 0) { s.PLL[ch].PLL_Multiplier_Integer &= ~127u; s.PLL[ch].PLL_Multiplier_Numerator = 0; }
				s.PLLConfig((PLLChannel)ch);
			} else if (what == 1) {                           // a multisynth
				int ch = rng() % 8;
				uint32_t c = 1 + rng() % 1048575;
				int k = rng() % 4;
				s.MS[ch].MS_Divider_Integer = k == 0 ? 4 : k == 1 ? 6 : 8 + rng() % 2041;
				s.MS[ch].MS_Divider_Numerator = rng() % 3 ? rng() % c : 0;
				s.MS[ch].MS_Divider_Denominator = c;
				s.MS[ch].MS_Clock_Source = rng() % 2 ? MS_Clock_Source_PLLB : MS_Clock_Source_PLLA;
				s.CLK[ch].CLK_R_Div = (CLKRDiv)((rng() % 8) << 4);
				s.MSConfig((MSChannel)ch);
			} else if (what == 2) {                           // an output
				int ch = rng() % 8;
				auto &k = s.CLK[ch];
				k.CLK_Clock_Source = (CLKClockSource)((rng() % 4) << 2);
				k.CLK_QuarterPeriod_Offset = rng() % 128;
				k.CLK_R_Div = (CLKRDiv)((rng() % 8) << 4);
				k.CLK_Invert = rng() % 2 ? ON : OFF;
				k.CLK_Disable_State = (CLKDisableState)(rng() % 4);
				k.CLK_I_Drv = (CLKIDrv)(rng() % 4);
				k.CLK_Use_OEB_Pin = rng() % 2 ? ON : OFF;
				s.CLKConfig((CLKChannel)ch);
			} else if (what == 3) {
				int ch = rng() % 8;
				s.CLK[ch].CLK_Enable = rng() % 2 ? ON : OFF;
				s.CLKPowerCmd((CLKChannel)ch);
			} else if (what == 4) s.PLLReset((PLLChannel)(rng() % 2));
			else if (what == 5) s.PLLReset2();
			else rets += si5351_update(10000 + rng() % 139990000);
		}
	} else if (!strcmp(sc, "quirk")) {                        // PLL B with P2 and P3 over 2^16
		auto &s = board::si5351;
		s.PLL[0].PLL_Multiplier_Integer = 36 * 128; s.PLL[0].PLL_Multiplier_Numerator = 0x34567; s.PLL[0].PLL_Multiplier_Denominator = 0x9ABCD;
		s.PLLConfig(PLL_A);
		s.PLL[1].PLL_Multiplier_Integer = 30 * 128; s.PLL[1].PLL_Multiplier_Numerator = 0x12345; s.PLL[1].PLL_Multiplier_Denominator = 0x56789;
		s.PLLConfig(PLL_B);
		printf("quirk: reg31 (PLL A top bits) = %02x, reg39 (PLL B top bits) = %02x, should be 93 and 51\n", regs[31], regs[39]);
	}
	fclose(logfile);
	printf("%-8s writes %llu bursts %llu reads %llu returns %llu hash %016llx\n", sc, nwrite, nburst, nread, rets, h);
	FILE *rf = fopen((std::string(argv[3]) + ".regs").c_str(), "wb");
	fwrite(regs, 1, 256, rf);
	fclose(rf);
	return 0;
}
