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
