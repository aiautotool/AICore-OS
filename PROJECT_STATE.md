# Project state

Last updated: 2026-12-02. This file tracks the local development state; it does not certify physical hardware.

- **Active branch:** `v1.3-hardware-foundation`.
- **Approved baseline:** `6bbbe2f203ed56d4b860ece9b63a8036f727fe02` (explicitly named by owner). Remote branch matched after explicit fetch on 2026-12-02; working tree was clean.
- **Last verified runtime commit:** `3992c7b` (incremental x86/ARM64 builds and QEMU regressions; the previous clean isolated x86 build was at `6bbbe2f`). Bit-for-bit reproducibility remains unverified.
- **Latest engineering commit before this state update:** `3992c7b` (serialized x86 PCI config and command-word update; hosted CI unverified).
- **Milestone / task:** A, Foundation Stabilization: PCI configuration serialization and ownership lifecycle design.
- **Last successful build:** 2026-12-02: x86 Linux/amd64 Docker clean build from a fresh `git archive` of `6bbbe2f`, UEFI loader on macOS, and ARM64 cross-build (`make -f Makefile.arm64 arm64`, incremental); then rebuilt x86/ARM64 incrementally at `3992c7b`. Bit-for-bit reproducibility has not been checked.
- **Last successful boot:** 2026-12-02 QEMU TCG/OVMF UEFI USB: offline 1 CPU; offline 4 CPUs with GOP screenshot/navigation; synthetic GGUF 6 CPUs with noncontiguous APIC IDs, native DHCP/HTTP, SSE and model unload/reload. A 6-CPU UEFI synthetic-GGUF run and BIOS QEMU NVMe/RTL8139 synthetic-model run passed after the PCI configuration change. No physical x86 boot in this session.
- **Completed in this slice:** initial source-boundary audit and dependency roadmap; local regression runs; UEFI workflow extended to include parser tests, graphical boot and sparse-APIC fixture, retaining screenshots and serial logs. Compared `origin/v1.2-polish` PCI changes and ported read-only BAR/aperture and xHCI layout validators, with stricter 64-bit exclusive-end overflow rejection, unit tests, sanitizer checks and QEMU regressions; no config writes were imported. Serialized CF8/CFC access using an IRQ-saving lock; added a locked command-word update used by RTL8139/NVMe, six-thread mocked tests and proposed device-ownership lifecycle. Hosted GitHub CI for the workflow changes has not yet run.
- **Pending:** repeatable hermetic builds; broad line-by-line and security review; reconcile remaining independently advanced `origin/v1.2-polish` changes; software-enforced device ownership and quiescence; native xHCI/HID/storage; safe SMP and device support on physical machines; process isolation, scheduler and syscalls; durable VFS; guest API security. See feature matrix and roadmap.
- **Failures / regressions:** direct macOS `make uefi` attempted to compile x86 sources with Apple ARM64 host compiler and failed on `-mno-avx` / `-msse2`; x86 Linux Docker toolchain was used instead. x86 link reports RWX LOAD segment. Initial BIOS NVMe test setup failed because a synthetic fixture was missing; a fixture was generated in an isolated temporary copy and the test subsequently passed. No newly observed runtime regression, not a full regression-suite claim.
- **Blockers / unverified:** physical Intel/AMD machines not available; real model accuracy/performance and current GitHub Actions run not verified. Existing QEMU fixtures do not establish production readiness. Direct guest HTTP has no TLS/authentication; isolated network only.
- **Branch coordination:** configured `origin.fetch` originally covered only main/v1.1. Explicitly fetched baseline and `v1.2-polish`; the latter was `76e980d` with newer divergent PCI BAR/xHCI work. Read-only BAR/xHCI validation was manually ported with tests and attribution. Config transactions are now serialized, but the BAR sizing/probe code was deliberately not imported because ownership/quiescence are not enforced. Do not overwrite or merge remaining work automatically.
- **Architecture decisions:** retain current freestanding architecture and optional model, use QEMU-only ACPI SMP guard, document absent isolation rather than presenting modules as user services. [ADR 0001](docs/adr/0001-pci-resource-validation.md) limits PCI resource work to pure validation until ownership, quiescence and serialization exist. [ADR 0002](docs/adr/0002-pci-configuration-lock.md) describes serialized PCI config; [ADR 0003](docs/adr/0003-device-ownership-plan.md) is a proposed ownership/quiescence design, not an implementation. CI exercises existing behavior without claiming physical support.
- **Next action:** implement and test explicit device ownership/quiescence, then build safe xHCI MMIO mapping and verify reproducible builds. Continue user-mode/scheduler design in dependency order; do not expose guest API publicly.

## Reproducible local evidence

- `build/pci-config-build-final.log`, `build/pci-config-arm64-final.log`: incremental x86/ARM64 builds and PCI config tests; PASS. Six-thread simulated CF8/CFC stress and ASan/UBSan passed; these do not verify real interrupt behavior.
- `build/pci-config-uefi-final.log`: QEMU/OVMF 6-CPU sparse-APIC synthetic GGUF, DHCP, API and SSE PASS. `build/pci-config-nvme-final.log`: BIOS QEMU NVMe, RTL8139, storage, TCP and SSE PASS using an isolated generated fixture. `build/pci-config-nvme.log` records the earlier missing-fixture setup failure.

- `build/pci-resource-build.log`, `build/pci-resource-arm64.log`: incremental x86/ARM64 builds and PCI/platform/HID tests at `b02a543`; PASS. `make pci-resource-test` also passed under AddressSanitizer/UndefinedBehaviorSanitizer on the host.
- `build/pci-resource-uefi-gui.log`, `build/pci-resource-uefi-model.log`: QEMU 4-core offline GUI and 6-core sparse-APIC GGUF fixture regressions; PASS. `build/pci-resource-home.png` was visually inspected.

Generated logs are local build artifacts (ignored by Git and may be removed by `make clean`):

- `build/foundation-audit-build.log`: Linux/amd64 Docker `make all gguf-test gguf-chat-test pmm-test vmm-test physical-test platform-test net-test storage-test usb-hid-test wifi-test`; PASS on this host, incremental.
- `build/foundation-audit-clean.log` and `build/foundation-audit-clean-uefi.log`: clean x86 kernel/firmware parser build from archived `6bbbe2f`, UEFI image verification and QEMU offline boot; PASS. `build/foundation-audit-clean-dir.txt` points to its temporary source directory.
- `build/foundation-audit-arm64.log`: ARM64 freestanding build; PASS, incremental.
- `build/foundation-audit-image.log`: `python3 tests/uefi_image_test.py`; PASS with prebuilt cross-compiled x86 artifacts.
- `build/foundation-audit-single-empty.log` and `build/foundation-audit-uefi-empty.log`: UEFI offline 1 and 4 CPU PASS, latter with graphical navigation assertions and visually inspected Home and Chat screenshots `build/foundation-audit-home.png`, `build/foundation-audit-chat.png`.
- `build/foundation-audit-single-model.log` and `build/foundation-audit-uefi-model.log`: QEMU 1 and 6 CPU (sparse APIC IDs on the latter), synthetic GGUF chat/SSE/model lifecycle and HTTP status; PASS.

NOT RUN: real GGUF acceptance in this session, KVM, physical hardware, Rufus/Etcher writing, security penetration test, bit-for-bit reproducibility and equivalent physical performance benchmark. GitHub CI for the modified workflow is UNVERIFIED. The source has been inventoried and key boundaries reviewed, not exhaustively audited line by line.
