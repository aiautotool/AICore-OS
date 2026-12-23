# Technical debt — initial audit

| Debt | Evidence | Consequence / next action |
| --- | --- | --- |
| No privilege boundary | `kernel/main.c` and `services/http/rest.c` directly share inference/network/model state | Stage process isolation and a versioned service ABI before general agents or external applications. |
| Experimental multicore startup | `arch/x86_64/smp.c` is QEMU-gated with xAPIC/PIT assumptions | Validate per-core ownership, failure and actual hardware prior to enabling beyond QEMU. |
| Incomplete USB host path | `drivers/usb/hid_boot.c` decodes packets only | Reconcile newer PCI BAR work and implement xHCI lifecycle, DMA, rings, device enumeration and teardown. |
| Weak guest network boundary | Native API lacks TLS/authentication | Remain isolated; threat-model and gate authenticated access. |
| Large monolithic control files | `kernel/main.c`, `drivers/console/gop.c`, `services/http/rest.c` couple subsystems | Extract service boundaries incrementally only with behavior-preserving tests. |
| Old status claims in documentation | `ARCHITECTURE.md` still contains historical migration claims | Mark historical and link current evidence; systematically review old `RUN-*` documents. |
| Build host ambiguity and artifact reuse | macOS ARM host `make uefi` fails with native compiler; default build directory contains prior results | Provide a documented hermetic cross-build and unique per-run artifacts; verify clean builds. |
| Test/CI provenance | Existing test logs can be overwritten by subsequent VM runs | Preserve per-scenario logs and screenshots; establish CI run-to-commit linkage. |
| No stable performance baseline | QEMU TCG and synthetic block microbenchmarks are not physical AI benchmarks | Define controlled model, reference, machine and measurement protocol before optimization claims. |
