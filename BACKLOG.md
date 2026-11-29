# Acceptance backlog — 2026-11-29

- P0 8B: run 46209931404 reached interrupt selftest but not TCP readiness within 600 s. ATA single-sector PIO is a plausible bottleneck, not confirmed root cause. Implement bounded multi-sector READ SECTORS and REP INSW; existing VFS bulk path uses it. Re-run all four real models and boot regressions; pending CI. No timeout increase or relaxed assertions.
- P2 UEFI branch 3a4fbfe: BIOS and ARM64 pass; OVMF run 46245445762 fails loader Not Found before handoff. Separate branch, do not promote.
- P0 SMP K-quant, SIMD dispatch/parity, benchmark, dashboard, HVF: pending.
- P1 cache, scheduler, model store, compatibility and storage: pending.
- dev-latest unchanged; no physical hardware acceptance.
