/* DipStick hal (GPL v3 or later): the NanoVNA V2's processor family. See hal/README.md.
 * The GD32F303 in the V2 is handled as an STM32F1 by libopencm3. */
#pragma once
#if !defined(MCULIB_DEVICE_STM32F103)
#error "The DipStick hal supports the NanoVNA V2's GD32F303 only (built as MCULIB_DEVICE_STM32F103)"
#endif
#define MCULIB_DEVICE_FAMILY_STM32
#define MCULIB_DEVICE_SUBFAMILY_STM32F1
