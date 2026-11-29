# Native management console (v0.9-webui)

One static, self-contained HTML/CSS/JS page, generated into a C header at build time and linked into kernel rodata. Both x86-64 and ARM64 native HTTP servers serve it at `/` and `/index.html`. No Node.js, browser engine, Python, filesystem, Nginx or other host OS service in the guest. Python is a build tool only; the user supplies a browser on a separate client.

## Run

Build with `make all` or `make -f Makefile.arm64 arm64`. Use the existing official-model launcher (`python tools/auto_serve.py` or `python tools/run_arm64.py --accel hvf --cores 4 --official`) or Docker setup. Open `http://127.0.0.1:8080/` when ready. Existing port options still work. For the x86 Docker setup see `RUN-NATIVE-CHAT.md`. For Mac ARM64 see `RUN-ARM64.md`.

- Overview: real architecture, backend, workers, model state, PMM/VMM memory, boot selftests.
- Models: actual `/v1/models` list (endpoint aliases, not a persistent model registry).
- Chat: Qwen3 single-turn, streaming SSE or JSON, output 64–512 tokens, client wall-clock duration and first visible text latency. JSON mode reports actual completion tokens. The kernel's 128 formatted input token limit still applies. No multi-turn history, cancellation or parallel chat.
- Hardware: reported firmware discovery, IRQ, disk source and NIC counters. Missing values are marked unavailable.
- Refresh manually (initial load also refreshes). Sequential fetches; no background polling, external assets, fake telemetry or CDN. Render model text with text nodes, not HTML. Hash-pinned inline script and style, same-origin fetch, no framing or form submission. No authentication/TLS/CSRF protection; do not expose to a public or untrusted network.

v0.10 preview: the normal ARM64 and x86 launchers now use guest TCP over VirtIO-MMIO/RTL8139. QEMU user-network host forwarding is only a VM network path; there is no serial HTTP bridge on this path. `--serial-http` is a diagnostic fallback. See RUN-NET.md for limitations and acceptance. Only one client/request at a time; avoid running another curl, tab, health polling, or UI during inference. The Docker healthcheck can compete with the UI: for testing use the direct VM launcher or run `docker compose -f compose.yaml -f compose.webui.yaml up --build -d --force-recreate` to disable the Docker healthcheck. Not a bare-metal LAN acceptance claim.

## Verify

`make all qwen-test pmm-test vmm-test platform-test rest-test chat-test` verifies x86 build and regressions. Chat harness checks the served HTML bytes, Content-Length, MIME and CSP. `python3 tests/webui_js_test.py` runs the actual UI script in Node (DOM test double) against the compiled guest and synthetic model. Node is a test dependency only. `python3 tests/webui_browser_test.py` optionally runs real Chromium via Playwright (set CHROMIUM to its executable); the development environment blocked local browser navigation by policy, so browser rendering/interaction is not yet verified. Actual x86/ARM QEMU CI tests also verify embedded HTML delivery. Real official model performance, physical boot and native networking remain pending. No browser or kernel-side GUI is included.
