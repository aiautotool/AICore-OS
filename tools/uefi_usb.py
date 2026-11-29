#!/usr/bin/env python3
"""Build a NEW GPT + FAT32 ESP USB image. Never open an existing disk for writing."""
import argparse, os, shutil, struct, uuid, zlib
from pathlib import Path

def build(efi, kernel, output, model=None, network=False):
    efi, kernel, output = map(Path, (efi, kernel, output))
    model = Path(model) if model else None
    for p in [efi, kernel] + ([model] if model else []):
        if not p.is_file() or not 0 < p.stat().st_size <= 0xffffffff:
            raise ValueError(f'Invalid FAT32 input: {p}')
    if model:
        with model.open('rb') as f:
            if f.read(4) != b'GGUF': raise ValueError('MODEL.GUF must be GGUF')
    if output.exists() or output.is_symlink(): raise ValueError('Use a new regular image path; never overwrite a disk')
    spc = 8 if model and model.stat().st_size > 32*1024*1024 else 1
    cluster_bytes = spc*512
    files = [(b'BOOTX64 EFI',efi),(b'KERNEL  ELF',kernel)] + ([(b'MODEL   GUF',model)] if model else [])
    sizes = [p.stat().st_size for _,p in files]
    count = [max(1,(n+cluster_bytes-1)//cluster_bytes) for n in sizes]
    starts=[]; cursor=5
    for n in count: starts.append(cursor);cursor+=n
    clusters=max(65525,cursor-2+1024);fat=(clusters+2+127)//128
    base=2048;total=32+2*fat+clusters*spc;last=base+total-1;end=last+33
    entries=bytearray(128*128);entries[:16]=uuid.UUID('c12a7328-f81f-11d2-ba4b-00a0c93ec93b').bytes_le;entries[16:32]=uuid.uuid4().bytes_le
    struct.pack_into('<QQ',entries,32,base,last);entries[56:68]='AICORE'.encode('utf-16le');diskid=uuid.uuid4().bytes_le
    def header(cur,other,table):
        h=bytearray(512);struct.pack_into('<8sIIIIQQQQ16sQIII',h,0,b'EFI PART',0x10000,92,0,0,cur,other,34,last,diskid,table,128,128,zlib.crc32(entries));struct.pack_into('<I',h,16,zlib.crc32(h[:92]));return h
    mbr=bytearray(512);mbr[450]=0xee;struct.pack_into('<II',mbr,454,1,min(end,0xffffffff));mbr[510:]=b'\x55\xaa'
    b=bytearray(512);b[:3]=b'\xeb\x58\x90';b[3:11]=b'AICORE  ';struct.pack_into('<HBHBHHBHHHII',b,11,512,spc,32,2,0,0,0xf8,0,63,255,base,total);struct.pack_into('<IHHIHH',b,36,fat,0,0,2,1,6);b[64]=0x80;b[66]=0x29;struct.pack_into('<I',b,67,0xa1c0beef);b[71:82]=b'AICORE     ';b[82:90]=b'FAT32   ';b[510:]=b'\x55\xaa'
    fsinfo=bytearray(512);struct.pack_into('<I',fsinfo,0,0x41615252);struct.pack_into('<III',fsinfo,484,0x61417272,clusters-(cursor-2),cursor);struct.pack_into('<I',fsinfo,508,0xaa550000)
    ftab=bytearray(fat*512);struct.pack_into('<IIIII',ftab,0,0x0ffffff8,0x0fffffff,0x0fffffff,0x0fffffff,0x0fffffff)
    for start,n in zip(starts,count):
        for c in range(start,start+n):struct.pack_into('<I',ftab,c*4,c+1 if c+1<start+n else 0x0fffffff)
    def ent(name,c,n=0,attr=0x20):
        assert len(name)==11
        d=bytearray(32);d[:11]=name;d[11]=attr;struct.pack_into('<H',d,20,c>>16);struct.pack_into('<H',d,26,c&65535);struct.pack_into('<I',d,28,n);return d
    root=ent(b'EFI        ',3,attr=0x10)+ent(b'KERNEL  ELF',starts[1],sizes[1]);
    if model:root+=ent(b'MODEL   GUF',starts[2],sizes[2])
    if network:root+=ent(b'NET     ON ',0,0)
    dot=b'.          ';dd=b'..         '
    efi_dir=ent(dot,3,attr=0x10)+ent(dd,0,attr=0x10)+ent(b'BOOT       ',4,attr=0x10)
    boot_dir=ent(dot,4,attr=0x10)+ent(dd,3,attr=0x10)+ent(b'BOOTX64 EFI',starts[0],sizes[0])
    with output.open('xb') as f:
        f.truncate((end+1)*512)
        def put(lba,data):f.seek(lba*512);f.write(data)
        def loc(c):return base+32+2*fat+(c-2)*spc
        put(0,mbr);put(1,header(1,end,2));put(2,entries);put(end-32,entries);put(end,header(end,1,end-32));put(base,b);put(base+1,fsinfo);put(base+6,b);put(base+7,fsinfo);put(base+32,ftab);put(base+32+fat,ftab)
        for c,d in [(2,root),(3,efi_dir),(4,boot_dir)]:put(loc(c),d)
        for (_,p),c in zip(files,starts):
            f.seek(loc(c)*512)
            with p.open('rb') as src:shutil.copyfileobj(src,f,1024*1024)
    return output
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--efi',required=True);p.add_argument('--kernel',required=True);p.add_argument('--output',required=True);p.add_argument('--model');p.add_argument('--network',action='store_true',help='enable experimental unauthenticated RTL8139 LAN API; isolated network only');a=p.parse_args();print(build(a.efi,a.kernel,a.output,a.model,a.network))
