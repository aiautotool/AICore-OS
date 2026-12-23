# Engineering dependency graph

Arrows represent prerequisites, not completed functionality.

```text
UEFI boot + known-good image + disposable test media
  -> CPU discovery + interrupt/timer + memory ownership
      -> safe AP startup + synchronization
      -> fault handling + per-process address spaces
          -> kernel threads + preemption + IPC + syscalls
              -> isolated ELF application + system services
PCI resource ownership + MMIO + DMA + IRQ
  -> xHCI controller ownership and rings
      -> enumeration + HID/storage
Block I/O + reliable flush + crash-consistent VFS
  -> persistent models + mmap + workspaces + recovery
Network sockets + trusted crypto + certificate validation + auth
  -> HTTPS model downloads + secure remote management
User-mode isolation + storage + networking + resource accounting
  -> AI sessions/scheduler + application sandbox
      -> bounded agent/tool runtime + developer pipeline
Local isolation + secure networking + reliable storage
  -> distributed AI and multi-tenant services
```

Work such as bounds-checking parsers or deterministic tests can proceed independently. Physical x86 validation is a gate throughout hardware development, not a final check added after feature claims. GPU/NPU and speculative performance optimization depend on correct resource ownership and comparable measurements.
