# Project state

Last updated: 2026-12-02. This file tracks the local development state; it does not certify physical hardware.

- **Active branch:** `v1.3-hardware-foundation`.
- **Approved baseline:** `6bbbe2f203ed56d4b860ece9b63a8036f727fe02` (explicitly named by owner). Remote branch matched after explicit fetch on 2026-12-02; working tree was clean.
- **Last verified runtime commit:** `6bbbe2f` (clean isolated x86 source build and offline QEMU boot; repeatable bit-for-bit reproducibility remains unverified). Subsequent changes in this slice are CI/docs only.
- **Latest engineering commit before this state update:** `35ec077` (CI acceptance gates; hosted CI unverified).
- **Milestone / task:** A, Foundation Stabilization: initial audit, baseline evidence, UEFI CI regression gates.
- **Last successful build:** 2026-12-02: x86 Linux/amd64 Docker clean build from a fresh `git archive` of `6bbbe2f`, UEFI loader on macOS, and ARM64 cross-build (`make -f Makefile.arm64 arm64`, incremental). Bit-for-bit reproducibility has not been checked.
- **Last successful boot:** 2026-12-02 QEMU TCG/OVMF UEFI USB: offline 1 CPU; offline 4 CPUs with GOP screenshot/navigation; synthetic GGUF 6 CPUs with noncontiguous APIC IDs, native DHCP/HTTP, SSE and model unload/reload. No physical x86 boot in this session.
- **Completed in this slice:** initial source-boundary audit and dependency roadmap; local regression runs; UEFI workflow extended to include parser tests, graphical boot and sparse-APIC fixture, retaining screenshots and serial logs. Hosted GitHub CI for workflow change has not yet run.
- **Pending:** repeatable hermetic builds; broad line-by-line and security review; reconcile independently advanced `origin/v1.2-polish`; native xHCI/HID/storage; safe SMP and device support on physical machines; process isolation, scheduler and syscalls; durable VFS; guest API security. See feature matrix and roadmap.
- **Failures / regressions:** direct macOS `make uefi` attempted to compile x86 sources with Apple ARM64 host compiler and failed on `-mno-avx` / `-msse2`; x86 Linux Docker toolchain was used instead. x86 link reports RWX LOAD segment. No newly observed runtime regression, not a full regression-suite claim.
- **Blockers / unverified:** physical Intel/AMD machines not available; real model accuracy/performance and current GitHub Actions run not verified. Existing QEMU fixtures do not establish production readiness. Direct guest HTTP has no TLS/authentication; isolated network only.
- **Branch coordination:** configured `origin.fetch` originally covered only main/v1.1. Explicitly fetched baseline and `v1.2-polish`; the latter was `76e980d` with newer divergent PCI BAR/xHCI work. Do not overwrite, cherry-pick, or merge it automatically; compare ownership and tests with the other line of work first.
- **Architecture decisions:** retain current freestanding architecture and optional model, use QEMU-only ACPI SMP guard, document absent isolation rather than presenting modules as user services. CI exercises existing runtime behavior without claiming physical support.
- **Next action:** review and reconcile the newer PCI resource-ownership implementation with this branch, then design and test xHCI ownership/MMIO and verify reproducible builds. Continue user-mode/scheduler design in dependency order; do not expose guest API publicly.

## Reproducible local evidence

Generated logs are local build artifacts (ignored by Git and may be removed by `make clean`):

- `build/foundation-audit-build.log`: Linux/amd64 Docker `make all gguf-test gguf-chat-test pmm-test vmm-test physical-test platform-test net-test storage-test usb-hid-test wifi-test`; PASS on this host, incremental.
- `build/foundation-audit-clean.log` and `build/foundation-audit-clean-uefi.log`: clean x86 kernel/firmware parser build from archived `6bbbe2f`, UEFI image verification and QEMU offline boot; PASS. `build/foundation-audit-clean-dir.txt` points to its temporary source directory.
- `build/foundation-audit-arm64.log`: ARM64 freestanding build; PASS, incremental.
- `build/foundation-audit-image.log`: `python3 tests/uefi_image_test.py`; PASS with prebuilt cross-compiled x86 artifacts.
- `build/foundation-audit-single-empty.log` and `build/foundation-audit-uefi-empty.log`: UEFI offline 1 and 4 CPU PASS, latter with graphical navigation assertions and visually inspected Home and Chat screenshots `build/foundation-audit-home.png`, `build/foundation-audit-chat.png`.
- `build/foundation-audit-single-model.log` and `build/foundation-audit-uefi-model.log`: QEMU 1 and 6 CPU (sparse APIC IDs on the latter), synthetic GGUF chat/SSE/model lifecycle and HTTP status; PASS.

NOT RUN: real GGUF acceptance in this session, KVM, physical hardware, Rufus/Etcher writing, security penetration test, bit-for-bit reproducibility and equivalent physical performance benchmark. GitHub CI for the modified workflow is UNVERIFIED. The source has been inventoried and key boundaries reviewed, not exhaustively audited line by line.
