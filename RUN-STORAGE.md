# v0.11 Native Storage Engine preview

Baseline: v0.11-dynamic-memory (remote 1688092, both QEMU CI suites passed). This branch is an experimental storage milestone, not a production filesystem or physical NVMe qualification.

## Mac: persistent model disk

`./aicore.sh ui`, then **Rebuild & Start (local)**. The host prepares AQW/ATK1 assets on first use and atomically creates `<payload>.aicfs`. Unchanged disk images are reused, and QEMU attaches the image read-only through modern VirtIO-MMIO Block. There is no model `-device loader,file=...` in this launch path. The guest reads model weights/tokenizer into reserved contiguous RAM at boot. The host still owns initial model provisioning, verifies the cached payload, and runs QEMU; this is not guest downloading or demand-paged mmap. The disk cache uses payload size/mtime and the AICFS header for reuse, not full disk content verification; regenerate the image if corruption is suspected.

CLI with a pre-existing disk (does not provision a model):

```sh
python tools/run_arm64.py --accel hvf --cores 4 --ram-gib 4 --disk build/qwen3.ram.aicfs
```

Use the actual generated disk filename if different. `--payload` retains the RAM-loader diagnostic path. `--official` uses the disk path now. Stop an existing VM using the same port before a direct launch. Use the isolated VM only. `/system/storage` and Hardware tab report selected driver, filesystem, capacity, cache hits/misses and whether the model came from disk.

## Storage interfaces

- BlockDevice: sector reads, optional batched reads, writes and flush. 512-byte logical sectors.
- ARM64 VirtIO-MMIO block: polled split virtqueue, 64 KiB bounce buffer, VERSION_1, negotiated RO/FLUSH. Default launch always attaches read-only. A failed or timed-out operation is not retried blindly. No PCI VirtIO or multi-queue yet.
- x86 ATA: existing LBA28 PIO read-only. Experimental QEMU NVMe (PCI vendor 1b36:0010 only, assigned BAR below 4 GiB, 512-byte namespace 1, one outstanding polled command, PRP page, read-only). No real controller support claim, no MSI-X, namespace enumeration, large transfers, queue recovery or physical disk writes.
- Block cache: eight direct-mapped sectors (4 KiB), write-through with flush, bulk reads bypass cache. Single BSP only.
- GPT: primary header and entry table CRC32, up to 128 standard entries; selects first Basic Data or EFI partition, not recovery/partition management.
- FAT32: bounded root 8.3 `MODEL.RAM`, FAT chain validation including fragmented files; file size <= 4 GiB minus one byte. Fixed-length overwrite routine tested on disposable files; no general create/delete/resize, journaling, cross-linked-cluster validation or crash consistency. No writable guest model or HTTP write API is enabled. Treat disk images as trusted input.
- AICFS1 fallback: existing read-only volume; can use model files beyond FAT32 file-size limit subject to contiguous RAM. Model still fully loaded into RAM. True disk-backed mmap, page cache/demand faults, eviction, and model streaming are NOT implemented.

## Alternative GPT/FAT32 disk

```sh
python3 tools/fat_model_disk.py build/chat-fixture.ram build/model-fat.img
python3 tools/run_arm64.py --accel hvf --disk build/model-fat.img
```

Image generator requires a new output file, never use an existing physical disk. Use sufficient RAM and a model payload containing a compatible tokenizer. The GPT/FAT32 image includes primary and backup GPT, one FAT, and a single root short-name file.

## Tests

`make all storage-test qwen-test pmm-test vmm-test physical-test platform-test net-test rest-test chat-test native-guest-test` and `make -f Makefile.arm64 arm64`. Host storage test exercises CRC errors, fragmented chain, cyclic chain rejection, partial-sector overwrite, flush error and cache. Host launcher test checks disk reuse and absence of model RAM injection. New CI tests run `python3 tests/arm64_vm_test.py --disk --cores 1 --tokens 4`, `--fat`, and `AICORE_TEST_NVME=1 python3 tests/tcp_vm_test.py` with synthetic model. This development container has no QEMU or HVF; those actual driver tests are not yet run locally. Official Qwen3 on disk, physical boot, larger models and physical NVMe remain unverified. Do not promote until acceptance passes.
