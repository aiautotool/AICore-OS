#!/bin/bash
# macOS development controller; not part of the guest OS.
set -euo pipefail
cd "$(dirname "$0")"
if [[ "${1:-help}" == setup ]]; then
  [[ $# == 1 ]] || { echo 'Usage: ./aicore.sh setup' >&2; exit 2; }
  [[ $(uname -s) == Darwin && $(uname -m) == arm64 ]] || { echo 'Run setup on native Apple Silicon macOS (not Rosetta).' >&2; exit 1; }
  command -v brew >/dev/null || { echo 'Install Homebrew first: https://brew.sh' >&2; exit 1; }
  brew install qemu llvm lld python@3.12
  "$(brew --prefix python@3.12)/bin/python3.12" -m venv .venv-arm
  .venv-arm/bin/python -m pip install torch 'transformers>=4.51,<5' numpy safetensors huggingface_hub
  echo 'Setup complete. Run ./aicore.sh rebuild'
  exit 0
fi
if [[ -x .venv-arm/bin/python ]]; then PY=.venv-arm/bin/python; else PY=python3; fi
if [[ "${1:-}" == ui ]]; then
  shift
  exec "$PY" tools/dev_control.py "$@"
fi
if [[ "${1:-}" == update-rebuild ]]; then
  shift
  exec "$PY" tools/update_control.py "$@"
fi
exec "$PY" tools/mac_control.py "$@"
