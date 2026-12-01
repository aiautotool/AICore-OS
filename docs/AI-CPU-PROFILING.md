# AI CPU profiling and Q4_K experiment

The existing GGUF inference path remains the default. Q/K/V and gate/up are
already grouped into worker submissions; they are not fused arithmetic kernels.

## In-guest phase profiler

Profiling is disabled by default. The experimental guest HTTP service must be
explicitly enabled in the boot image, and has **no authentication or TLS**.
Use an isolated network. With a QEMU host-forward to guest TCP 8080, replace
`PORT` below with the forwarded host port:

```sh
curl -sS -X POST -d '' http://127.0.0.1:PORT/system/ai-profile/enable
# Make a chat or token-completion request here.
curl -sS http://127.0.0.1:PORT/system/ai-profile
curl -sS -X POST -d '' http://127.0.0.1:PORT/system/ai-profile/disable
```

The snapshot covers the latest successfully completed profiled request;
`valid: false` means that no complete snapshot is available. Enabling or
disabling resets it. A failed or cancelled request invalidates its partial
snapshot. `steps` counts transformer forwards, including prompt and generation.
`qkv_ticks` includes input normalization and activation quantization;
`attention_ticks` includes RoPE and KV operations; `output_ticks` includes
output projection and residual; `ffn_ticks` includes normalization, FFN and
residual; `logits_ticks` covers the final vocabulary projection. These are
elapsed intervals on the submitting CPU, **including worker synchronization
and waiting**, not the sum of CPU cycles across workers. They exclude some work
such as tokenization and embedding. `prefill_ticks` and `decode_ticks` are
whole-phase intervals from the existing request timer, not additional time to
add to the stage counters.

Ticks are raw TSC on x86 and the architectural counter on ARM; their frequency
is not asserted here. Do not assume they are nanoseconds or CPU cycles. The
profiling reads add overhead. QEMU TCG timings are for correctness only; use a
real x86 UEFI system and an independently calibrated stable counter for speed
claims. The service only reports a request after the synchronous operation ends.

## Experimental Q4_K integer dot

`gguf_q4k_q8_matvec` and `gguf_q4k_q8k_matvec` are standalone research
kernels. The first takes per-32 Q8_0 activations; the second uses a Q8_K-style
block of 256 values, one FP32 scale and 16-value sums. Our quantizer is not
claimed to produce byte-identical GGML Q8_K blocks. Both use the existing signed
integer dot backend and apply Q4_K's minimum correction. Activation
quantization changes model outputs. Neither path is connected to normal
inference or model loading. They currently handle Q4_K only, run single-threaded,
and unpack weights inside each row. Q5_K, Q6_K, optimized packed SIMD and
production integration remain future work.

Run `make gguf-test` for independent Q4_K block/reference and signed-range
checks. Run `make gguf-q4k-bench` for a hosted single-thread synthetic matrix
comparison, including activation quantization. Its timing and absolute error
are not model throughput or model-quality measurements. Before integration,
measure end-to-end latency and memory on physical x86 CPUs, compare against the
current FP-activation path, and evaluate logits, greedy tokens and language
quality across real models and representative prompts.
