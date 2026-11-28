# AICore v0.10 native network preview

Baseline `v0.9-dev-control` (remote d7129eb843112b205538af94aa83d1a63a18357a). The new freestanding stack replaces the UART HTTP path in the normal VM launchers. No host HTTP parser, inference, or serial bridge in that path. QEMU user-mode networking forwards TCP packets to the guest NIC. It is VM NAT, not a claim of physical LAN support. Use only isolated testing; no auth, TLS, or production TCP security.

## Mac Apple Silicon

```
./aicore.sh ui
```

In Dev Control at http://127.0.0.1:8765 click Rebuild & Start (4 cores/HVF). Open OS WebUI at http://127.0.0.1:8080. Alternatively `./aicore.sh rebuild`, or `python tools/run_arm64.py --accel hvf --cores 4 --official` after building. The launcher attaches modern VirtIO-MMIO network device, requests a DHCP lease, and uses QEMU `hostfwd` to guest 10.0.2.15:8080. Guest boot logs go to serial console; HTTP does not. No macOS native hardware boot implied.

```
curl --max-time 20 http://127.0.0.1:8080/health
curl --max-time 20 http://127.0.0.1:8080/system/hardware
curl --max-time 20 'http://127.0.0.1:8080/system/dns?name=example.com'
curl -N --max-time 900 http://127.0.0.1:8080/v1/chat/completions -H 'Content-Type: application/json' -d '{"model":"qwen3:0.6b","messages":[{"role":"user","content":"AI là gì?"}],"max_tokens":128,"stream":true}'
```

Acceptance: `/health` has `transport:native-tcp`, `selftests:true`, `chat_ready:true`; `/system/hardware` has `nic_ready:true`, `ip:10.0.2.15`, `dhcp:true`, `lease_seconds`, `tcp_connections`, `tcp_retries`. DNS endpoint accepts a direct A answer only. A 503 is expected for unavailable DNS or CNAME-only answers. These are expected fields, not an observed HVF result. The DNS request can generate outbound packets to the configured DNS server. Legacy diagnostic `--serial-http` uses the old UART path instead of NIC. `--console` still selects the serial shell.

## x86

`python tools/auto_serve.py --accel kvm --cores 4` (or `tcg` for functional tests) now uses RTL8139 + guest TCP. Docker starts QEMU directly with NAT forwarding inside the container, published on host loopback; no socat. `docker compose up --build -d --force-recreate`; the healthcheck is disabled because the guest supports one socket at a time. `--bind 0.0.0.0` is only intended for the isolated Docker container; never expose it to an untrusted network. Host provisioner still prepares model payload. Existing BIOS serial acceptance tests retain diagnostic transport.

## Implementation scope

- `net/tcp.c`: bounded one-connection IPv4 HTTP listener on 8080; SYN/SYN-ACK/ACK, in-order input, duplicate ACK for out-of-order segments, checksum, sequence wrap, peer MSS/window, FIN, stop-and-wait send with bounded retransmission. No TCP client connect, full congestion control, out-of-order queue, window scaling, persist probes, robust TIME_WAIT, simultaneous clients, IPv6, fragments or TLS. Initial sequence numbers are predictable; no untrusted LAN. x86 timeouts use an approximate TSC rate, ARM architectural timer. Inference remains synchronous and single-session; no cancellation.
- `net/udp.c` / `net/config.c`: IPv4 UDP checksum/length, a single bound callback, outgoing datagrams and one-entry ARP next-hop resolution; DHCP DORA at boot, fixed QEMU fallback 10.0.2.15/24 with gateway .2 and DNS .3. No lease renewal, DHCP conflict detection, persistent configuration, or ARP expiry; don't use static fallback on an arbitrary LAN. DNS UDP direct A query with bounded parser and retries; no CNAME, TCP fallback, IPv6, DNSSEC, recursive resolver. DHCP and DNS are not authenticated.
- `drivers/network/rtl8139.c`: x86 RTL8139 PIO + DMA, ARM modern VirtIO-MMIO split ring with 8 RX buffers, one outstanding TX. ARM QEMU virt fixed MMIO slot discovery only (not physical PCIe or Apple NIC), no offloads, no IRQ-driven I/O. Existing NIC driver name retained for shared API compatibility.
- `services/http/rest.c`: same native HTTP parser, WebUI, JSON and SSE through a TCP writer. One request per connection, 4 KiB inbound cap. Diagnostic UART path retained. WebUI exposes actual transport/IP/DHCP/TCP counters.

## Test

```
make all qwen-test pmm-test vmm-test platform-test net-test rest-test chat-test
make -f Makefile.arm64 arm64
python3 tests/platform_vm_test.py
python3 tests/tcp_vm_test.py
python3 tests/arm64_vm_test.py --cores 1,2,4
```

Local `net-test` uses simulated Ethernet peer and clock to test handshake, duplicate/out-of-order/corrupt input, sequence wrap, retransmission, close, UDP, DHCP and direct DNS A. Local guest harness regression uses simulated UART, not a NIC. CI adds real x86 QEMU RTL8139 TCP WebUI + disk model + SSE without COM2, and changes ARM acceptance to actual VirtIO NIC + DHCP + TCP + SSE. Prior platform serial test now waits for boot marker before first request and ignores unrelated DHCP broadcast frames. This addresses a plausible cause of stale serial request bytes; CI must verify. No QEMU executable or Apple HVF in development container; real NIC/VM and HVF acceptance pending. No claim that all requested protocols are complete or that physical hardware boot works.
