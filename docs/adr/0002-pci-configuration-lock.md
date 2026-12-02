# ADR 0002: serialize PCI configuration mechanism #1

## Context

On x86, configuration mechanism #1 uses the system-wide CF8 address register followed by CFC data access. Previously the two I/O instructions could interleave across CPUs. The RTL8139 and QEMU NVMe drivers also used a 32-bit write to the Command/Status register pair. Their existing code wrote zeros to the Status half, which preserves its write-one-to-clear bits; a narrower word write makes that requirement explicit and avoids writing the Status half at all. Device ownership, hotplug and an IOMMU are not yet implemented.

## Decision

Use a global IRQ-saving spinlock around each CF8/CFC transaction in `drivers/pci/pci_config.c`. Restore the caller's previous interrupt-enable state after unlocking. Reject invalid BDF or unaligned/out-of-range offsets. A separate `pci_update_command` performs a locked vendor-presence check and atomic Command-word read/modify/write using a 16-bit data-port write. It fails if a device is absent or its Command/Status read is all ones. RTL8139 and the existing experimental QEMU NVMe driver use this helper. ARM64 remains unsupported for PCI config and fails closed.

The lock protects configuration transactions only. It does **not** claim a device, make a device quiescent, authorize BAR sizing, prevent removal by hotplug, protect MMIO, or establish DMA safety. It must not be acquired recursively or from an NMI. Generic `pci_write32` is retained for compatibility; callers must not use it for Command/Status where a word update is needed.

## Alternatives and trade-offs

Per-device locks cannot serialize the single address register across devices. Requiring a scheduler mutex is premature and unsuitable inside IRQ context. Disabling local interrupts without a cross-CPU lock is insufficient. This spinlock adds short serialized critical sections and may block indefinitely if a CPU halts holding it; do not use it from faults or NMI. Future hotplug and device ownership require a higher-level lifecycle lock with an explicitly defined lock order.

## Security, migration and rollback

No BAR sizing or new physical-device probing is introduced. Test with mock I/O stress, QEMU RTL8139/NVMe and model/boot regressions; mocks do not prove real interrupt behavior or physical chipset support. A future owner framework must separately control bind/unbind, DMA enable, quiescence, resource mapping and teardown. Revert this commit to restore the prior API implementation and driver call sites; no persistent media format or user ABI migration is involved.
