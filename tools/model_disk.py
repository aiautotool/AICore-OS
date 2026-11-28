#!/usr/bin/env python3
"""Make a separate read-only AICFS1 model disk from an existing AQW/ATK RAM payload."""
import argparse, struct, shutil
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('payload',type=Path);p.add_argument('image',type=Path);a=p.parse_args()
if a.payload.resolve()==a.image.resolve():p.error('input/output must differ')
n=a.payload.stat().st_size
with a.payload.open('rb') as src:
    h=src.read(16)
    if len(h)!=16 or h[:8]!=b'ACQWRAM1' or not 32<=struct.unpack_from('<Q',h,8)[0]<=n-16:p.error('invalid AQW RAM payload')
    src.seek(0)
    with a.image.open('wb') as out:
        out.write(struct.pack('<8sQ',b'AICFS1\0\0',n).ljust(512,b'\0'));shutil.copyfileobj(src,out);out.write(b'\0'*((-n)%512))
print(f'{a.image}: {n} payload bytes, read-only AICFS1')
