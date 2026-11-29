# AICore OS v0.9 platform preview

Baseline: `v0.8-vmm` commit `05e48f2`. The x86 and ARM64 VM workflows for that baseline passed. This branch implements the first slice of five requested subsystems. It does NOT complete native standalone boot, SSD support, or native TCP/HTTP. No Linux, libc, Python inference, or other host OS services run in the guest kernel. QEMU and model image creation are development/provisioning utilities only.

## 03 — Interrupt & exception

x86-64 installs an IDT in reserved low memory and handles architectural exception vectors 0–31, PIT IRQ0, and APIC spurious vector 255. Boot executes INT3 and briefly unmasks PIC IRQ0 to verify an actual timer interrupt, then masks it and leaves IF clear. Exceptions other than breakpoint halt after a diagnostic (vector/error/RIP/CR2 for page fault). ARM64 has 16 exception-vector slots with general-register preservation and handles the boot BRK test, reading ESR/ELR/FAR; other exceptions halt. ARM GIC, IRQ dispatch, AP IDT, IST/TSS, general fault recovery, preemption and interrupt-driven I/O are NOT implemented. Hosted ring-3 harness skips privileged tests. x86 actual VM and ARM actual VM CI assert interrupt selftests.

## 04 — Hardware discovery

x86 scans legacy PCI configuration I/O (CF8/CFC), bus 0 and discovered PCI bridges; validates RSDP checksum in EBDA/BIOS area and RSDT/XSDT checksum in the mapped address window. ARM64 parses a bounded flattened device tree passed in x0 if present in the boot memory window, counting nodes by name. It does not derive a memory map, GIC, PCIe ECAM or PSCI method from DTB yet. ACPI MADT/MCFG decoding, AML, BAR allocation, PCIe ECAM and real Apple device discovery remain pending. `/system/hardware` indicates observed fields; zero/false means unavailable, not successful discovery.

## 05 — UEFI firmware probe, not a bootloader yet

`make uefi` builds relocatable `build/uefi/BOOTX64.EFI` using clang/lld-link, no libc, EFI application subsystem. It calls UEFI GetMemoryMap and reports conventional RAM and descriptor count, then returns to firmware. This is a preliminary diagnostic; no ExitBootServices, ELF loading, kernel entry, GPT/ESP installer, Secure Boot or ARM64 UEFI handoff. Do not label the EFI file a bootable AICore OS. Existing BIOS and QEMU ARM boot paths remain unchanged. Test it only on a disposable EFI image/VM, not by replacing the installed system's EFI file.

## 06 — Read-only model disk

`fs/vfs.c` provides a bounded read-only single-file volume (AICFS1): 512-byte header with magic + little-endian payload size, then a contiguous `model.ram` payload. `drivers/storage/ata.c` probes the legacy primary IDE slave, LBA28 PIO only, no writes. The BSP may auto-load AQW+ATK1 from this disk when the existing RAM payload is absent. It pins the model memory using PMM before reading. A failed read may leave the reserved range pinned until reboot; there is no checksum/signature or model update yet. Modern NVMe/AHCI, GPT/FAT, general VFS directories, writable FS, ARM storage, and model download remain pending. Use a separate image, never an existing physical disk.

```sh
make all qwen-test
python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram
python3 tools/model_disk.py build/fixture.ram build/model.aicfs
qemu-system-x86_64 -machine pc -cpu max -m 64M -smp 1 \
  -drive file=build/aicore.img,format=raw,if=ide,index=0,snapshot=on \
  -drive file=build/model.aicfs,format=raw,if=ide,index=1,snapshot=on \
  -display none -serial stdio -monitor none -nic none
```

Expect `Model loaded from AICFS disk` and `qrun 4 3 7` -> `17 17 17 17` with the synthetic fixture. This example is an expected acceptance path, not a local VM log. For a real AQW/ATK1 model use the existing provisioned RAM payload and enough RAM (within the current mapped 1 GiB). AICFS is a transitional format, not a replacement for FAT/NVMe.

## 07 — Native Ethernet first stage

x86 `RTL8139` PCI I/O BAR driver, physical DMA ring allocated by PMM, polled RX/TX, ARP reply and IPv4 ICMP echo reply for static 10.0.2.15. No native TCP/UDP, IP routing, DHCP, DNS, TLS, or ARM NIC. Existing HTTP/SSE still runs over serial; the bridge has NOT been removed. The native Ethernet test uses QEMU socket NIC backend with raw Ethernet frames, independent of the HTTP serial control channel. Use only on isolated test network. No authentication or network hardening. No native networking claim until actual VM acceptance passes.

## Build and tests

```sh
make all qwen-test pmm-test vmm-test platform-test rest-test chat-test uefi
make -f Makefile.arm64 arm64
python3 tests/vm_test.py
python3 tests/platform_vm_test.py
python3 tests/arm64_vm_test.py --cores 1,2,4
```

The x86 hosted tests need permission to map low addresses. `platform-test` is an ordinary host unit test of parser/VFS/frame logic. `platform_vm_test.py` uses synthetic model data from `make chat-test`, attaches a second IDE disk without a model RAM loader, checks chat, and exchanges ARP/ICMP through a virtual RTL8139 NIC. ARM CI checks BRK return. No QEMU executable is installed in the development container; local results do not establish actual interrupt delivery, disk I/O, NIC DMA or firmware boot. Real Qwen3, physical SSD, NIC, UEFI and Apple Silicon boot are not validated for this branch.
