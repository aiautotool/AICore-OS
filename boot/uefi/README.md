# UEFI x86-64 USB boot preview

`make uefi` builds a PE32+ loader and a separate ELF64 kernel entry. It loads the kernel and optional GGUF from the firmware boot filesystem and exits boot services. See [RUN-BARE-METAL.md](../../RUN-BARE-METAL.md) for image creation, test instructions, and limitations. The earlier `probe.c` is retained as historical source, not used by the build.
