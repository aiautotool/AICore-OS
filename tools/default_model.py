#!/usr/bin/env python3
"""Provision the pinned default Qwen3 GGUF on the build host."""
import hashlib
import os
from pathlib import Path
import tempfile
import urllib.request

REVISION = '60b85c0e3d8fe0f6474f406922a26d12aca4550d'
NAME = 'Qwen_Qwen3-0.6B-Q4_K_M.gguf'
SIZE = 484220320
SHA256 = '9acfc1e001311f34b4252001b626f2e466d592a42065f66571bff3790d4e1b14'
URL = f'https://huggingface.co/bartowski/Qwen_Qwen3-0.6B-GGUF/resolve/{REVISION}/{NAME}'
DEST = Path('models') / NAME


def valid(path):
    if not path.is_file() or path.stat().st_size != SIZE:
        return False
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest() == SHA256


def main():
    DEST.parent.mkdir(parents=True, exist_ok=True)
    if DEST.exists() or DEST.is_symlink():
        if not valid(DEST):
            raise SystemExit(f'{DEST} is not the verified default model; move it aside and retry')
        print(f'Verified {DEST}')
        return
    print(f'Downloading {NAME} ({SIZE} bytes)...', flush=True)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=DEST.parent, prefix='.qwen3-', delete=False) as output:
            temp = Path(output.name)
            with urllib.request.urlopen(URL, timeout=120) as source:
                while block := source.read(1024 * 1024):
                    output.write(block)
        if not valid(temp):
            raise SystemExit('Downloaded model failed size/SHA-256 verification')
        # Do not replace an existing file, including one created during download.
        os.link(temp, DEST)
        print(f'Verified {DEST}')
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)


if __name__ == '__main__':
    main()
