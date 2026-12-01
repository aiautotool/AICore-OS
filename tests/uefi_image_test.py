#!/usr/bin/env python3
"""Check GPT CRCs, redundant FAT, nested paths, bytes and PE/ELF handoff metadata."""
import struct, subprocess, sys, tempfile, zlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from uefi_usb import build
with tempfile.TemporaryDirectory() as td:
    efi=Path('build/uefi/BOOTX64.EFI');kernel=Path('build/uefi/kernel.elf');model=Path('build/qwen3-chat-fixture.gguf');out=Path(td)/'usb.img'
    build(efi,kernel,out,model,True)
    with out.open('rb') as f:
        def rd(lba,n=512):f.seek(lba*512);return f.read(n)
        assert rd(0)[510:]==b'\x55\xaa' and rd(0)[450]==0xee
        def gpt(lba):
            h=bytearray(rd(lba));assert h[:8]==b'EFI PART';n,c=struct.unpack_from('<II',h,12);h[16:20]=bytes(4);assert zlib.crc32(h[:n])==c
            table,count,size,crc=struct.unpack_from('<QIII',h,72);data=rd(table,count*size);assert zlib.crc32(data)==crc;return data
        entries=gpt(1);assert gpt(out.stat().st_size//512-1)==entries
        base=struct.unpack_from('<Q',entries,32)[0];b=rd(base);spc=b[13];reserved=struct.unpack_from('<H',b,14)[0];fat_n=struct.unpack_from('<I',b,36)[0];fat=rd(base+reserved,fat_n*512);assert fat==rd(base+reserved+fat_n,fat_n*512)
        first=base+reserved+2*fat_n
        def chain(c):
            seen=set();data=bytearray()
            while 2<=c<0xffffff8:
                assert c not in seen;seen.add(c);data.extend(rd(first+(c-2)*spc,spc*512));c=struct.unpack_from('<I',fat,c*4)[0]&0xfffffff
            return bytes(data)
        def entry(directory,name):
            for off in range(0,len(directory),32):
                d=directory[off:off+32]
                if d[0]==0:break
                if d[:11]==name:return (struct.unpack_from('<H',d,20)[0]<<16)|struct.unpack_from('<H',d,26)[0],struct.unpack_from('<I',d,28)[0]
            raise AssertionError(name)
        root=chain(2);ed=chain(entry(root,b'EFI        ')[0]);bd=chain(entry(ed,b'BOOT       ')[0]);
        for directory,name,path in [(bd,b'BOOTX64 EFI',efi),(root,b'KERNEL  ELF',kernel),(root,b'MODEL   GUF',model)]:
            c,n=entry(directory,name);assert chain(c)[:n]==path.read_bytes()
        assert entry(root,b'NET     ON ')==(0,0)
    pe=efi.read_bytes();off=struct.unpack_from('<I',pe,60)[0];assert pe[off:off+4]==b'PE\0\0';opt=off+24;assert struct.unpack_from('<H',pe,opt)[0]==0x20b and struct.unpack_from('<H',pe,opt+68)[0]==10;assert struct.unpack_from('<II',pe,opt+112+5*8)[1]>0
    el=kernel.read_bytes();assert el[:4]==b'\x7fELF' and struct.unpack_from('<Q',el,24)[0]==0x2000000
    try:build(efi,kernel,out)
    except ValueError:pass
    else:raise AssertionError('overwrote image')
print('PASS GPT primary/backup CRC, FAT copies, nested removable-media boot path, GGUF bytes, PE relocation/EFI subsystem, ELF entry, overwrite protection')

# Exercise the public Makefile target, not merely the Python builder.
with tempfile.TemporaryDirectory() as td:
    out=Path(td)/'default.img'
    subprocess.run(['make','usb-image',f'USB_IMAGE={out}'],check=True)
    with out.open('rb') as f:
        f.seek(2*512)
        base=struct.unpack_from('<Q',f.read(128),32)[0]
        f.seek(base*512)
        b=f.read(512)
        reserved=struct.unpack_from('<H',b,14)[0]
        fat_n=struct.unpack_from('<I',b,36)[0]
        f.seek((base+reserved+b[16]*fat_n)*512)
        root=f.read(b[13]*512)
        names=[]
        for off in range(0,len(root),32):
            d=root[off:off+32]
            if d[0]==0:break
            if d[0]!=0xe5:names.append(d[:11])
        assert set(names)=={b'EFI        ',b'KERNEL  ELF'},names
    print('PASS default make usb-image contains only EFI and kernel; no model or network opt-in')
