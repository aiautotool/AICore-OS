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


### 2026-12-01 — GOP console correction
197aff626b96ed128efd7ac89d7663c28b70024f: align scroll cursor to console row grid, protect dashboard area during clearing, erase backspace glyph. Code committed; build/QEMU graphics and physical acceptance pending. Next run: execute empty graphics test and add guarded framebuffer host regression across RGB/BGR and non-multiple-of-16 heights; native xHCI/HID/storage still open. No main/dev-latest promotion.

### 2026-12-01 — guarded GOP regression
8388d49 adds tests/gop_test.c; 4907cfd adds make gop-test. Covers 116 RGB/BGR height combinations, scroll, padding/canaries and invalid framebuffer size. Host execution and QEMU graphics pending; commit workflow lookup returned 0 PR-triggered runs (not evidence of no push CI). Next run execute host regression, fix failures, then QEMU graphics and xHCI/HID. Physical validation pending; main/dev-latest unchanged.

### 2026-12-01 — GOP right-edge and partial-row correction
88e74ff handles backspace before wrapping and scrolls only complete glyph rows, clearing the entire last row and residual pixels. 66d55a7 adds right-edge erase/retype regression across existing 116 configurations. Local git ls-remote failed DNS resolution for github.com; no local checkout or executed host/QEMU test. PR-filtered workflow lookup for previous checkpoint returned zero runs. Next: make gop-test and graphical offline QEMU acceptance in Codespaces; xHCI/HID/storage and physical validation pending. No main/dev-latest promotion.

### 2026-12-01 — GOP malformed physical ranges
45a3517 rejects unaligned framebuffer addresses and overflowing physical ranges before writes. b770ad9 adds malformed-range regression cases to all 116 configurations. PR-filtered CI lookup: []. Host execution and QEMU graphics remain pending; next execute make gop-test and graphical acceptance, then xHCI/HID. No physical acceptance or branch promotion.

### 2026-12-01 — CI acceptance wiring
Push run 46587241013 on 21fcf4b completed successfully (BIOS/host suite, not GOP regression or OVMF graphics). Root cause of missing UEFI CI on v1.0: uefi-test.yml push branch filter omitted v1.0. Commit 70c844e adds v1.0, make gop-test, offline --empty --graphics acceptance and PPM artifact; existing model-bearing UEFI test retained. New CI pending verification; inspect actual jobs/logs and fix failures before claiming graphical acceptance. Native xHCI/HID/storage, Wi-Fi and HTTPS cache remain open; physical validation pending. No main/dev-latest promotion.

### 2026-12-01 — graphical acceptance coverage
f3bf75f adds network panel and visible white status glyph checks to actual QEMU screenshot acceptance, beyond background colors. Not executed in this run; PR-only workflow lookup cannot establish push CI outcome. Next: execute GOP host regression and offline graphics acceptance, then native xHCI/HID; physical validation pending. No main/dev-latest promotion.
