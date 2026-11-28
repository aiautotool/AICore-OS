#!/bin/sh
set -eu
# The guest only listens on loopback. Docker publishes the proxy on host loopback.
socat TCP-LISTEN:8080,bind=0.0.0.0,reuseaddr,fork TCP:127.0.0.1:8081 &
proxy=$!
trap 'kill "$proxy" 2>/dev/null || true' EXIT INT TERM
exec 3<&0
python tools/auto_serve.py --accel "${AICORE_ACCEL:-tcg}" --cores "${AICORE_CORES:-1}" --port 8081 <&3 &
guest=$!
trap 'kill "$guest" "$proxy" 2>/dev/null || true; wait "$guest" 2>/dev/null || true' INT TERM
wait "$guest"
