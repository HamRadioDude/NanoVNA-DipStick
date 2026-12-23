# NanoVNA-F V2 stock firmware: reference for the USB console

What the stock SYSJOINT firmware does, kept as the reference for DipStick's USB port on the F V2.

## Clock and D+ pull-up (Rev.C, stock App v0.5.0)

Found by running the stock `update.bin` (App v0.5.0, from sysjoint.com) in an emulator from its reset vector
up to its first write to the USB peripheral (CNTR, 0x40005C40), logging every write to the clock and GPIO registers.

- **Clock:** RCC_CFGR = 0x0011A40A when USB starts, unchanged since clock set-up. That is a 12 MHz crystal x 6 =
  72 MHz, AHB /1, APB1 /2, APB2 /2, ADC /6, USB = PLL / 1.5 = 48 MHz. FLASH_ACR = 0x12. The GD32's
  extra clock register (0x4002102C) and CFGR bit 27 (PLLMF[4] on GD32) are not written.
- **D+ pull-up: GPIO PC10, active high.** Just before the first USB register write, stock sets PC10 high
  (GPIOC_BSRR = 0x400) and makes it a push-pull output (GPIOC_CRH = 0x388). PA11 and PA12 are never
  configured as GPIO. This matches the original NanoVNA-F's `MY_USBDP_IO_Init()` (flyoob/NanoVNA-F,
  Src/main.c), which drives PC10 high right before `MX_USB_DEVICE_Init()`. To make the PC see a fresh device,
  PC10 is held low for a short time and then driven high again.

The board's processor, read from a teardown photo of a REV:C board (Kerry Wong, 2022): GigaDevice GD32F103VET6,
12.000 MHz crystal (Y1).

## Console replies

`*.txt` are the stock firmware's replies to each command, byte for byte (echo, output, `ch> `), recorded with
`tools/fv2_capture.py` on a Rev.C unit (LCD 008000) running stock 0.5.0 (build "Jun 24 2022 - 10:38:28 CST", the same file the emulator ran). `timing.csv` has the time for each. (The unit's
serial number reply and its USB descriptor listing are left out of the repository.)

What matters for PC programs:
- **`scan` prints nothing in stock 0.5.0**, whatever the mask: it only sweeps (about 1.4 s for 101 points), and
  the results are then read with `frequencies` and `data 0` / `data 1`. NanoVNA-Saver chooses by `version`:
  below 0.7.1 it uses `scan` then `frequencies` and `data`; from 0.7.1 it uses `scan ... 0b001` and `scan ... 0b110`
  and reads the lines they print. DipStick's console answers both ways.
- `data` lines are two numbers with six decimals (`1.003516 0.015097`); an unknown command answers
  `Command not recognised.`; `pause` and `resume` answer nothing but the prompt.
- USB: SYSJOINT, "NanoVnaPro Virtual ComPort", 0483:5740, CDC ACM, 64-byte bulk endpoints, 100 mA.
