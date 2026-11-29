# Speed preview (baseline: v0.5-native-sse f431844)

Changes: reuse activation half scales and VNNI correction across matrix rows; compute RoPE angles once per token; dequantize embedding scales once per block; traverse V-cache contiguously and divide attention scores once per position. No model format change, approximate math change, or new CPU instruction requirement. Preserve float accumulation order. The matrix path uses <=8 KiB scratch per worker; larger dimensions fall back to per-row evaluation.

Build/regression: `make all qwen-test rest-test chat-test`. Host harness requires permission to map low addresses; actual boot and SSE guest tests run in the existing GitHub workflow. `make smp-bench` reports host Q8 matrix throughput (not end-to-end LLM token/s). Compare with the previous branch using the same compiler, CPU allocation and flags. For actual model acceptance use the existing Qwen3 VM multicore workflow. TCG timings are functional only; use KVM and identical hardware/model/prompt for performance comparisons.

Docker Compose accepts `AICORE_CORES` from the environment (default 1). For example `AICORE_CORES=4 docker compose up --build -d --force-recreate`. More virtual cores are not guaranteed to improve latency, especially under Apple Silicon x86 emulation; compare 1, 2 and 4. No ARM64 guest support. Existing SSE API and 512 output / 1024 context limits remain unchanged.

Local verification: host Q8 and synthetic model tests passed, including 128 positions of bit-exact logits against baseline, REST 11/11, streaming 1/65/512 tokens. No local QEMU/KVM or real Qwen3 run in this build environment. No claim of beating llm.asm.
