#!/usr/bin/env python3
"""Create a new dedicated AICore text workspace image; never overwrite a disk."""
import argparse,struct,zlib
from pathlib import Path
def build(path):
    path=Path(path)
    body=bytes(8*2048);generation=struct.pack('<Q',1)
    header=b'ACBANK1\0'+generation+struct.pack('<I',zlib.crc32(generation+body))
    with path.open('xb') as f:
        f.truncate(128*512)
        f.seek(0);f.write(b'ACWORK1\0')
        f.seek(512);f.write(header)
    return path
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('output');print(build(p.parse_args().output))
