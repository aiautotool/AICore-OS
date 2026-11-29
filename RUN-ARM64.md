# AICore OS v0.7 ARM64 native preview

Baseline v0.6-speed (`50a343e6a24ef04bff6b7883d968fa703718f008`). Separate ELF64/AArch64 kernel for QEMU virt, not a Linux image, not an ARM64 port of Docker. Direct ELF boot, EL1 translation tables and cacheable RAM, PL011 UART, ARM generic timer, NEON and runtime-detected signed DotProd (SDOT), experimental PSCI SMP (1–8 CPUs). Model, tokenizer, SSE and inference are shared with x86. No ARM-specific model conversion beyond existing AQW/ATK1 packaging. No I8MM yet. No physical Mac boot support.

## Apple Silicon (native macOS Terminal, not Docker)

Install Homebrew if needed, then:

```sh
brew install qemu llvm lld python@3.12
make -f Makefile.arm64 arm64 ARM_CC="$(brew --prefix llvm)/bin/clang" ARM_LD="$(brew --prefix lld)/bin/ld.lld"
$(brew --prefix python@3.12)/bin/python3.12 -m venv .venv-arm
source .venv-arm/bin/activate
python -m pip install torch 'transformers>=4.51,<5' numpy safetensors huggingface_hub
python tools/run_arm64.py --accel hvf --cores 4 --official
```

The optional prebuilt ELF in the release bundle can be copied to `build/arm64/aicore.elf` instead of compiling. The model is provisioned on host, then passed to guest at boot. Host Python only prepares assets and launches QEMU; no host AI inference or per-request tokenization. `--accel hvf` explicitly requires native Apple Silicon Python and does not silently fall back to TCG. If multicore startup fails, try `--cores 1`; `--accel tcg` is only for diagnosis. API and console use the same PL011 port in separate modes to support older QEMU versions. Use `--console` for the interactive guest instead of HTTP. Do not run two instances on port 8080; stop the previous Docker service first.

In another Terminal:

```sh
curl http://127.0.0.1:8080/health
curl -N --max-time 1800 http://127.0.0.1:8080/v1/chat/completions -H 'Content-Type: application/json' -d '{"model":"qwen3:0.6b","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":128,"stream":true}'
```

Expect `arch:arm64`, `selftests:true`, `chat_ready:true`, `backend:ARM-DotProd` or `ARM-NEON`, and `workers` equal to requested vCPUs. These are acceptance conditions, not results observed on a Mac yet. Default context 1024 and max chat output 512, greedy one-turn chat. The ARM `/clock` legacy `tsc` value is a generic architectural counter, not CPU cycles. No performance comparison using it without calibration. HTTP is bound to host loopback only (no authentication or TLS). QEMU virt uses a fixed 1 GiB RAM contract, loader config at 0x41000000 and model at 0x42000000; use the supplied launcher, not arbitrary machines or memory sizes. No native filesystem, networking, disk or downloader.

## Acceptance

- Local x86 cross-build using clang/lld: AArch64 static ELF, no undefined symbols, SDOT and NEON opcodes inspected. Portable RoPE sin/cos checked against libm over 65537 points. x86 existing regression suite rerun. None proves ARM execution.
- `python tests/arm64_vm_test.py --accel tcg --cores 1,2,4` exercises actual VM boot, selftests, workers, synthetic chat and SSE. Requires QEMU, NumPy and native host C compiler for tokenizer fixture. `--official` provisions pinned Qwen3 and also checks token-ID endpoint parity. On an Apple Silicon Mac use `--accel hvf` for actual native timing; compare identical prompt, output and CPU counts.
- New workflow `.github/workflows/arm64-test.yml` builds and tests actual ARM QEMU, optionally downloads official model. TCG is functional only, not a native-speed benchmark.
- This development environment has no ARM emulator or HVF, so ARM boot, PSCI SMP, native Qwen3 and HVF token/s remain unverified locally. Do not merge or claim a native performance gain until acceptance passes.
