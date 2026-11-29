ENTRY(uefi_start)
SECTIONS {
  . = 0x2000000;
  .text : { KEEP(*(.entry)) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) }
  . = ALIGN(16);
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) }
  __bss_end = .;
  /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
  ASSERT(__bss_end < 0x2800000, "kernel collides with stack")
}
