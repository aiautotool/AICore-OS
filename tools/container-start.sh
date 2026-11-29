#!/bin/sh
set -eu
# Native guest TCP over QEMU user-mode network. Docker publishes host loopback.
exec python tools/auto_serve.py --accel "${AICORE_ACCEL:-tcg}" --cores "${AICORE_CORES:-1}" --port 8080 --bind 0.0.0.0
