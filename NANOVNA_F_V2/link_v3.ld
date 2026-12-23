/* NanoVNA-F V3 (Artery processor; the stock image shows at least 512 KB flash and more than 96 KB RAM).
 * The size of the flash is not known, so nothing above the first 512 KB is used:
 *   0x08000000  64 KB   the U-disk bootloader (never touched)
 *   0x08010000  224 KB  the application (this image); the stock image is larger still
 *   0x08060000  52 KB   DipStick's settings and six calibrations (FLASH2_BASE in hw.h)
 * Up to V0.3 the application had 176 KB and the settings were at 0x0803C000: 2.0 with the PORT 2
 * screens does not fit in that, so an update from V0.3 starts with fresh settings.
 */
MEMORY {
  FLASH (rx)  : ORIGIN = 0x08010000, LENGTH = 224K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 96K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
  .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  .bss  : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
