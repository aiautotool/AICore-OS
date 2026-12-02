# ADR 0001: validate PCI resources before controller access

## Context and problem

The x86 PCI implementation enumerates devices but has no driver/device ownership manager, mapping API or DMA isolation. Work on `origin/v1.2-polish` at `76e980d` adds useful BAR and xHCI layout validation as well as PCI configuration serialization and a BAR sizing routine. The sizing routine explicitly requires an exclusively owned, quiesced and unbound endpoint; this branch has no mechanism to establish that precondition. PCI BAR sizing changes configuration and can disrupt a live device.

## Decision

Port only the pure BAR value/aperture and xHCI layout validation logic into `drivers/pci/resource.{h,c}`, with host tests and both x86/ARM64 builds. Inputs are copied values; these routines perform no PCI, MMIO, DMA or controller operations. A representable exclusive aperture end is required, including at the 64-bit boundary. Failed calls preserve output values. xHCI offsets are bounded and disjoint within an independently established aperture.

No runtime caller is added. The functions are validation primitives, not controller discovery, authorization to map a BAR, a driver, or evidence that hardware is safe to access. Unsupported or unusual layouts may be rejected conservatively.

## Alternatives and trade-offs

- Merge the other branch wholesale: rejected because the branches diverged and contain unrelated boot, GUI and SMP work.
- Import BAR sizing now: deferred because software-enforced exclusive ownership and quiescence do not exist. At the time of this decision PCI config I/O was not serialized; [ADR 0002](0002-pci-configuration-lock.md) subsequently added a configuration transaction lock. Ownership and quiescence are still not implemented.
- Do nothing: would delay deterministic bounds tests that do not access hardware.

A separate module and conservative bounds checks add small code and test cost. The validation code does not affect runtime I/O or inference and is not a performance improvement.

## Security and migration

Treat device-provided values as untrusted; obtain aperture only from a verified resource allocator or an exclusively claimed and quiesced endpoint. Future work must define ownership lifecycle, PCI configuration locking, interrupt masking, mapping attributes, DMA lifetime, teardown and recovery, and verify all of them before any controller writes. Reject invalid data rather than guessing sizes. Do not probe physical devices for tests.

## Rollback

Remove the pure module and its tests/build references if superseded. No device state, on-disk format, network API or boot handoff changes need migration or rollback.
