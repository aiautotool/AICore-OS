# Universal Model Engine iteration 2 (preview)

Base: v0.12-gguf-chat. Guest remains freestanding; host tools only provision unmodified files and run tests.

## Local Model Manager

Place trusted `.gguf` files under `models/` in the repository. Restart `./aicore.sh ui`, click Scan models/, select a file and Restart or Rebuild. Switching to another model disk restarts the VM. The native Load/Unload buttons operate on the GGUF file already on the attached disk without rebooting: unload frees PMM allocations for weights, metadata, tokenizer and workspace; load reads the same file again. They do not delete files. Stop the public tunnel / finish inference first; no concurrent sessions. The controller stops its public tunnel before lifecycle operations. AQW is not hot-unloadable. The new kernel endpoints are local-only development interfaces, not public gateway allowlisted. Actual VM lifecycle acceptance is in `tests/gguf_vm_test.py`.

```sh
curl http://127.0.0.1:8080/system/model
curl -X POST http://127.0.0.1:8080/system/model/unload
curl -X POST http://127.0.0.1:8080/system/model/load
curl http://127.0.0.1:8080/v1/tokenize -H 'Content-Type: application/json' -d '{"prompt":"AI là gì?"}'
```

`/system/model` exposes `tokenizer`, `template_present`, `k_quant_backend`. `template_present` describes metadata read by a supported tokenizer, not template execution. Qwen3 byte BPE uses fixed single-user non-thinking chat template. Added GGUF `llama` SentencePiece score-BPE subset: scores, space marker/dummy prefix, UTF-8, byte fallback and raw encode/decode. This is not SentencePiece unigram, precompiled normalization or general Jinja evaluation. Non-Qwen chat stays disabled; raw tokenization may be used via `/v1/tokenize` (no automatic BOS, 128 IDs max). Unsupported normalization/tokenizer metadata may be rejected or require reference verification.

## K-Quant

Packed Q4_K/Q5_K/Q6_K float-activation kernels use AVX2, AVX-512F/BW with XCR0 guard, or ARM NEON. No whole-model expansion. Different reduction order changes rounding. Scalar fallback remains. K matrices are still single-worker; Q8 uses existing SMP. I8MM (integer activation path) is not implemented. Native AVX-512/NEON guest acceptance is separate from host x86 parity. BIOS loader expanded to 192 KiB; linker still checks BSS against stack.

## Real GGUF acceptance

Use a separate host test environment; it downloads unmodified public Q4_K_M GGUF with resolved revision and LFS SHA-256, and downloads only the reference tokenizer.json from official Qwen. No external runtime inside guest. Model test uses a native TCP request, raw Vietnamese/emoji tokenizer parity, token-ID generation, chat JSON and matching SSE. It records the actual output and end-to-end time. The test does not establish generated token parity against a reference runtime unless explicit `--expect` is supplied to the lower-level VM test. It is not a quality benchmark.

```sh
# On a Mac with enough RAM/storage, after building ARM64:
.venv-arm/bin/pip install huggingface_hub tokenizers
.venv-arm/bin/python tools/real_gguf_acceptance.py --arch arm64 --accel hvf --size 0.6B --cores 4
# Repeat --size 1.7B, 4B, 8B; optional --ram-gib override.
```

Default RAM for these tests: 2/4/8/8 GiB; x86 fragmented physical RAM may require more for a contiguous model allocation. Allow at least model size twice in host storage. Real tests must fail (not report success) if file, tokenizer, model or RAM is unsupported. GitHub workflow `gguf-real-test.yml` can run each size on x86 TCG; optional branch `v0.12-real-gguf-acceptance` triggers all four on push. Mac HVF and real GGUF not verified in this local build environment; no QEMU or Hugging Face network access.
