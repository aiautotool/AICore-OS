# Foundation risk register

| Risk | Impact | Present mitigation / remaining gate |
| --- | --- | --- |
| Privileged guest HTTP without auth/TLS | Network peer can reach powerful management endpoints | Keep isolated; implement authentication, TLS and privilege separation before untrusted networks. |
| Conflicting active development | Divergent `origin/v1.2-polish` contains newer PCI/xHCI commits not present in baseline | Do not merge automatically; compare ownership, tests and active work before selecting a single integration path. |
| No physical x86 evidence | UEFI, USB, CPU or DMA can fail or damage data | Test QEMU with disposable images; require named hardware, safe media and recovery before physical qualification. |
| RWX kernel segment / untrusted inputs | Corrupt model/network/firmware data can affect privileged OS | Bound parsers; audit and implement W^X plus isolation, fuzz and independent security review. |
| CPU workers versus real scheduler | Race, starvation or unresponsive input | QEMU-only SMP guard; require context/lock ownership, stress and cancellation tests before preemption. |
| Non-hermetic cross-platform build | Stale artifacts or incorrect compiler can be mistaken for a build | Record exact compiler, clean output and commands; verify x86 container and ARM cross-build; make Mac host limitations explicit. |
| Storage without crash consistency | Data loss after interruption | Use disposable virtual disks; do not claim durable CRUD until flush and fault-injection tests pass. |
| Synthetic model tests mistaken for product results | Wrong accuracy or performance claims | Label fixture tests; compare real models against a reference on equivalent hardware before performance claims. |
