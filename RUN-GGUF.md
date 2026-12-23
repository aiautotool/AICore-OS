# Native GGUF engine — v0.12 preview

This is a dense-model, single-file, little-endian GGUF v3 reader and native token-ID inference engine. The original AQW/ATK1 path stays compatible. Weights remain in their on-disk quantized layout after the kernel loads the file into mapped physical RAM from AICFS1 or GPT/FAT32 MODEL.RAM; there is no conversion to AQW, external inference library, or host inference. The host provisioning wrapper creates a disk image containing the unchanged GGUF bytes. This is **not** demand paging.

## Supported subset

- F32 (type 0), F16 (1), Q8_0 (8), Q4_K (12), Q5_K (13), Q6_K (14). Q4_K_M/Q5_K_M are mixed quantization recipes, not tensor types. Files are accepted only if every tensor uses a supported layout and the model meets the architecture constraints. Q8_0 matrix-vector operations reuse the SIMD/SMP path with quantized activations. Other matrices use a scalar float32 reference kernel with blockwise dequantization; no whole-model FP32 expansion. F16 refers to weights, not FP16 activation arithmetic.
- `qwen3`: dense Qwen3, per-head Q/K RMSNorm, split-half RoPE, SwiGLU; tied or separate output weights.
- `llama`: classical dense Llama, adjacent-pair RoPE, RMSNorm, SwiGLU; optional dense sliding-window attention for Mistral files using the same `llama` architecture tag. These are not general Llama/Mistral family compatibility claims.
- `gemma`: original Gemma dense decoder with split-half RoPE, sqrt(embedding size) input scaling, GELU-tanh gated FFN, and GGUF's pre-adjusted RMSNorm weights. Gemma2/3/4 are not supported.
- Metadata limits: 64 layers, hidden size <=8192, FFN <=32768, <=128 heads, power-of-two head dimension <=256, vocab <=262144. Native context is min(1024, declared context). Greedy token-ID endpoint accepts up to 128 prompt IDs and 64 new IDs, subject to context. Models must fit a contiguous physical allocation plus workspace and KV cache. On fragmented x86 memory, total free RAM is not sufficient proof that a model fits.
- Reject unsupported architectures, tensor names/types/shapes, overlapping/out-of-bounds tensor ranges, split files, explicit unsupported RoPE scaling, MoE and softcapping. No general metadata/architecture completeness or model-content authenticity guarantee. Use trusted files only. Qwen3 GGUF with compatible GPT-2 byte BPE (`tokenizer.ggml.pre=qwen2`) now imports vocabulary, token types and merges in the guest, using the existing fixed single-turn non-thinking Qwen3 chat template. Other tokenizers and arbitrary Jinja templates are not supported; unsupported metadata keeps token-ID inference enabled but chat_ready false. No automatic model download or runtime model switch. No IQ/TQ/BF16 or other quant types. Some Llama 3 variants with rope-frequency tensors or scaling will be rejected.

References for file layout and type semantics (no external code linked into guest): https://github.com/ggml-org/ggml/blob/master/docs/gguf.md and https://github.com/ggml-org/llama.cpp/blob/master/gguf-py/gguf/quants.py. Architecture-specific RoPE and Gemma normalization were checked against llama.cpp architecture/conversion documentation.

## Mac

```sh
git fetch origin
git switch v0.12-gguf-chat
./aicore.sh rebuild --cores 4 --ram-gib 4 --payload /absolute/path/model.gguf
curl http://127.0.0.1:8080/system/model
curl http://127.0.0.1:8080/v1/models
curl http://127.0.0.1:8080/v1/token-completions -H 'Content-Type: application/json' -d '{"model":"aicore-gguf","tokens":[3,7],"max_tokens":4}'
```

The IDs are a diagnostic example, not meaningful text. Supply IDs from the exact file's tokenizer for real prompts. `aicore-gguf` is the currently loaded model alias, not a catalog or a text chat endpoint. Existing managed VM settings retain the payload on rebuild; after stopping, pass `--payload` again if you want to use this file. The disk wrapper adds a 512-byte volume header and sector padding; it does not change model contents. RAM choice must fit the weights and KV/cache. `./aicore.sh health` accepts token-only GGUF readiness for a configured `.gguf` payload. The native WebUI selects `aicore-gguf` for compatible GGUF text chat. Public chat gateway requires chat_ready true. To return to official AQW chat, stop the VM and rebuild without custom `--payload`. Restart Dev Control after source updates if required.

## Tests

`make gguf-test` builds the host test library and runs independent quant block encoders plus four tiny model graphs (dense Qwen3, classical Llama, Llama-tagged sliding-window Mistral, original Gemma). Fixtures include GQA and mixed quant types, a tied output for Gemma, four sequential token steps and independent numerical reference; Q8 activation quantization is included in that reference. The test is not a real Hugging Face model or a performance benchmark. The generated fixture files are under build/, not part of Git.

```sh
make all gguf-test
make -f Makefile.arm64 arm64
python3 tests/gguf_vm_test.py --arch x86_64
python3 tests/gguf_vm_test.py --arch arm64
# On a Mac with sufficient RAM, for a real file and externally verified token IDs:
python3 tests/gguf_vm_test.py --arch arm64 --accel hvf --ram-gib 4 --model /path/model.gguf --tokens 3 7 --max-tokens 4
```

Without `--expect` on the real file the test only confirms token generation, not numerical parity. Supply four trusted reference IDs with `--expect` to check greedy parity for the same quantization and prompt. Actual guest CI tests boot from an attached model disk and use native TCP HTTP; no QEMU RAM loader. Real model weights, native Mac HVF and physical boot are not validated by host unit tests. No throughput claim; scalar K-quant kernels need optimization.

## Qwen3 native text/SSE preview

`make gguf-chat-test` checks byte BPE ranks, Vietnamese/emoji roundtrip, fixed non-thinking chat prompt IDs, malformed metadata and PMM cleanup. Both VM workflows additionally boot a deterministic synthetic GGUF and require native text and SSE output through TCP. Real official GGUF weights and Mac HVF remain unverified; no SentencePiece, arbitrary template evaluation, complete NFC normalization, or chat support for Llama/Gemma/Mistral in this patch.

```sh
curl http://127.0.0.1:8080/health
curl -N http://127.0.0.1:8080/v1/chat/completions -H 'Content-Type: application/json' -d '{"model":"aicore-gguf","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":128,"stream":true}'
```

`chat_ready` and `streaming` must be true before testing. If false, the exact GGUF metadata/architecture may not match the supported tokenizer. Rebuild preserves the configured model disk. The tokenizer is created inside the guest; Python generates a model-independent Unicode category table only during compilation.

## Iteration 2

See [RUN-UNIVERSAL.md](RUN-UNIVERSAL.md) for the new local Model Manager, native GGUF unload/reload, SentencePiece raw tokenizer, K-Quant SIMD and real-model acceptance harness. Older limitations described above apply unless explicitly superseded there.

## Default USB model

`make usb-image-with-model` provisions Qwen3 0.6B Q4_K_M on the build host and puts it on the UEFI USB image as `MODEL.GUF`; the kernel attempts to load it at boot. The download is pinned to a Hugging Face revision and verified by size and SHA-256. Allow at least 2 GiB of guest RAM for this model. First-time image creation requires an Internet connection on the build host. This does not implement model downloads inside the guest.

Use `make usb-image MODEL=/path/to/model.gguf USB_IMAGE=build/custom.img` for a different model. `make usb-image` and `make usb-image-empty` produce a model-free boot image without a download. Image creation refuses to overwrite an existing path. The default model and images are ignored by Git.
