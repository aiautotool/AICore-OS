# Master roadmap

Status at baseline `ade/window-controls-2.0` (`f8d077d`), 2026-12-03. Priorities: P0 blocker, P1 core, P2 product, P3 optimization, P4 ecosystem. Milestones are dependency gates, not version claims.

## Dual Platform Development Program

Milestone 1 is active on `ade/window-controls-2.0`. The first platform boundary is now executable: `platform/platform.h` defines the shared probe, monotonic-clock and memory-capability contract; `platform/linux.c` provides a hosted Linux implementation; `platform/native.c` provides a freestanding Native implementation that preserves the UEFI clock path. `make dual-platform-test linux-target` is the local regression gate. The Native UEFI image and GUI remain the compatibility baseline, while the Linux target is an independent hosted executable. No unavailable feature is represented as a completed service.

Milestone 2 (Agent Core) follows only after this foundation is committed: task lifecycle, tool registry, permission checks, persistent memory and audit events must be implemented against the common contract and tested on both adapters.

1. **A — Foundation stabilization (active; P0).** Reproducible isolated builds, regression gates, memory/interrupt audit, UEFI model-free/fixture boot, ACPI and USB foundations, observable failures. Accept only after clean rebuild plus named QEMU tests and explicit physical-hardware status. Risk: `v1.2-polish` has newer divergent PCI/xHCI work; reconcile deliberately, do not overwrite or silently merge.
2. **B — General kernel (P0/P1).** Per-process address spaces and fault recovery → contexts/timer/synchronization → scheduler/user transitions → versioned syscall/IPC → isolated ELF test application and VFS semantics. Accept with protection, fairness and failure tests. Design privilege and ownership together; no privileged-agent shortcut.
3. **C — AI workstation (P1).** Durable storage and authenticated networking → model/session lifecycle and resource admission → isolate AI service → measured multi-session performance. Accept with verified real GGUF, resource pressure and reproducible benchmark, not synthetic fixture alone.
4. **D — Developer environment (P1/P2).** Process/VFS/socket/time/TTY primitives → executable ABI and selected portable tools → workspaces, build/test sandbox and package lifecycle. Accept a nominated native or ported application; POSIX is not Linux binary compatibility.
5. **E — Agent/Vibe Coding (P2).** User-mode sandbox, permissions, structured tools, audit and recovery before orchestration and coding pipeline. Accept cancellation, approval, crash recovery and least-privilege tests.
6. **F — Hardware and compatibility expansion (P1/P2).** Physical validation, xHCI/HID/storage, selected Wi-Fi/GPU and ARM64, then evaluate WASI/Linux compatibility. These need B/A prerequisites; do not defer hardware validation entirely to F.
7. **G — Distributed AI (P4).** Only after local isolation, storage, networking and security are reliable: authenticated nodes, placement and failure recovery.

Current concrete engineering slice: improve the UEFI CI acceptance gate to run HID parser, graphical 4-CPU model-free boot and sparse-APIC 6-CPU fixture inference. Its CI execution is **UNVERIFIED** until GitHub runs it. Next: design and test device ownership and xHCI MMIO/resource lifecycle without touching unowned physical hardware. PCI config serialization is implemented but not physical-hardware qualified; pure BAR/layout validation from `origin/v1.2-polish` has been ported separately. A clean x86 source build and offline QEMU boot passed locally; deterministic repeated builds remain unverified. Physical Intel/AMD acceptance remains blocked by access and explicit machine selection.
