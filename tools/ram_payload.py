"""Wrap an AQW model for QEMU generic loader at physical 16 MiB."""
from pathlib import Path
import struct,sys,shutil
src,dst=map(Path,sys.argv[1:3]);assert src.resolve()!=dst.resolve()
size=src.stat().st_size
with src.open('rb') as i,dst.open('wb') as o:
    assert i.read(4)==b'AQW1';i.seek(0)
    o.write(struct.pack('<QQ',0x314d415257514341,size));shutil.copyfileobj(i,o)
    if len(sys.argv)==4:
        o.write(b'\0' * (-o.tell()%4))
        with Path(sys.argv[3]).open('rb') as t:shutil.copyfileobj(t,o)
print(f'{dst}: {dst.stat().st_size} bytes; QEMU loader addr=0x1000000')
