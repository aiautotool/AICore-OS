# Project state

Last updated: 2026-12-03. This file tracks the local development state; it does not certify physical hardware.

## Dual-platform program (current)

- **Active branch:** `ade/window-controls-2.0`.
- **Baseline:** branch `2.0`, commit `78ca54ad` (verified merge base 2026-12-22).
- **Current milestone:** Milestone 1 — Dual Platform Foundation.
- **Implemented:** a small platform abstraction contract in `platform/platform.h`, a Linux adapter using POSIX monotonic time and `/proc/meminfo`, and a freestanding Native adapter using the existing firmware/TSC path. The Linux target and Native adapter compile independently; no Native kernel path was replaced.
- **Acceptance evidence:** `make dual-platform-test linux-target` passes on the development host; `python3 tests/uefi_vm_test.py --empty --cores 4` passes the existing Native UEFI regression. The Linux memory probe reports unavailable on macOS because `/proc/meminfo` is Linux-only; this is an explicit capability result, not sample data.
- **Scope boundary:** this milestone does not claim user-mode isolation, GPU support, Wi-Fi support, agent services, or physical hardware compatibility. Those remain later milestones.
- **Milestone 2 increment:** `desktop/agent/task_engine.[ch]` now provides a bounded task queue with explicit lifecycle states, retry accounting, cancellation and audit history. `make task-engine-test` passes; the existing Agent/Broker tests remain green. This is the first Agent Core slice, not a claim that all required Agent modules are complete.
- **Agent Foundation increment:** `desktop/agent/engine.[ch]` provides a hosted Linux execution boundary: typed read/report plans, deny-by-default capabilities, workspace path enforcement, real text/CSV/JSON/Markdown reads, report creation, atomic state persistence, cooperative cancellation and append-only redacted JSONL audit events. `make agent-engine-test` exercises the complete flow with actual temporary files and an unauthorized execution attempt.
- **Routing/tool increment:** `desktop/agent/tool_registry.[ch]` is now used by the engine for typed capability-gated calls. `ai/provider/router.[ch]` adds local-first privacy routing; sensitive data cannot route remote, and public data requires explicit cloud consent plus configuration. `make tool-router-test` covers both boundaries.

## Historical foundation record (not active baseline)

- **Historical branch:** `v1.3-hardware-foundation`.
- **Approved baseline:** `6bbbe2f203ed56d4b860ece9b63a8036f727fe02` (explicitly named by owner). Remote branch matched after explicit fetch on 2026-12-02; working tree was clean.
- **Last verified runtime commit:** `602c0c4` (incremental x86/ARM64 builds and QEMU regressions; the previous clean isolated x86 build was at `6bbbe2f`). Bit-for-bit reproducibility remains unverified.
- **Latest engineering commit before this state update:** `602c0c4` (software graphics surface extraction; hosted CI unverified).
- **Milestone / task:** A, Foundation Stabilization; native desktop graphics foundation (initial surface abstraction).
- **Last successful build:** 2026-12-02: x86 Linux/amd64 Docker clean build from a fresh `git archive` of `6bbbe2f`, UEFI loader on macOS, and ARM64 cross-build (`make -f Makefile.arm64 arm64`, incremental); then rebuilt x86/ARM64 incrementally at `3992c7b`. Bit-for-bit reproducibility has not been checked.
- **Last successful boot:** 2026-12-02 QEMU TCG/OVMF UEFI USB: offline 1 CPU; offline 4 CPUs with GOP screenshot/navigation; synthetic GGUF 6 CPUs with noncontiguous APIC IDs, native DHCP/HTTP, SSE and model unload/reload. A 6-CPU UEFI synthetic-GGUF run and BIOS QEMU NVMe/RTL8139 synthetic-model run passed after the PCI configuration change. No physical x86 boot in this session.
- **Completed in this slice:** initial source-boundary audit and dependency roadmap; local regression runs; UEFI workflow extended to include parser tests, graphical boot and sparse-APIC fixture, retaining screenshots and serial logs. Compared `origin/v1.2-polish` PCI changes and ported read-only BAR/aperture and xHCI layout validators, with stricter 64-bit exclusive-end overflow rejection, unit tests, sanitizer checks and QEMU regressions; no config writes were imported. Serialized CF8/CFC access using an IRQ-saving lock; added a locked command-word update used by RTL8139/NVMe, six-thread mocked tests and proposed device-ownership lifecycle. Added a bounded software-only PCI reservation registry with stale-handle rejection and concurrency tests; no existing driver uses it. Hosted GitHub CI for the workflow changes has not yet run.
- **Pending:** repeatable hermetic builds; broad line-by-line and security review; reconcile remaining independently advanced `origin/v1.2-polish` changes; software-enforced device ownership and quiescence; native xHCI/HID/storage; safe SMP and device support on physical machines; process isolation, scheduler and syscalls; durable VFS; guest API security. See feature matrix and roadmap.
- **Failures / regressions:** direct macOS `make uefi` attempted to compile x86 sources with Apple ARM64 host compiler and failed on `-mno-avx` / `-msse2`; x86 Linux Docker toolchain was used instead. x86 link reports RWX LOAD segment. Initial BIOS NVMe test setup failed because a synthetic fixture was missing; a fixture was generated in an isolated temporary copy and the test subsequently passed. No newly observed runtime regression, not a full regression-suite claim.
- **Blockers / unverified:** physical Intel/AMD machines not available; real model accuracy/performance and current GitHub Actions run not verified. Existing QEMU fixtures do not establish production readiness. Direct guest HTTP has no TLS/authentication; isolated network only.
- **Branch coordination:** configured `origin.fetch` originally covered only main/v1.1. Explicitly fetched baseline and `v1.2-polish`; the latter was `76e980d` with newer divergent PCI BAR/xHCI work. Read-only BAR/xHCI validation was manually ported with tests and attribution. Config transactions are now serialized, but the BAR sizing/probe code was deliberately not imported because ownership/quiescence are not enforced. Do not overwrite or merge remaining work automatically.
- **Architecture decisions:** retain current freestanding architecture and optional model, use QEMU-only ACPI SMP guard, document absent isolation rather than presenting modules as user services. [ADR 0001](docs/adr/0001-pci-resource-validation.md) limits PCI resource work to pure validation until ownership, quiescence and serialization exist. [ADR 0002](docs/adr/0002-pci-configuration-lock.md) describes serialized PCI config; [ADR 0003](docs/adr/0003-device-ownership-plan.md) describes a proposed ownership/quiescence lifecycle; only a standalone software reservation primitive is implemented, and drivers do not use it. CI exercises existing behavior without claiming physical support.
- **Next action:** design driver integration and implement and test device quiescence, then build safe xHCI MMIO mapping and verify reproducible builds. Continue user-mode/scheduler design in dependency order; do not expose guest API publicly.

## Secure agent release gate (2026-12-22)

- Native broker starts with no granted scopes; user grants individual scopes in Settings > AI Privacy. Hosted engine remains separate.
- Added default-denial host and UEFI interaction assertions; existing explicit approval, revocation and workflow assertions retained. New CI results pending.
- Remaining release gates: hosted engine path race and report overwrite audit, native Files window integration, real local model benchmarks, multi-resolution framebuffer review, bootable image and checksum.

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

- 2026-12-02: `a725b8a` built incrementally for x86 and ARM64; PCI reservation contention/limits and host ASan/UBSan passed. QEMU UEFI offline four-CPU boot passed. An interactive x86 VM with the real bundled Qwen model was opened from the preceding build; it has no network and chat generation was not verified in this session. The reservation registry is not a hardware authorization mechanism.

- 2026-12-02: Desktop foundation at `602c0c4` adds a bounded software surface and rectangle renderer used by GOP; host unit and ASan/UBSan tests, x86 build, and QEMU 4-core model-free boot/keyboard/dirty-input regressions passed. Screenshot: `build/ade-foundation-home.png` (local build artifact). The UI remains the old dashboard and does not match the new desktop reference; compositor, window manager, Unicode, asynchronous inference and native USB HID are not implemented. See [ADR 0004](docs/adr/0004-native-desktop-foundation.md). No physical-hardware, mouse-interaction, frame-rate or hosted CI verification in this slice.

- 2026-12-02: Added an initial bounded Home window manager for live System Monitor and Active Model information. QEMU framebuffer test verified opening both windows and closing the front one with a PS/2 mouse; host tests cover stacking and drag state. Applications are still full pages, window dragging redraws the desktop, and there are no separate surfaces, minimize, resize, or real compositor. Screenshot: `build/ade-windows.png` (local artifact).

- 2026-12-02: Home has been visually redirected toward the desktop reference with a procedural wallpaper, shortcut rail, dock, launcher and live status cards. It remains a transitional GOP shell, not a complete compositor or multi-window application desktop; application pages still use the previous design and shell code remains coupled to GOP. QEMU GUI checks include keyboard launcher, opening information windows, mouse close, and previous navigation/typing regressions. Dock and launcher mouse paths require further end-to-end testing. No performance measurement or physical hardware verification.

- 2026-12-02: Home shortcuts, launcher and dock use separate colored software-rendered vector icons. QEMU visual and GUI regressions passed on the icon build. Window manager avoids a redundant redraw when a drag event leaves its coordinates unchanged; the host window-state test covers that case. This is not damage-based composition: moving a window still redraws the desktop, icons lack proper antialiasing and visual fidelity remains below the reference.
- 2026-12-03: Continued visual polish with supersampled rounded corners, curved purple/blue wallpaper bands, dedicated icon paths, and bounded framebuffer copy for window damage. x86 build, surface/window/PCI tests and QEMU GUI screenshot regression passed. The shell remains transitional and is still below the reference in typography, glass effects, application-window composition and interaction smoothness; no 60 FPS or physical-hardware claim is made.
