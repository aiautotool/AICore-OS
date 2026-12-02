# ADR 0003 (proposed): device ownership and quiescence

Status: a standalone software reservation primitive is implemented. Existing drivers do not use it; device ownership, quiescence and authorization to size BARs or operate xHCI are not implemented.

## Context and problem

PCI configuration locking prevents interleaved CF8/CFC transactions; it does not prevent another driver, DMA-capable device, firmware interaction or hotplug from changing device state. The experimental QEMU NVMe and RTL8139 drivers currently initialize hardware directly and are not governed by an exclusive device manager. A PCI BAR sizing operation can disrupt a device and must not be enabled merely because its Bus Master Enable bit is clear.

## Proposed lifecycle

A future manager owns the enumerated device record and its lifetime. The intended transitions are:

```text
DISCOVERED -> CLAIMED -> QUIESCING -> QUIESCED -> BOUND -> STOPPING -> QUIESCED -> RELEASED
                                  \-> FAILED
Any live state -> REMOVED (hot-unplug detection)
```

- `CLAIMED`: one driver identity owns a generation-tagged handle; competing claims fail. Enumeration alone never grants permission to write configuration or map resources. A stale handle fails after removal/re-enumeration, preventing accidental reuse of a BDF.
- `QUIESCING`: only the claiming driver may request this transition. Stop new submissions, mask device interrupts and disable engine-specific DMA using a device-specific, bounded stop procedure; confirm completion before considering DMA memory reusable. Merely clearing PCI bus mastering is insufficient evidence of completed DMA. Timeout, missing driver stop knowledge, device disappearance or failure goes to `FAILED` or `REMOVED`, not `QUIESCED`.
- `QUIESCED`: resource probing may be considered only when no other owner or firmware handoff obligation remains, DMA is confirmed stopped, and restoration can be verified. Devices with unknown ownership, bridge functions or unsupported configuration access remain unavailable. MMIO must only use an independently verified aperture and correct page attributes.
- `BOUND`: tracks IRQ ownership, MMIO mappings, pinned DMA buffers and driver state. Release is denied while any resource remains live. IOMMU isolation is required before claiming protection against malicious or faulty devices; without it the supported scope is a trusted isolated QEMU environment.
- `STOPPING`: disable new work and follow the same bounded device-specific quiescence procedure before releasing resources. If safe teardown cannot be proven, retain/quarantine DMA pages and mappings until reset or reboot rather than reusing them.

## Concurrency and lock order

The manager must serialize claim/state changes separately from the short PCI CF8/CFC lock. Proposed ordering is device-lifecycle synchronization before PCI configuration transaction lock; never call back into a driver or wait for DMA while holding the config lock. No config access from NMI or recursively. Interrupt handlers must not take a sleeping lifecycle lock. Do not introduce per-device locks until interactions with a real scheduler, interrupt contexts and future hotplug workers are specified and tested.

## Alternatives and trade-offs

An honor-system `owned` boolean is rejected: it cannot prevent two owners or stale handles. Clearing BME alone is rejected as proof of quiescence. A universal reset is rejected because device-specific reset and outstanding DMA semantics differ. A capability/token model adds bookkeeping and a small state-machine cost, but makes ownership and cleanup explicit.

## Acceptance and migration

Before any BAR sizing is integrated: unit-test concurrent claims, stale generations, failed claim without side effects, reentrant operations, stop timeout, unplug during quiescence, and resource-release ordering using a mock device backend. Then test a dedicated QEMU device and failure injection with disposable media; physical devices require a named support matrix and recovery procedure. Prove the caller actually possesses a live handle immediately before hardware access and preserve decoding disabled on failed restoration. Independent security review and IOMMU integration are separate gates.

The standalone `drivers/pci/reservation.c` primitive serializes reservations by BDF and rejects stale handles, but is not integrated with drivers and cannot authorize hardware access. It has no interrupt-context support, quiescence, DMA management or hotplug handling. Migrate one driver at a time only after its stop/reset procedure is verified; retain the existing QEMU boot path until replacement passes. Rollback is to leave the registry unused and keep BAR probing disabled.
