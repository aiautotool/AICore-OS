# AICore OS 0.3 — native REST API prototype

The HTTP/1.x parser, JSON handling and inference live in the freestanding x86-64 guest. QEMU forwards TCP bytes into the guest's second UART; QEMU (host), not the guest, terminates TCP. There is no guest Ethernet, IP stack, Linux, libc, or web server dependency. COM1 remains the console. This is a single-request-at-a-time local development interface, not an Internet-facing server.

## Start from the prebuilt ZIP
Install QEMU on your host and ensure `qemu-system-x86_64` is on PATH (or set `QEMU` to its executable path). Python 3 is used only to launch the VM. Extract ZIP, open a terminal in the extracted directory, and run:

```
python3 tools/run_rest.py
```

On Windows, use `py -3 tools/run_rest.py` if `python3` is unavailable. Default: 64 MiB, single vCPU, included synthetic AQW fixture, HTTP socket bound to 127.0.0.1:8080. The guest auto-loads a valid RAM model with a 512-token context at startup; `qload 8` on its console selects the fixture's short test context. To use only the built-in tiny text model, add `--tiny-only`. Stop QEMU with Ctrl+C in its console. Use another terminal for API calls:

```
curl http://127.0.0.1:8080/health
curl http://127.0.0.1:8080/v1/models
curl -H 'Content-Type: application/json' -d '{"model":"aicore-tiny","prompt":"ai","max_tokens":4}' http://127.0.0.1:8080/v1/completions
curl -H 'Content-Type: application/json' -d '{"tokens":[3,7],"max_tokens":4}' http://127.0.0.1:8080/v1/token-completions
```

On PowerShell use `Invoke-RestMethod` with `-Method Post -ContentType 'application/json' -Body '{"prompt":"ai","max_tokens":4}'` or an HTTP client such as Postman. Tiny completion returns generated suffix `runs on cpu`. AQW fixture returns token IDs `[17,17,17,17]` for `[3,7]`. These are test models, not a real chatbot.

## API contract

- GET `/health`: status, OS version, whether AQW is loaded.
- GET `/v1/models`: model list (OpenAI-shaped subset).
- POST `/v1/completions`: `prompt` required; optional `model: aicore-tiny`, `max_tokens` (1–64, default 8). Tiny model vocabulary is limited; unknown words are rejected, and its context is eight total tokens including BOS. Returns generated suffix in `choices[0].text`.
- POST `/v1/token-completions`: `tokens` array (1–128 IDs), `max_tokens` (1–64, default 8), optional `model: aicore-aqw`; returns greedy token IDs. Requires AQW in RAM. Each call resets the context and there is no EOS stopping for this token endpoint.
- No full OpenAI compatibility, chat endpoint, streaming, batching, TLS, authentication, HTTP keep-alive guarantee, concurrent calls, chunked request support, Unicode JSON escape decoding or full JSON support. Requests must have Content-Length, total HTTP message under 4096 bytes. Close the client after each response. If a client disconnects mid-request or sends malformed framing, use `restreset` on COM1 or restart QEMU. Do not expose the port to a public network. Model inputs must be trusted.

## Official weights (experimental, unverified)
Use existing host-only `tools/pack.py` to convert supported Qwen3 safetensors to AQW, and `tools/ram_payload.py` to wrap the AQW file. Run with `--payload path/to/model.ram --memory 1024` if weights and workspace fit under the current 1 GiB mapping. No Qwen tokenizer or chat template is present; caller supplies token IDs. Official Qwen3-0.6B inference has NOT been validated. See README for converter prerequisites and constraints. Do not treat this as a production-ready service.

## Verification
`make all qwen-test rest-test` builds guest and runs reference tests plus eleven real TCP HTTP requests using native compiled guest instructions with simulated UART and E820 (no firmware boot). `python3 tools/vm_test.py` performs full QEMU boot and API test when QEMU is installed. Full QEMU boot and actual QEMU TCP-to-UART wiring remain unverified in the current environment. GitHub Actions workflow in this package can run the full test after push to a repository. `build/rest-test-report.txt` and `build/qemu-rest-attempt.txt` record actual output.
