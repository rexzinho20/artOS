ENTRY(_start)

SECTIONS
{
  . = 0x10000;
  .start : { *(.start) }
  .text : { *(.text) }
  .rodata : { *(.rodata*) }
  .data : { *(.data) }
  __bss = .;
  .bss : { *(.bss) *(COMMON) }
  __end = .;
}
