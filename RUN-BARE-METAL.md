# AICore OS — x86-64 UEFI USB preview (v0.13)

This is the first bare-metal **boot path**, not a physical hardware qualification. The guest is the same freestanding CPU-only kernel and GGUF engine. No Linux, host inference, or runtime firmware services are used after handoff. The BIOS and ARM64 QEMU boot paths remain supported separately. Apple Silicon physical boot is not supported.

## Build and prepare a fresh USB image

On an x86-64 Linux development machine (or x86-64 build VM): install gcc, binutils, make, clang, lld, Python 3 and NumPy. Run:

```sh
make all uefi gguf-chat-test
python3 tests/uefi_image_test.py
# First diagnostic: a small synthetic model, not a useful LLM.
python3 tools/uefi_usb.py --efi build/uefi/BOOTX64.EFI \
  --kernel build/uefi/kernel.elf --model build/qwen3-chat-fixture.gguf \
  --output build/aicore-usb-demo.img
```

For real inference, replace the model argument with a locally obtained, integrity-checked Qwen3 dense Q4_K_M GGUF, e.g. the 0.6B model. The single FAT32 file must be smaller than 4 GiB. The image builder creates a *new regular image file* with protective MBR, primary/backup GPT, a FAT32 EFI System Partition, two FATs, `/EFI/BOOT/BOOTX64.EFI`, `/KERNEL.ELF` and optional `/MODEL.GUF`. It refuses to overwrite existing paths. Do not point it at a physical drive.

Use a spare USB stick and a trusted image writer (Rufus in DD mode or Etcher); confirm the target by capacity and device name. Writing an image erases the target USB. Never select the internal system disk. Use the PC's one-time boot menu to select the UEFI USB entry. Unsigned EFI requires a test machine that allows unsigned UEFI applications (Secure Boot is not implemented; do not disable protections on a managed or production machine). No installation to an internal disk occurs. The image is a preview and has **not yet been booted on a physical PC**. Keep the installed OS and backups intact.

## What the loader does

- UEFI PE32+ application with actual base relocation; reads ELF64 PT_LOAD segments via the boot device's Simple File System. Allocates the x86 kernel at 8 MiB; rejects bad ELF bounds and unsupported firmware paging mode rather than overwriting allocated firmware memory.
- Reads an optional GGUF directly via firmware before `ExitBootServices` (up to FAT32 limit, contiguous loader allocation). It is pinned until reboot; unload releases metadata/tokenizer/workspace/KV, not firmware-loaded weight memory. Reload reuses pinned weights. This is not native xHCI or demand-paged model storage.
- Captures the final firmware memory map and ACPI RSDP; retries invalid map keys; transfers via SysV ABI to a separate x86-64 entry point with its own stack, GDT, CR3, IDT and CPU state. Only conventional RAM is available to PMM, above 16 MiB and below 128 GiB. The firmware loader, kernel, map, page tables and model are excluded by descriptor type. Does not reclaim firmware boot services memory. 2 MiB identity map pages, 128 GiB ceiling, no 5-level paging or PCID. Heap uses a dedicated PDPT slot. No global W^X yet.
- Uses current GOP RGB/BGR framebuffer for a native desktop and PS/2 keyboard/mouse where available. COM1 serial shell remains available. USB HID is not implemented. No COM2 REST on UEFI.
- Validates ACPI RSDP, root and MADT checksums and reports enabled CPU counts. PCI scanning counts xHCI controllers but does not operate them. On UEFI QEMU only, experimental AP startup uses MADT IDs, cross-checks fw_cfg and targets legacy xAPICs individually. The older BIOS path uses fw_cfg broadcast. Physical hardware startup remains unsupported.
- Does not access internal disk through storage drivers on the UEFI path. It does not install the OS or write model data back to the USB.

## Experimental LAN access (opt-in, isolated network only)

By default, network is disabled for the UEFI USB path. Add `--network` when building a separate image or add an empty `NET.ON` file at the FAT root to allow the existing RTL8139 driver. Only RTL8139 PCI I/O-port Ethernet is implemented on x86; modern Intel/Realtek devices and Wi-Fi are unsupported. DHCP may obtain a LAN IP; the console prints the detected IP. API listens at port 8080 with **no authentication/TLS**. Do not expose it to the Internet or a shared/untrusted network. The host development gateway is not part of bare-metal boot. If no supported NIC, use COM1 diagnostic shell or read the screen. There is no USB keyboard input yet.

## VM acceptance

On Linux install `qemu-system-x86` and `ovmf`, then:

```sh
make all uefi gguf-chat-test
python3 tests/uefi_image_test.py
python3 tests/uefi_vm_test.py
```

The latter boots OVMF from a GPT FAT32 **USB mass-storage device** using QEMU xHCI (firmware USB driver), no legacy BIOS or QEMU model RAM injection. It checks kernel selftests, UEFI memory source, model handoff, native TCP chat and SSE using a synthetic GGUF. This is not physical hardware evidence. QEMU/OVMF VM tests are not physical hardware acceptance.

Remaining: relocatable kernel for firmware reserving the fixed base; native xHCI/USB storage and HID; physical NVMe/AHCI drivers; real Ethernet drivers; ACPI MADT/AP startup; secure boot, native API auth/TLS; qualified physical hardware and real model performance. UEFI images are unsigned and for isolated testing only.
