ENTRY(_start)
SECTIONS {
  . = 0x40200000;
  .text : { KEEP(*(.text.boot)) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) }
  . = ALIGN(4096);
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(16); }
  __bss_end = .;
  .stacks (NOLOAD) : { . = ALIGN(16); . += 0x20000; __stack_top = .; __ap_stacks = .; . += 8 * 0x20000; }
  /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
  ASSERT(. < 0x41000000, "ARM kernel overlaps launcher config")
}
