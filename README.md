# AICore OS v0.5 — Native Chat Preview

See [RUN-NATIVE-CHAT.md](RUN-NATIVE-CHAT.md) for the new guest-native tokenizer, single-turn chat and Docker console. The original v0.4 notes below are baseline history, not evidence that the new preview has passed real Qwen3 VM acceptance.

# AICore OS v0.4 — Experimental Multicore Edition

Native x86-64 guest. BIOS bootloader, freestanding C/ASM kernel, Q8 tensor engine, Qwen3-shaped Transformer and HTTP/JSON over QEMU virtual COM2. No Linux/POSIX/libc inside the guest. Host build/provisioning/testing may use Linux and Python.

## What is verified

- Kernel compiles, raw disk image contains valid boot signature. Kernel binary 51,512 bytes (not including model).
- Host native CPU tests: shared persistent tensor worker pool, disjoint row slices and AVX-VNNI. Q8 matrix results are bit-exact at 1, 2, 4 workers.
- Two-layer synthetic Transformer: eight greedy IDs exact across 1, 2, 4 hosted workers; not official Qwen3.
- 11/11 existing REST tests pass in the hosted kernel harness (simulated UART, no BIOS or SMP startup).
- New API exposes `/clock` (`tsc`, `workers`) and token completion timing (`prefill_ticks`, `decode_ticks`, `workers`).
- AP trampoline, xAPIC startup and QEMU fw_cfg CPU discovery compiled; **not yet tested on QEMU/KVM**. Matrix selftest at boot is intended to detect an incomplete worker startup. Supported target is QEMU pc, BIOS, xAPIC, 1..16 vCPUs in acceptance harness; no UEFI or physical hardware support claimed.

## Still blocked / not implemented

- Environment has no `qemu-system-x86_64` or `/dev/kvm`. Hugging Face hostname resolution failed; separate direct config download failed. No official Qwen3 weights downloaded, no real VM boot, no official model token/s measured. No claim of beating llama.cpp or llm.asm.
- Auto model provisioning is **host-side**. Guest receives AQW in RAM via QEMU loader and auto-loads it. Native guest HTTPS download, persistent storage, GGUF, BPE tokenizer, and native TCP/IP remain unimplemented. Do not treat host provisioning as guest-native model installation.
- Prototype has no interrupt/fault recovery, memory protection/isolation (ELF RWX warning), API authentication or TLS. Never expose it to Internet. HTTP is bound to loopback on host.

## Run the actual acceptance on a Linux x86-64 host

Use a dedicated machine with AVX2 and KVM if possible, >=8 GiB host RAM, >=8 GiB free disk. Build dependencies: gcc supporting `avxvnni` target, binutils, make, Python >=3.11, QEMU. Example for Debian/Ubuntu test host:

```
sudo apt-get update
sudo apt-get install -y qemu-system-x86 gcc binutils make python3-venv
python3 -m venv .venv
source .venv/bin/activate
pip install torch --index-url https://download.pytorch.org/whl/cpu
pip install 'transformers>=4.51,<5' numpy safetensors huggingface_hub
```

Real BIOS boot smoke test (TCG, not benchmark): `make vm-test`.

All-in-one host provisioning + Qwen3 real guest benchmark:

```
python tools/auto_vm_bench.py --accel kvm --cores 1,2,4,8 --tokens 32 --repeats 3 --prompt 'Thủ đô Việt Nam là gì?' --reference
```

The launcher builds the kernel, downloads official `Qwen/Qwen3-0.6B` (fixed commit `167b8104f88905a951069f5f95f9776908da5f68`), quantizes to AQW Q8, checks/reuses payload SHA-256, starts separate guests, asserts guest worker count/selftests, warms up, measures and checks exact greedy IDs across CPU counts, optionally compares against hosted native and FP32 PyTorch. No Python/inference library in guest. TCG fallback (`--accel tcg --cores 1,2 --tokens 4 --repeats 1`) only for functional tests; not for claims about performance.

Results: `build/qwen3-vm-report.json`, `build/qwen3-vm-*.log`, `build/qwen3-reference.json`. KVM TSC calibrated against host monotonic clock; prefill rate = input IDs / prefill seconds; decode rate = (generated count - 1) / decode seconds (first token comes from prefill). These include greedy output selection but exclude HTTP transport and model load. Wall request time is reported separately. Not a competitor benchmark: AQW quantization/layout differs from competitor, CPU topology/pinning and prompts must be controlled before comparison.

### Start Qwen automatically with Docker

Install Docker with Compose, then run `docker compose up --build -d`. The image uses Linux x86-64; on ARM Docker emulates x86 and inference can be very slow. The first start downloads and quantizes Qwen3-0.6B on the host side before booting the guest. Docker volumes retain the model and verified payload across restarts. The service restarts automatically unless stopped explicitly; after Docker starts, allow time for the guest to boot. Check progress with `docker compose logs -f` and readiness with `docker compose ps` or `curl http://127.0.0.1:8080/health`: Qwen is ready only when `qwen_loaded` is `true`. A failed download or model load does not start a tiny-model fallback. Stop with `docker compose down` (volumes are retained).

The guest Qwen API accepts token IDs at `/v1/token-completions`; `/v1/completions` is the separate tiny demonstration model. Use `tools/qwen3_check.py` with the provisioned tokenizer to encode text and decode output. The published port binds to host loopback only; this prototype has no authentication or TLS. The Docker setup defaults to TCG and is not a performance benchmark. KVM needs additional host device access and configuration.

Start the persistent running REST guest with automatic **host** model provisioning:

```
python tools/auto_serve.py --accel kvm --cores 4
curl http://127.0.0.1:8080/health
python tools/qwen3_check.py check --backend rest --prompt 'Thủ đô Việt Nam là gì?' --tokens 32
```

Local test using compiled code without VM (does not prove boot):

```
make all qwen-test all host-runner rest-test native-guest-test smp-bench
python tests/smp_model_test.py
```

GitHub Actions workflow: `.github/workflows/qwen3-vm-acceptance.yml`. Run manually on a repository containing this code. TCG default verifies functionality only; KVM requires accessible `/dev/kvm`. Workflow is prepared, not executed remotely. Source docs in `docs/v03/` describe old versions only.

### macOS one-command control

See [RUN-MAC.md](RUN-MAC.md) for `./aicore.sh setup`, `rebuild`, `start`, `stop`, `status`, `health`, `logs` and `open` on Apple Silicon.

### Mac browser development control

Run `./aicore.sh ui` to open the local Dev Control dashboard (port 8765). Build, rebuild, start, stop, restart and inspect logs without typing shell commands. See [RUN-MAC.md](RUN-MAC.md). This is host-only; the embedded OS WebUI remains separate.

## v0.10 native network preview

See [RUN-NET.md](RUN-NET.md). Default Mac launcher uses ARM VirtIO-MMIO Net and guest IPv4/TCP/HTTP; legacy UART HTTP remains an opt-in diagnostic. Not yet physical-LAN or production TCP acceptance.

Native storage preview: [RUN-STORAGE.md](RUN-STORAGE.md).

## GGUF model engine preview

See [RUN-GGUF.md](RUN-GGUF.md) for native GGUF v3 token-ID inference, supported architecture and quantization subsets, disk loading and test instructions. Text chat remains on the AQW/ATK1 path until native GGUF tokenizers are implemented.

### Universal Model Engine iteration 2

See [RUN-UNIVERSAL.md](RUN-UNIVERSAL.md).

### UEFI USB preview (x86-64)

Build `make uefi`, then create a new GPT/FAT32 image with `tools/uefi_usb.py`. See [RUN-BARE-METAL.md](RUN-BARE-METAL.md). This experimental firmware handoff and optional GGUF preload are not yet physical hardware qualification. Network is disabled by default; only enable the existing RTL8139 API on an isolated test LAN.
