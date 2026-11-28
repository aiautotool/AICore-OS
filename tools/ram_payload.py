"""Wrap an AQW model for QEMU generic loader at physical 16 MiB."""
from pathlib import Path
import struct,sys,shutil
src,dst=map(Path,sys.argv[1:]);assert src.resolve()!=dst.resolve()
size=src.stat().st_size
with src.open('rb') as i,dst.open('wb') as o:
    assert i.read(4)==b'AQW1';i.seek(0)
    o.write(struct.pack('<QQ',0x314d415257514341,size));shutil.copyfileobj(i,o)
print(f'{dst}: {size+16} bytes; QEMU loader addr=0x1000000')
