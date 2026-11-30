# AICore OS — v1.0 development preview

A CPU-only, freestanding AI operating system for x86-64 and ARM64. The guest runs its own kernel, tensor engine, model parser, tokenizer, network stack and HTTP API without Linux, POSIX, libc or an external inference runtime. Host tools build, provision and test the guest.

## Quick start

```sh
git clone -b v1.0 https://github.com/aiautotool/AICore-OS.git
cd AICore-OS
```

This branch is a development preview, not a production release. Keep the existing OS and backups. Three launch paths are available:

| Platform | Method | Status |
|---|---|---|
| Apple Silicon macOS | QEMU ARM64 / HVF | Native Mac validation pending |
| Linux x86-64 / Linux VM | QEMU BIOS, KVM or TCG | Baseline TCG tested |
| Physical x86-64 PC | UEFI USB | Experimental; physical boot unverified |

## 1. macOS (Apple Silicon)

Use a native ARM64 Terminal, with Git and Homebrew available.

```sh
./aicore.sh setup
./aicore.sh rebuild --cores 4 --ram-gib 4
./aicore.sh open
```

For graphical management, run:

```sh
./aicore.sh ui
```

Open Dev Control at http://127.0.0.1:8765 and guest WebUI at http://127.0.0.1:8080. Keep the control terminal open. Use Setup, Rebuild & Start, Status, Health, Logs and Stop. For a trusted local GGUF:

```sh
./aicore.sh rebuild --cores 4 --ram-gib 4 --payload /absolute/path/model.gguf
./aicore.sh health
./aicore.sh logs
./aicore.sh stop
```

Alternatively put GGUF files in models/ and use Scan models/ in Dev Control. Choose RAM sufficient for weights, workspace and KV cache. HVF is the default; use --accel tcg for software emulation if needed. Do not assume HVF performance or compatibility before testing. Intel Macs are not covered by this ARM64 controller. Physical boot on Apple Silicon is unsupported. Initial model provisioning is host-side. See [Mac guide](RUN-MAC.md).

Update & Rebuild follows dev-latest, not v1.0; that channel has not been promoted. To update the checked-out v1.0 branch, stop inference, ensure a clean working tree, then run git pull --ff-only and Rebuild & Start (local).

## 2. Linux x86-64 / virtual machine

On Debian/Ubuntu x86-64 (including a Linux development VM):

```sh
sudo apt-get update
sudo apt-get install -y git gcc binutils make clang lld python3 python3-venv python3-numpy qemu-system-x86 ovmf
make all
python3 -m venv .venv
. .venv/bin/activate
pip install torch --index-url https://download.pytorch.org/whl/cpu
pip install 'transformers>=4.51,<5' numpy safetensors huggingface_hub tokenizers
python tools/auto_serve.py --accel tcg --cores 4
```

Use --accel kvm instead only when /dev/kvm is available and accessible (nested virtualization may be unavailable in a VM). The host provisioner downloads the model; guest inference is native. Open http://127.0.0.1:8080 on the Linux host, or use a private SSH port forward from another computer. Do not publicly expose the guest or admin interface. Optional Docker route: docker compose up --build -d. This runs QEMU inside the host container, not Linux inside the AICore guest.

## 3. Bootable USB (x86-64 UEFI preview)

Build on x86-64 Linux with the tools above:

```sh
make all uefi
python3 tools/uefi_usb.py --efi build/uefi/BOOTX64.EFI --kernel build/uefi/kernel.elf --output build/aicore-usb.img
```

This creates a new GPT/FAT32 image without GGUF. Use a new output filename if one exists. Never supply a physical disk as the output path.

1. Back up a spare USB stick: writing the image erases that stick.
2. Use a trusted raw image writer such as Rufus (DD mode) or Etcher; verify the target device and capacity. Never select the internal OS disk.
3. Reboot a spare x86-64 PC and select the UEFI USB entry in its one-time boot menu.
4. The unsigned EFI application requires firmware that permits unsigned test applications. Do not weaken Secure Boot on managed or production machines.
5. Inspect the framebuffer boot log or COM1 diagnostic console. No internal-disk installation is performed.

Model-free and offline boot are intended but not yet accepted. Native HTTPS download, persistent writable model cache, USB keyboard and native USB storage drivers are not finished. For a separate model preload diagnostic, add --model /absolute/path/model.gguf and choose a different output filename; the FAT32 file must be below 4 GiB. Network remains disabled by default on UEFI. See [bare-metal guide](RUN-BARE-METAL.md) for limitations and OVMF testing.

## Features and acceptance

- BIOS x86-64 and ARM64 QEMU boot; experimental x86 UEFI.
- PMM/VMM, SMP Q8 worker pool, native GGUF v3 dense inference; F32/F16/Q8_0/Q4_K/Q5_K/Q6_K. K-quant AVX2/AVX-512/NEON with scalar fallback; K-quant SMP and I8MM pending.
- Qwen3 BPE text chat and SSE; limited raw SentencePiece score-BPE; Llama/Mistral/Gemma inference subsets, not general chat compatibility.
- Local model manager, load/unload, VFS, ATA bulk reads, VirtIO Block and experimental NVMe.
- Native IPv4, DHCP, DNS, UDP, single-connection TCP/HTTP, WebUI. Outbound TCP handshake code exists but is not yet integrated or tested.
- Host Dev Control and optional authenticated Public API gateway. No public service enabled by default; guest HTTP is not TLS.

Baseline real Qwen3 Q4_K_M x86 TCG: 0.6B, 1.7B, 4B PASS; 8B timed out before TCP readiness. [CI evidence](https://github.com/aiautotool/AICore-OS/actions/runs/46209931404). ATA bulk fix and current v1.0 regression remain unverified. No verified physical boot, HVF benchmark or native HTTPS download.

## Tests

```sh
make all gguf-test gguf-chat-test pmm-test vmm-test platform-test net-test storage-test
make -f Makefile.arm64 arm64
python3 tests/tcp_vm_test.py
python3 tests/gguf_vm_test.py --arch x86_64
make uefi
python3 tests/uefi_image_test.py
python3 tests/uefi_vm_test.py
```

Host tests and TCG are functional evidence, not physical hardware benchmarks. See [universal engine](RUN-UNIVERSAL.md) for real model acceptance commands, [network](RUN-NET.md), [storage](RUN-STORAGE.md), [GGUF](RUN-GGUF.md), [backlog](BACKLOG.md) and [CI](https://github.com/aiautotool/AICore-OS/actions). Do not treat development code as fully validated.
