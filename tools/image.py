from pathlib import Path
import sys
boot,kernel=map(lambda p:Path(p).read_bytes(),sys.argv[1:])
assert len(boot)==512 and boot[-2:]==b'\x55\xaa'
assert len(kernel)<=384*512, 'kernel too large for stage 1'
out=Path('build/aicore.img')
with out.open('wb') as f:
    f.write(boot); f.write(kernel); f.truncate(16*1024*1024)
print(f'{out}: 16 MiB; kernel {len(kernel)} bytes; valid boot signature')
