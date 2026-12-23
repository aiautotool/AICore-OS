# AICore OS source layout

> Historical v0.7 migration record. Status statements below are superseded by the [current architecture audit](docs/architecture/SYSTEM_ARCHITECTURE.md) and [feature matrix](docs/roadmap/FEATURE_MATRIX.md).

Layout-only migration from v0.7-arm64 (5f94f20). No new runtime features. The guest remains freestanding; host provisioning and QEMU are development tools.

| Directory | Current implementation |
|---|---|
| boot/bios | Existing x86 BIOS stage 1 |
| arch/x86_64 | Entry, linker, AP trampoline and SMP |
| arch/arm64 | Entry, linker, runtime, platform UART/timer and SMP |
| kernel | Existing main, model handoff, console and inference glue |
| kernel/scheduler | Existing tensor worker pool (not a general OS scheduler) |
| ai/tensor | Q8 scalar and SIMD engine |
| ai/transformer | Transformer, tiny demo and generated fixtures |
| ai/tokenizer | BPE and UTF-8 |
| services/http | Existing native HTTP/JSON/SSE over serial |
| tests | Host reference, harnesses and VM acceptance |
| tools | Host-only model preparation, launchers and compatibility test entrypoints |

The PMM and VMM in `kernel/memory` are implemented; see its README for mapped-window and BSP-only limitations. All other directories containing only a README are reserved, not implemented. Model storage, native TCP/IP, UEFI and physical ARM boot are still missing. Runtime interfaces and model formats are unchanged.

Build: `make all`, `make -f Makefile.arm64 arm64`. Tests: `make qwen-test rest-test chat-test`, `make vm-test`, `python3 tests/arm64_vm_test.py --cores 1,2,4`. Previous `tools/*_test.py` entrypoints remain available.

## Platform preview

See [RUN-PLATFORM.md](RUN-PLATFORM.md) for implemented interrupt, firmware discovery, read-only AICFS/ATA, Ethernet/ICMP and UEFI probe, and for explicit limitations. Native TCP/HTTP, UEFI kernel handoff and NVMe are not implemented.

## Native management console

`webui/index.html` is a single self-contained HTML/CSS/JS application embedded at build time by `tools/embed_webui.py`. The kernel serves it at `/` and `/index.html` via its native HTTP parser, currently over the serial transport. Live metrics and chat use the existing JSON/SSE API. No host web server, no external assets and no desktop environment. See `webui/README.md`.
