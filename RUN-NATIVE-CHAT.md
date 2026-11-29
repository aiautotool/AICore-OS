# AICore OS v0.5 native chat preview

Baseline GitHub main `45522ee293f2c82cd3f07e3c09845ee0096b8730`. This is a separate preview from the earlier VirtualBox preview. No ARM64 guest changes. Do not treat the implementation as a verified official Qwen3 chat release yet.

## Mac Apple Silicon / Docker

Extract the source ZIP into a new directory, or apply the supplied git patch to a clean checkout of the baseline on a new branch. Use a new Compose project name to avoid replacing an existing deployment. Stop any service currently binding host port 8080 before starting.

```sh
docker compose -p aicore-chat up --build -d
docker compose -p aicore-chat logs -f
```

The host downloads and quantizes pinned official Qwen3-0.6B and converts tokenizer.json to ATK1 (byte vocabulary, ranked merge table, Unicode category table). The guest loads both from RAM; it performs tokenization, chat templating, greedy inference and detokenization itself. Python is still used for provisioning, QEMU launch and tests, not per chat request. The previous cached payload is invalidated by the ATK1 marker. First start needs disk space and network access. ARM host uses emulated x86 Docker plus TCG guest; slow, not a valid native performance benchmark.

```sh
curl http://127.0.0.1:8080/health
```

Require `qwen_loaded:true` and `chat_ready:true` before using chat.

```sh
curl --max-time 900 http://127.0.0.1:8080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"qwen3:0.6b","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":16,"temperature":0,"stream":false}'
```

For console, after readiness, attach (detach with Ctrl-P then Ctrl-Q; do not use Ctrl-C to stop the service):

```sh
docker attach --sig-proxy=false "$(docker compose -p aicore-chat ps -q aicore)"
```

Press Enter and enter `chat AI là gì?`. This console command defaults to at most 512 output tokens. Docker terminal attach is prepared but not tested in this environment.

## Streaming SSE

Use HTTP/1.1 and `stream:true`; `curl -N` disables client buffering:

```sh
curl -N --max-time 3600 http://127.0.0.1:8080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"qwen3:0.6b","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":512,"stream":true}'
```

`GET /health` exposes `streaming:true` when chat is ready. The guest emits HTTP chunked SSE directly before and during inference: an assistant role event, UTF-8 content deltas, `finish_reason` (`stop` or `length`), `[DONE]`, then the HTTP zero chunk. UTF-8 bytes split across token boundaries are buffered until a complete codepoint is available. If inference fails after HTTP headers are sent, an SSE error event precedes `[DONE]`; clients must check for errors. `stream:false` retains JSON and usage counts. The streaming API currently omits usage and does not implement `stream_options`, cancellation or concurrent requests. COM2 is a single serial transport; disconnect does not guarantee inference cancellation. Keep clients sequential and allow a sufficiently long timeout. `curl -N` still displays SSE JSON; a client may render only `delta.content`.

## Test and limitations

`make all qwen-test rest-test chat-test native-guest-test` passes locally. `chat-test` uses a synthetic tokenizer and synthetic weights producing AAAA, not a meaningful Qwen3 answer; it executes compiled kernel with simulated UART. Real QEMU boot and official tokenizer/model tests are still required on the new commit. The existing GitHub workflow `Qwen3 VM multicore acceptance` now requires an exact reference tokenizer comparison for 10 fixed NFC prompts and compares guest chat output to the existing token-ID endpoint. Set TCG, 1,2,4 cores, 4 tokens for functional acceptance; use KVM and controlled hardware for benchmarks. `make vm-test` checks actual BIOS boot using the original fixture. `make chat-test` checks native SSE framing at 1, 65, 512 tokens and split UTF-8. `python3 tests/chat_test.py --vm` checks the synthetic chat/SSE fixture in QEMU and is included in the boot workflow. Official model acceptance additionally compares SSE with non-stream output and reports wall-clock first visible text latency; TCG timings are diagnostic only.

Preview constraints: one user message, no system/assistant history, greedy only (`temperature:0`), streaming SSE or non-stream JSON, max 512 chat output tokens and 128 formatted input tokens, bounded JSON request and 32 KiB decoded response buffer (per fragment for SSE, total for non-stream; oversized decoded output is rejected), 1024-token default guest context. Legacy token-ID and tiny endpoints retain the 64-output-token limit. UTF-8 input accepts precomposed/NFC Vietnamese; full NFC normalization, complete added-token semantics and parity for all Unicode versions remain unimplemented. No native networking, downloader or filesystem; host-side provisioning, HTTP over COM2. No TLS/authentication, keep on loopback. The model discovery alias is available only when tokenizer is loaded. Chat JSON has a fixed placeholder ID and timestamp 0. No performance or full OpenAI API compatibility claim.
