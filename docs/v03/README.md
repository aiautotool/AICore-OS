# AICore OS v0.3 REST API edition

See [RUN-REST.md](RUN-REST.md) for the current launch and API instructions, test coverage and limitations. The following v0.2 notes describe the underlying inference architecture and remain useful for reference.

# AICore OS v0.2 — native CPU inference research prototype

An independent BIOS/x86-64 kernel, written from scratch in freestanding C and assembly. No Linux kernel, GRUB, libc, AI framework, POSIX, GPU, or guest userspace at runtime. Host-side tools may use a conventional OS, GCC/binutils, Python, NumPy, and (for converting official weights) PyTorch + safetensors. The project does not include or fork llm.asm or llama.cpp code.

**Status: built and tested on host; guest boot remains unverified.** No QEMU executable or accessible KVM device was available in the build environment. This is not yet an end-to-end Qwen3 chat system and does not establish performance superiority over llm.asm.

## Build and test

```sh
make all test qwen-test bench host-runner
./build/qwen-run build/fixture.aqw 8 4 3 7
```

The last command yields `17 17 17 17` from a deterministic random-weight, 2-layer synthetic Qwen-shaped model. The original tiny trained model from v0.1 remains available via `gen ai`. The Python reference independently evaluates the quantized network, comparing four sequential inputs with GQA, Q/K normalization, RoPE and KV-cache; chosen SIMD dispatch also matches the scalar logits bit-for-bit. This is not a test of the official Qwen3 weights.

`make qwen-test` regenerates the fixture, including `src/qw_fixture.h`. If rebuilding after regeneration, run `make all` again. Source ships with the generated header, so building the kernel itself does not require NumPy. The image is 16 MiB sparse raw disk, boot stage is 512 bytes, kernel binary about 40 KB (includes both test models); `nm -u build/kernel.elf` returns no unresolved symbols. Linker warns of an RWX LOAD segment; paging is intentionally identity-mapped with no W^X yet. Experimental only, no security isolation.

## Guest smoke test (requires QEMU)

```sh
make vm-test
```

This test script is provided but was not executed against QEMU in the build environment. It checks the serial boot banner, Q8 and Qwen fixture selftests, then direct-RAM fixture loading and exact expected generated IDs. Manual startup:

```sh
qemu-system-x86_64 -machine pc -cpu max -m 64M -smp 1 \
  -drive file=build/aicore.img,format=raw,if=ide \
  -display none -serial stdio -monitor none -no-reboot
```

Guest commands: `help`, `status`, `vocab`, `gen ai`, `test`, `qtest`, `qwtest`, `qload CONTEXT`, `qrun N TOKEN_ID...`, `halt`. `qrun` starts a fresh sequence; no native text tokenizer, chat template, EOS detection or multi-turn UI yet. Serial line length is 127 characters. CPU detection selects scalar, AVX2 or AVX-VNNI when supported. The kernel enables XSAVE/XCR0 for AVX. Single core only, interrupts disabled after boot, no general scheduler or network.

## Experimental real Qwen3-0.6B path (NOT validated with official weights)

Get the official model directory including `config.json` and `.safetensors` from https://huggingface.co/Qwen/Qwen3-0.6B . Use a trusted source. Convert on the host:

```sh
python3 -m pip install numpy torch safetensors
python3 tools/pack.py /path/to/Qwen3-0.6B build/qwen3.aqw
make host-runner
./build/qwen-run build/qwen3.aqw 128 8 151643
```

That host runner accepts numerical token IDs and prints numerical IDs, not text. It supports tied embeddings, dense Qwen3 with no attention bias/sliding window, RoPE theta 1e6 and RMS epsilon 1e-6. Quantization is custom Q8 block32 with FP16 scales for both weights and activations; this is not a general GGUF importer and cannot be assumed bit-exact with llama.cpp Q8_0. No full model accuracy or benchmark is available yet. Qwen3 config: https://huggingface.co/Qwen/Qwen3-0.6B/blob/main/config.json .

For experimental direct RAM loading:

```sh
python3 tools/ram_payload.py build/qwen3.aqw build/qwen3.ram
qemu-system-x86_64 -machine pc -enable-kvm -cpu host -m 2G -smp 1 \
  -drive file=build/aicore.img,format=raw,if=ide \
  -device loader,file=build/qwen3.ram,addr=0x1000000,force-raw=on \
  -display none -serial stdio -monitor none -no-reboot
```

Then in the guest:
```
qload 128
qrun 8 151643
```

The QEMU generic loader writes data to physical 16 MiB before execution; the kernel checks the E820 available range and uses the packed weight buffer in place, then allocates scratch and KV cache immediately above it. The guest does not copy weights. Current identity map is restricted to the first 1 GiB even when more RAM is assigned; context and model must fit. Direct-RAM handoff depends on QEMU/firmware behavior; **untested**. Do not use on real hardware. QEMU loader docs: https://www.qemu.org/docs/master/system/generic-loader.html . For a quick test with the smaller fixture use `python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram`, the same loader option and `qload 8`, `qrun 4 3 7`.

## Native AQW1 format

Little endian, header: magic `AQW1`, seven u32 (hidden size, FFN size, query heads, KV heads, head dimension, layers, vocabulary). Every tensor padded to a multiple of 4 bytes. Order: float32 inverse RoPE frequencies, Q8 embedding, float32 final norm; for each layer: float32 input RMS, post-attention RMS, query RMS, key RMS, then Q8 matrices Q, K, V, O, gate, up, down. Matrices row-major, blocks of 32 elements: little-endian FP16 scale followed by 32 signed INT8. Output uses tied embedding weights. RAM payload wrapper: little-endian u64 magic 0x314d415257514341 and u64 file size, then AQW1 bytes. No checksum or signature yet. Trusted finite weights only; the parser validates shape, size and truncation, not arbitrary hostile contents.

## Competitive roadmap and gates

1. Verify the VM smoke test, fix boot defects; native E820 allocator, exception handlers and W^X.
2. Official Qwen3-0.6B: native BPE tokenizer/chat template, official weights, 64-token greedy and logit comparison against FP32 and matched Q8_0 references. Match quantization for the eventual benchmark.
3. Real APIC SMP startup; persistent worker team, row/tile partition, deterministic reduction, head-major KV layout, SIMD scale conversion, tiled prefill and AVX-512/VNNI where available. Decode speed depends on memory bandwidth; measure before optimizing.
4. Benchmark llama.cpp and llm.asm under identical hardware/vCPU affinity, NUMA placement, context, quantization, prompt/decode lengths and warmup. Report median, spread, TTFT, decode tok/s, prefill tok/s, RAM, boot time. Compare at 1,4,8,16 threads. Do not claim superiority until these gates pass.
5. Native model/session manager, diskless BIOS/UEFI and VirtIO networking, API, multi-model and Q4 support. No Linux inside the guest.

Baseline competitor: https://github.com/alesha-pro/llm.asm (author-reported figures, not independently reproduced here).
