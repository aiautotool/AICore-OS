# macOS ARM64 development control

Run in a native Apple Silicon Terminal (not Rosetta). This is a host-only convenience tool; AICore's guest remains freestanding. It uses the existing ARM64 QEMU/HVF launcher contract, model provisioner and embedded WebUI. No Docker is required. Stop an earlier manually launched VM yourself if it owns port 8080; this controller will never kill it.

```sh
./aicore.sh setup                     # once: Homebrew packages, Python venv
./aicore.sh rebuild                   # fresh ARM64 build, start or replace managed VM
./aicore.sh open                      # open embedded WebUI in browser
./aicore.sh status                    # QMP status, no guest serial traffic
./aicore.sh health                    # manually check guest /health when idle
./aicore.sh logs                      # tail host QEMU output (Ctrl-C only stops tail)
./aicore.sh stop                      # QMP quit managed VM
./aicore.sh start                     # reuse current ELF and verified model cache
./aicore.sh restart --cores 4 --port 8080
./aicore.sh build                     # compile only; do not restart
```

Default HVF, 4 vCPUs, port 8080, 1 GiB guest RAM. Start/restart/rebuild accept `--cores 1..8`, `--port PORT`, `--accel hvf|tcg`, `--payload PATH` (prepacked payload rather than official model provisioner). Restart/rebuild retain a running instance's settings unless overridden. After stop, a new start defaults to 4 cores/8080/HVF/official unless options are supplied. No automatic TCG fallback. `rebuild` compiles in a staging directory and atomically replaces the ELF only after a successful compile; it prepares the model before stopping the previous VM. It does not run `make clean` or erase `build/qwen3.ram`, the cache manifest or `models/`. If new VM startup fails after the old one stops, review logs and switch back to a stable branch, then rebuild; there is no automatic VM rollback. Active inference is interrupted by stop/restart/rebuild. Use only when idle.

The controller starts QEMU directly in a detached session, keeps process metadata/logs under `.aicore-mac/` (ignored by Git), and identifies the VM via a private Unix QMP socket and random VM name. It uses QMP quit, not killall or arbitrary PID signals. Conflicting port, lock, identity mismatch or inaccessible live QMP cause a safe error. It will not manage existing unmanaged VMs. QMP running only proves the hypervisor is running, not that the guest or model is ready. `health` checks readiness on demand; do not run while the browser is sending requests because HTTP still uses one PL011 serial channel. Logs contain host QEMU diagnostics; ARM HTTP mode suppresses guest console logs. There is no native LAN/TLS/authentication; use loopback only.

Test: `bash -n aicore.sh; python3 tests/mac_control_test.py`. The tests use a mock QMP peer on Linux, not QEMU or Apple HVF. Actual Mac execution remains to be verified.

## Browser Dev Control

```sh
./aicore.sh ui               # opens http://127.0.0.1:8765/ on macOS
./aicore.sh ui --port 8766    # optional alternate host control port
```

Keep the control terminal open. Use Setup (first install), Build, Start, Rebuild & Start, Restart, Stop, Status, or Health directly in the browser, with core count, guest port and HVF/TCG selectors. Action output and QEMU log tails refresh while an action runs. Use **Mở OS WebUI** to switch to the actual kernel dashboard. Only one action runs per controller, and the existing shell controller also locks VM lifecycle actions across invocations. State metadata is not a verified liveness check: use Status for QMP confirmation, Health for guest readiness (only when not chatting). Rebuild retains model cache and does not stop an existing VM on compile failure; no automatic rollback after startup failure. The UI uses the official model provisioner by default; custom `--payload` configurations remain available via CLI (restart/rebuild retain existing configured payload).

This is a separate, local development web server implemented with Python's standard library, **not** part of the guest OS. It must be alive before the guest can be built or started and stays available after the guest stops. Guest WebUI remains native at port 8080 (or configured guest port). No OS kernel changes and no host inference. The control server binds only 127.0.0.1; it checks Host, Origin and a random control token, rejects arbitrary commands/arguments, and has no CORS. It is not designed to be exposed via a proxy or network. Ctrl-C closes the controller without stopping the VM; an active action may finish before the controller process exits. The UI polls only host state/logs, not the guest serial channel. `python3 tests/dev_control_test.py` tests real HTTP requests with a mock runner; actual HVF execution and browser rendering on Mac require local acceptance.

## Development update channel

Switch once with `git fetch origin && git switch dev-latest`. Use **Update & Rebuild** (or `./aicore.sh update-rebuild`) to fetch `origin/dev-latest`, fast-forward only, then launch a fresh rebuild process using the new source. Dirty working trees, local-only commits, diverged branches and fetch failures abort before build or VM stop. No automatic stash/reset or branch selection by date. **Rebuild & Start (local)** compiles local edits without fetching. `dev-latest` is a development channel, not a production release or a guarantee that CI has passed. It must be advanced explicitly when publishing future versions. The source indicator shows local HEAD and the last fetched channel SHA, not the running kernel version. Existing controller Python code remains loaded until you restart `./aicore.sh ui`; restart it after controller updates. No automatic rollback if the new VM fails to boot.

## Optional public AI API (development only)

Install and authenticate ngrok once using its official instructions (do not commit or share the ngrok authtoken):

```sh
brew install ngrok
ngrok config add-authtoken YOUR_NGROK_AUTHTOKEN
```

Restart `./aicore.sh ui` after updating Dev Control. Start the guest and click **Publish API**, or opt into **Publish sau Start / Rebuild thành công**. A host-only gateway binds a random loopback port and ngrok forwards HTTPS to it, never directly to guest HTTP or Dev Control. The assigned ngrok development domain may be reused between sessions; each publish generates a new random bearer API key. Copy Base URL and API Key from Dev Control. The key is kept in memory, not Git or action logs. Only GET /v1/models and POST /v1/chat/completions are exposed; no admin, WebUI, DNS, or other endpoints. One public request at a time (429 when busy); do not use local guest UI or health while public requests run. The gateway checks managed VM identity via QMP and requires native TCP and model readiness before publishing. It forwards JSON and SSE incrementally. Stop Public API, Stop/Restart/Rebuild or closing Dev Control closes the tunnel; rebuild republish requires explicit opt-in. A failed update/build leaves the VM running but closes the old tunnel. External CLI stop invalidates the pinned QMP identity; close the tunnel explicitly in Dev Control. ngrok handles public TLS; guest remains HTTP. Local inspection disabled; the provider can still process traffic. No public service is enabled by default. Not production-grade access control or a DoS-resistant gateway. Real ngrok/SSE delivery and Mac HVF require local acceptance. Free quotas apply.

```sh
curl -N "$BASE_URL/chat/completions" -H "Authorization: Bearer $AICORE_API_KEY" -H 'Content-Type: application/json' -d '{"model":"qwen3:0.6b","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":64,"stream":true}'
```

## Dynamic RAM (v0.11 preview)

Choose RAM (GiB) in Dev Control or `./aicore.sh rebuild --ram-gib 4`. Options: 1, 2, 4, 8, 16, 32, 64. See [RUN-MEMORY.md](RUN-MEMORY.md) for actual memory-map and high-page acceptance limits. Restart the host Dev Control after updating.

## Persistent model disk (storage preview)

See [RUN-STORAGE.md](RUN-STORAGE.md). The storage branch changes the default Mac launch from RAM injection to read-only VirtIO Block and reuses the generated AICFS image. Initial host provisioning is still required.

## Experimental GGUF model

Use `./aicore.sh rebuild --ram-gib 4 --payload /absolute/path/model.gguf` for native GGUF token-ID inference. See [RUN-GGUF.md](RUN-GGUF.md). This is not GGUF text chat yet.
