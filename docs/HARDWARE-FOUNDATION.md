# Hardware Foundation — current evidence

This is a development status, not a physical-hardware compatibility claim.

- UEFI boot media is model-free and offline by default. `make usb-image-with-model` explicitly provisions a verified default Qwen3 model on the build host. The guest does not download models.
- UEFI ACPI discovery validates RSDP, root table and MADT bounds/checksums and reports enabled, online-capable and disabled processor counts, x2APIC records and local APIC address. On UEFI QEMU, validated legacy xAPIC IDs are used for directed application-processor startup; the firmware map must agree with QEMU fw_cfg. Physical systems remain single-worker.
- PCI enumeration counts xHCI controllers by class code; no controller registers are touched and USB keyboards, mice and storage are not supported by the kernel. Boot-HID configuration parsing and report decoding are separately tested, but are not wired to an xHCI driver or the desktop. USB boot in QEMU uses the UEFI firmware driver before ExitBootServices.
- On UEFI QEMU, the experimental SMP path starts each enabled AP by its MADT ID after strict legacy-xAPIC checks; the older BIOS path still uses QEMU fw_cfg and broadcast. This is not physical-machine startup support.
- Native chat yields to PS/2 input between transformer layers. Page navigation, cancellation and status refresh are cooperative; a long tensor operation can still delay input. TCP requests, model loading and storage do not run concurrently with inference. This is not a preemptive scheduler.
- QEMU/OVMF, synthetic model and screenshot tests do not establish Intel or AMD physical boot, USB device operation, GUI latency under a real model, or power-loss safety.

Next engineering gates: validate and map the firmware-described LAPIC, design bounded per-AP startup and failure handling with CPU-topology checks; implement xHCI ownership handoff, DMA/rings, enumeration and HID/storage with independent failure recovery; then measure interaction latency during real inference and qualify explicitly listed Intel and AMD systems. Until those gates pass, the OS is an experimental preview.

## PCI resource validation

`drivers/pci/resource.c` validates saved PCI BAR values, sizing masks and xHCI capability layouts without accessing hardware. See [ADR 0001](adr/0001-pci-resource-validation.md). No PCI configuration ownership, BAR sizing transaction, MMIO mapping or xHCI controller driver is implemented by this module. x86 PCI configuration address/data transactions now use an IRQ-saving spinlock; Command updates preserve the adjacent Status word. The lock does not provide device ownership or safe BAR probing. See [ADR 0002](adr/0002-pci-configuration-lock.md).

The proposed ownership, quiescence and hotplug lifecycle is documented in [ADR 0003](adr/0003-device-ownership-plan.md). A standalone software reservation registry is present and tested, but no driver uses it; quiescence and the remaining lifecycle are still designs, not runtime protections.
