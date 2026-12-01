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
