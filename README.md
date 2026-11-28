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

Start the persistent running REST guest with automatic **host** model provisioning:

```
python tools/auto_serve.py --accel kvm --cores 4
curl http://127.0.0.1:8080/health
python tools/qwen3_check.py check --backend rest --prompt 'Thủ đô Việt Nam là gì?' --tokens 32
```

Local test using compiled code without VM (does not prove boot):

```
make all qwen-test all host-runner rest-test native-guest-test smp-bench
python tools/smp_model_test.py
```

GitHub Actions workflow: `.github/workflows/qwen3-vm-acceptance.yml`. Run manually on a repository containing this code. TCG default verifies functionality only; KVM requires accessible `/dev/kvm`. Workflow is prepared, not executed remotely. Source docs in `docs/v03/` describe old versions only.
