# v0.11 Dynamic Memory preview

Base: dev-latest public API `0e89d1667cbb570585d72f3fe754efac80682f7c`.

- x86 BIOS E820: union usable ranges, subtract reservations; extend the original identity map with 2 MiB pages and on-demand page directories from a verified reserved bootstrap pool at 5 MiB. Cap physical mapping below 128 GiB and CPU physical-address width; keep the existing low 1 GiB and LAPIC mappings. APs start after map publication. Firmware-reserved regions never enter PMM. Edge huge pages may cover non-RAM, as does the existing bootstrap map: this is not full MMIO isolation or W^X. RTL8139 DMA is constrained below 4 GiB.
- ARM QEMU virt: accept a validated single-bank FDT at the early boot pointer or RAM base (within the first 2 MiB); require 1 GiB aligned RAM starting at 0x40000000 and integer GiB length up to 64 GiB. Unsupported/malformed DTB with valid magic fails closed. If no DTB is available in this boot window, use explicit launcher word 3 (legacy launcher defaults to 1 GiB). This fallback is a VM boot contract, not firmware autodetection. Reject FDT/config mismatches, out-of-bootstrap reserve entries and reserved-memory nodes. Physical address range from CPU; 39-bit VA, normal cacheable 1 GiB RAM blocks; initial device block unchanged. No real Apple SoC firmware support.
- Move the existing 32 MiB virtual heap to 128 GiB VA, avoiding collisions with identity-mapped RAM. BSP-only allocation remains. PMM boot metadata expands from 128 to 4096 extents in a reserved low-memory region (96 KiB), independent of RAM capacity; first-fit contiguous allocations, exact free and coalescing. No buddy/slab, page migration, sparse model mapping, demand paging or SMP allocation lock yet. Hosted ring-3 harness keeps 128 extents and skips privileged mapping.
- `/system/memory`: `memory_source` e820/fdt/launcher, `mapped_end` (exclusive end of highest managed RAM range, not total size), `high_test_address` (0 if not exercised), `allocator_capacity`, and existing byte accounting. When a free span above 4 GiB exists, boot allocates two pages, writes and checks patterns in both, and frees them *after* model pinning. Test fails if data checks fail. The RAM size does not imply model compatibility: fixed AQW model handoff, contiguous model span (x86 limited by the PCI hole), existing Qwen architecture/quantization and context limits remain.

## Mac

```sh
./aicore.sh rebuild --ram-gib 4 --cores 4
./aicore.sh ui
```

Dev Control has a RAM selector (1/2/4/8/16/32/64 GiB), sends validated `ram_gib`, and retains existing VM RAM settings on restart/rebuild. Leave at least 2 GiB of installed Mac RAM for the host (a minimum check, not a guarantee of available RAM). Host cache is preserved; preflight rejects oversize payload before replacing a running VM. Public API stays opt-in. Restart Dev Control after updating its code. Direct launcher: `python tools/run_arm64.py --accel hvf --cores 4 --ram-gib 4 --official`.

## Acceptance

```sh
make all qwen-test pmm-test vmm-test physical-test platform-test net-test rest-test chat-test
make -f Makefile.arm64 arm64
python3 tests/dev_control_test.py
# actual VM after building fixtures:
AICORE_TEST_RAM=4G python3 tests/tcp_vm_test.py
python3 tests/arm64_vm_test.py --ram-gib 4 --cores 2 --tokens 4
```

CI includes real 4 GiB VM high-page read/write assertions for both architectures. Unit tests check all size choices, 64 GiB synthetic extent, fragmentation and bounded DMA; these are not a 64 GiB VM test. Physical hardware, full 8/16/32/64 GiB VM acceptance, HVF and large-model inference are not verified locally. BIOS stage 1 now supports four 32 KiB reads (128 KiB), but the separate low-memory BSS/stack limit still applies.
