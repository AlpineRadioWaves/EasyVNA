/* NanoVNA-F V2 Rev.C (GigaDevice GD32F103VE: 512 KB flash, 64 KB RAM).
 *   0x08000000  64 KB   the U-disk bootloader (never touched)
 *   0x08010000  176 KB  the application (this image)
 *   0x0803C000  44 KB   settings and calibrations (FLASH2_BASE, see hw.h)
 *   0x08048000          where the stock firmware keeps its own settings (left alone)
 */
MEMORY {
  FLASH (rx)  : ORIGIN = 0x08010000, LENGTH = 176K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
  .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  .bss  : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  /* keep at least 6 KB for the stack */
  ASSERT(_ebss + 6144 <= _estack, "Rev.C: not enough RAM left for the stack")
}
