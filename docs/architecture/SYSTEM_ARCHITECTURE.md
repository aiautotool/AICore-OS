# System architecture and gaps

Baseline: `ade/window-controls-2.0` (`f8d077d`); reviewed 2026-12-03. This document distinguishes the current prototype from its intended architecture. `ARCHITECTURE.md` is a historical v0.7 layout document and contains superseded status claims.

## Dual-platform boundary

`platform/platform.h` is the common ABI-level contract for runtime identity, monotonic time and memory availability. `platform/linux.c` implements the contract with POSIX and Linux procfs; `platform/native.c` implements it without host files, using the existing freestanding firmware/TSC path. `platform/linux_main.c` is a hosted Linux smoke target, while the Native object is compiled with freestanding x86 flags and is available for the existing UEFI kernel integration. This boundary is deliberately small so platform-dependent code does not leak into the future Agent Core. It does not yet provide process isolation, GPU access, Wi-Fi, or a userspace service ABI.

## Current execution path

On x86 UEFI, `boot/uefi/loader.c` loads the fixed-address ELF, optional GGUF and GOP information, obtains the memory map/RSDP and leaves boot services. `kernel/main.c` initializes interrupt/memory/hardware discovery, starts the QEMU-specific AI worker pool, initializes models and native TCP/HTTP, then polls input/network. `drivers/console/gop.c` renders a native framebuffer interface. The inference engine, model lifecycle, network stack and HTTP management all execute in the same privileged kernel address space. ARM64 has a separate QEMU `virt` path, not a physical Apple hardware boot path.

Key implementation boundaries are currently source-level boundaries only: `kernel/memory` PMM/VMM, `arch/` CPU and SMP, `drivers/`, `fs/`, `net/`, `ai/` and `services/http`. They are not security domains. Native GUI chat cooperatively yields between transformer layers; network requests and model operations do not run concurrently with inference.

## Major gaps and dependencies

| Gap | Evidence and consequence | Dependency to address |
| --- | --- | --- |
| User mode / isolation | No process loader or user privilege transition was found in the tracked kernel/arch sources; AI and network share kernel privileges. | Page permissions, exception recovery, syscall boundary and address-space ownership before services can move out of kernel. |
| Scheduling / IPC | `kernel/scheduler/pool.c` is a single-submitter tensor work pool, not thread scheduling. | Timer, kernel contexts, synchronization, then user threads, preemption and IPC. |
| Memory | `kernel/memory` implements bounded physical ranges and kernel heap; no independent user address spaces, demand-paged files or reclaim/OOM policy. UEFI identity maps up to 128 GiB. | Fault handlers, ownership and per-process page tables; do not remove bounds until mapping and allocation invariants are verified. |
| Drivers | PCI scanning and device-specific routines exist; USB HID parser is not attached to xHCI, DMA and lifecycle framework are missing. | Safe PCI resource ownership/MMIO and DMA; then xHCI rings, enumeration, HID/storage and recovery. |
| AI | `ai/transformer` provides limited GGUF inference and `pool.c` workers. Model and session state is in kernel. | Isolated AI service ABI, memory planning, session ownership and admission control after isolation. |
| Storage | Limited AICFS and read-oriented FAT32/model handoff, not a general crash-consistent filesystem. | Block device lifecycle, safe writes/flush and VFS semantics before mmap, persistent model repository or package management. |
| Network/security | RTL8139 and limited IPv4 TCP/UDP/DHCP/DNS plus guest HTTP; no native TLS or API auth in the guest. | Network isolation and authenticated gateway now; native cryptography, certificate validation, authorization and socket model before Internet model download. |
| Compatibility | No general ELF userspace loader, syscall ABI or POSIX runtime was found. | Isolation + syscalls + VFS + process/thread lifecycle before porting developer tools. POSIX does not imply Linux binary compatibility. |
| Recovery | No signed update/rollback or installer acceptance. | Durable storage, cryptographic verification and fault-tested recovery design. |

Target architecture keeps the kernel responsible for isolation, scheduling, memory, IPC and drivers; AI, agent, model and developer services move to user mode incrementally. No Linux kernel or host inference is part of the native x86 UEFI guest. Compatibility, distributed agents and accelerators are future milestones, not implemented interfaces.

## Current trust boundary

Firmware tables, PCI devices, USB descriptors, model data and network requests must be treated as untrusted. Boot-HID parsing is present and tested separately, not proof of USB enumeration or isolation. The guest HTTP API lacks authentication and TLS; keep it isolated and do not expose it directly to untrusted networks. `x86_64` linker reports an RWX LOAD segment; W^X is not established. The worker pool and hardware accesses need separate concurrency and fault reviews before preemptive scheduling.
