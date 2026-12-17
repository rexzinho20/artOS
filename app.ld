ENTRY(main)

SECTIONS
{
  . = 0x60000;
  .text : { *(.text) }
  .rodata : { *(.rodata*) }
  .data : { *(.data) }
  .bss : { *(.bss) *(COMMON) }
}
