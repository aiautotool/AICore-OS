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
