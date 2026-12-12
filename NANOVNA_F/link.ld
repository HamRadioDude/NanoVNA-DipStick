/* Original NanoVNA-F (STM32F103VE: 512 KB flash, 64 KB RAM), hardware check build.
 *   0x08000000  64 KB   the U-disk bootloader (never touched)
 *   0x08010000          the application (this image; the stock firmware goes here too)
 * This build uses 32 KB of RAM and never writes to the flash.
 */
MEMORY {
  FLASH (rx)  : ORIGIN = 0x08010000, LENGTH = 64K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
  .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  .bss  : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
}
