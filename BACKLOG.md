# P0 model-free boot

OVMF run 46245445762 starts EFI application but returns Not Found before handoff. Fixed-address allocation at 8 MiB is a hypothesis, not confirmed. Trial moves kernel window to 32–40 MiB, adds stage diagnostics and separate offline/no-model acceptance before existing GGUF chat/SSE regression. Pending CI. Native HTTPS download, writable persistent cache, resume, checksum, hardware drivers remain open. ATA bulk/8B work remains on v0.13-ata-bulk; no promotion of dev-latest or main.

## ATA bulk integration

# Acceptance backlog — 2026-11-29

- P0 8B: run 46209931404 reached interrupt selftest but not TCP readiness within 600 s. ATA single-sector PIO is a plausible bottleneck, not confirmed root cause. Implement bounded multi-sector READ SECTORS and REP INSW; existing VFS bulk path uses it. Re-run all four real models and boot regressions; pending CI. No timeout increase or relaxed assertions.
- P2 UEFI branch 3a4fbfe: BIOS and ARM64 pass; OVMF run 46245445762 fails loader Not Found before handoff. Separate branch, do not promote.
- P0 SMP K-quant, SIMD dispatch/parity, benchmark, dashboard, HVF: pending.
- P1 cache, scheduler, model store, compatibility and storage: pending.
- dev-latest unchanged; no physical hardware acceptance.

2026-11-30: ATA driver integrated on v1.0 at a1f069e05cf9583e890e3827676ba9c5994c20b4. Build and real 8B acceptance pending; no promotion.

## USB boot P0 — regression corrections

- f66f6ee: image test expected obsolete 8 MiB ELF entry; linker now uses 32 MiB. Corrected assertion, not proof of OVMF handoff.
- 92400a2: empty-model VM acceptance removes RTL8139 and user networking and disables default NIC. Actual OVMF run pending.
- Next: verify CI, inspect loader stage diagnostics and fix actual handoff failure; physical USB acceptance remains open. No promotion.


### 2026-11-30 — Codespaces offline USB acceptance
User executed `make all uefi` and `python3 tests/uefi_vm_test.py --empty` in Codespaces on v1.0 and supplied terminal output: PASS model-free offline UEFI USB boot; OVMF USB device boot; ELF loaded; No model: continuing to kernel; PMM/VMM/interrupt/Q8/AI worker selftests PASS; UEFI kernel handoff and selftests: PASS; LAN disabled; QEMU terminated by test harness. Exact tested commit SHA not supplied. This is user-observed QEMU TCG evidence, not independent CI or physical hardware acceptance. Next: record tested SHA, test model-bearing UEFI path, native xHCI/HID/storage and physical USB validation. No promotion to main/dev-latest.


### P0 graphical USB boot acceptance (user requirement)
Offline serial boot PASS is not full USB milestone acceptance. Require native UEFI GOP framebuffer desktop rendered by guest kernel, visible without network or host WebUI, with boot status, model status, network settings and input navigation. Validate framebuffer bounds/pixel format, native keyboard/mouse support, and capture actual QEMU graphical output (not a mockup). Preserve serial fallback. Physical display/input acceptance pending. Prioritize before Wi-Fi and Model Store completion.

## 2026-12-02 — v1.2-polish P0 checkpoint

- 36cf8a6: default `make usb-image` now aliases model-free image; model-bearing image requires explicit `usb-image-with-model`. Build and VM regression pending; no hardware PASS claimed.
- Baseline 106908aa: CI run 46686212769 failed at low-address kernel harness (job 142780763099); job logs endpoint rejected by connector. Run 46686212857 succeeded. Investigate harness before promotion.
- Next: regression test default image without GGUF/network, inspect harness source and failure, native xHCI/HID/storage. Physical validation and native HTTPS cache remain open. No main/dev-latest promotion.

## 2026-12-02 — hosted harness repair

- HEAD 1789a71: run 46698328210 success; run 46698328150 failure, job 142824477949 logs retrieved. REST 12 requests PASS; chat-test timed out reading embedded WebUI body. Kernel binary 144180 bytes exceeds harness copy of 131072 bytes by 13108 bytes. Image builder allows 384 sectors (196608 bytes). dc5f80c aligns hosted copy with image budget; likely truncation cause, pending CI confirmation. No timeout/assertion relaxation.
- Next: inspect CI for dc5f80c and this checkpoint; if chat still fails inspect UART send backpressure and embedded page length. Then default USB offline regression and native xHCI/HID/storage. Physical validation pending. No main/dev-latest changes.

## 2026-12-02 — harness CI recovery and default USB regression

- HEAD 6ccb72c: runs 46708439296 (UEFI) and 46708439273 (BIOS) both succeeded; low-address harness, offline OVMF USB, model-bearing OVMF and native BIOS GGUF tests all passed. This confirms harness recovery in CI, not physical hardware acceptance.
- 4bbacdf: regression invokes actual `make usb-image` and inspects FAT root for exactly EFI and KERNEL.ELF, excluding MODEL.GUF and NET.ON. Existing GPT/FAT and OVMF tests retained. New test pending CI; no local execution claimed.
- Next: check regression CI; wire actual default image into offline VM acceptance, then native xHCI/HID/storage and physical validation. No main/dev-latest promotion.

## 2026-12-02 — default artifact boot acceptance

- HEAD caaad15: UEFI run 46721187573 and BIOS run 46721187246 both completed successfully; UEFI image regression and offline/model-bearing VM steps passed. Earlier regression commit 4bbacdf also passed both workflows (46721156362, 46721156317).
- 1e5c00e: offline OVMF acceptance now invokes the actual public `make usb-image` target with a temporary output path, rather than constructing a separate image directly. Existing model-bearing fixture and offline no-NIC assertions preserved. Pending CI; no local QEMU or physical hardware execution claimed.
- Next: verify new CI, inspect native xHCI/HID/storage code and implement bounded controller initialization/driver tests as applicable. Physical USB, internal disk non-write validation, Wi-Fi and native HTTPS persistent download remain open. No main/dev-latest promotion.

## 2026-12-02 — xHCI discovery foundation

- aa42288: UEFI run 46733141206 and BIOS run 46733141734 completed successfully; actual default USB image offline OVMF step passed. Prior 1e5c00e runs 46733116513 and 46733116491 also succeeded. No physical hardware claim.
- fa1254cc / 46f3f15a: added read-only exact PCI class/subclass/programming-interface lookup (xHCI 0x0c0330), respects multifunction header and absent devices, rejects invalid arguments; reset enumeration state before rescan. No BAR writes, DMA or controller initialization yet. Pending build/CI and dedicated mock PCI tests.
- Next: mock PCI class lookup tests, safe BAR decoding and mapped MMIO bounds, xHCI capability discovery and bounded reset/rings. Native HID/storage, internal disk non-write and physical validation remain open; Wi-Fi/HTTPS cache pending. No promotion.

## 2026-12-02 — PCI memory BAR foundation

- faf8932: runs 46742821551 and 46742821690 completed successfully; preceding discovery commits also passed four workflows. No dedicated PCI class mock acceptance yet.
- 879a654: read-only memory BAR pair decoder, 32/64-bit, rejects I/O, reserved/unsupported types, unassigned base and null output. Does not establish aperture size or map MMIO.
- 7d63322: platform suite adds 11 assertions. Isolated copied helper and assertions compiled locally with cc -std=c11 -Wall -Wextra -Werror and passed; full repository suite pending CI.
- Next: verify CI, mock class discovery, establish trusted BAR aperture and MMIO mapping before xHCI capability access/reset; no DMA or physical acceptance yet. USB HID/storage, internal disk non-write, Wi-Fi and HTTPS cache remain open. No promotion.

## 2026-12-02 — xHCI capability layout validation

- c5900a4: UEFI run 46755344786 and BIOS run 46755344813 succeeded; four preceding BAR commits' workflows also succeeded (46755306012, 46755306027, 46755287293, 46755287439). UEFI job 143029247326 passed default offline and model-bearing VM steps.
- d0ccfc7 / 10f8049e: pure xHCI capability layout decoder and 11 assertions in platform suite, checking operational/port, doorbell and runtime/interrupter ranges, alignment, overlap and overflow-safe bounds against a trusted aperture. No MMIO access or controller writes. Tests authored, not locally executed; CI pending.
- Next: verify platform suite CI; mock PCI discovery and establish trusted BAR aperture and device-memory mapping (existing VMM is RAM heap only), then bounded xHCI reset and DMA rings. Native HID/storage, internal disk non-write, physical USB validation, Wi-Fi and HTTPS cache remain open. No promotion.

## 2026-12-02 — PCI BAR aperture validation

- HEAD 272825c: runs 46765182827 and 46765182938 succeeded; four preceding runs 46765162357, 46765162307, 46765155433, 46765155568 also succeeded. No open issues returned.
- ad1f148 / 967be7e: pure saved BAR sizing-mask decoder and 10 assertions, including 64-bit aperture above 4 GiB, malformed mask, alignment, flags and unchanged outputs on failure. No live PCI writes or MMIO mapping. Tests authored, pending CI; no local execution claimed.
- Next: mock PCI discovery, implement exclusive controller ownership and safe sizing transaction with restoration, device MMIO mapping with cache attributes and alias checks, then bounded reset/rings. Native HID/storage, internal disk non-write, physical USB, Wi-Fi and HTTPS cache remain open. No promotion.

## 2026-12-02 — PCI configuration serialization

- HEAD 1d95c5d: UEFI run 46774934411 and BIOS run 46774934410 jobs completed successfully; no open issues returned. Branch v1.3-hardware-foundation exists but is not selected without user confirmation.
- c15cfe9: serialize x86 CF8/CFC address/data pairs with atomic spinlock and local interrupt masking, restore prior IF state, reject invalid BDF/register arguments. ARM stub unchanged. No BAR probing, DMA or MMIO mapping. Full build and CI pending; no local execution or physical validation claimed. NMI callers must not use this lock; audit any direct CF8/CFC accesses before claiming global serialization.
- Next: audit direct configuration accesses, add mock tests and exclusive multi-register BAR sizing transaction (single-access lock alone is insufficient), then device MMIO mapping and bounded xHCI reset. Graphical USB acceptance, HID/storage, internal disk non-write, physical boot, Wi-Fi and HTTPS cache remain open. No promotion.

## 2026-12-03 — BAR0 command-state hardening

- Baseline 76e980d: UEFI run 46866213640 and BIOS run 46866213634 succeeded; no open issues returned. Branch 2.0 exists but not selected for this milestone.
- 7f8442b: verify full PCI Command word before BAR sizing; attempt disabled state on failed Command restoration. A malfunctioning device may reject writes; failed probe must never bind or enable DMA. No local build or physical acceptance claimed; CI pending.
- Next: mock configuration transaction tests (success, active DMA, rejected disable, failed BAR/Command restore, unchanged outputs), then trusted MMIO mapping and bounded xHCI reset. Physical USB, graphical/input/storage acceptance, Wi-Fi and native HTTPS persistent cache remain open. No main/dev-latest promotion.
