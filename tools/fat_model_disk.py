#!/usr/bin/env python3
"""Create a disposable GPT/FAT32 image with one root MODEL.RAM (short name)."""
import argparse, struct, uuid, zlib, shutil, os
from pathlib import Path

def make_image(payload, image):
    payload=Path(payload);image=Path(image)
    if payload.resolve()==image.resolve() or image.exists(): raise ValueError('Use a new image path; never overwrite a disk')
    n=payload.stat().st_size
    if not 48<=n<=0xffffffff: raise ValueError('FAT32 file size limit')
    spc=1 if n<32*1024*1024 else 64
    count=(n+spc*512-1)//(spc*512); clusters=max(65525,count+1)
    fat=(clusters+2+127)//128; total=32+fat+clusters*spc
    base=2048; last=base+total-1; disk_end=last+33
    entries=bytearray(128*128)
    entries[:16]=uuid.UUID('ebd0a0a2-b9e5-4433-87c0-68b6b72699c7').bytes_le;entries[16:32]=uuid.uuid4().bytes_le
    struct.pack_into('<QQ',entries,32,base,last);entries[56:66]='MODEL'.encode('utf-16le');diskid=uuid.uuid4().bytes_le
    def header(cur,other,table):
        h=bytearray(512);struct.pack_into('<8sIIIIQQQQ16sQIII',h,0,b'EFI PART',0x10000,92,0,0,cur,other,34,last,diskid,table,128,128,zlib.crc32(entries));struct.pack_into('<I',h,16,zlib.crc32(h[:92]));return h
    mbr=bytearray(512);mbr[450]=0xee;struct.pack_into('<II',mbr,454,1,min(disk_end,0xffffffff));mbr[510:]=b'\x55\xaa'
    b=bytearray(512);b[:3]=b'\xeb\x58\x90';b[3:11]=b'AICORE  ';struct.pack_into('<HBHBHHBHHHII',b,11,512,spc,32,1,0,0,0xf8,0,63,255,base,total);struct.pack_into('<IHHIHH',b,36,fat,0,0,2,1,6);b[64]=0x80;b[66]=0x29;b[71:82]=b'AICORE     ';b[82:90]=b'FAT32   ';b[510:]=b'\x55\xaa'
    fsinfo=bytearray(512);struct.pack_into('<I',fsinfo,0,0x41615252);struct.pack_into('<III',fsinfo,484,0x61417272,clusters-count-1,0xffffffff);struct.pack_into('<I',fsinfo,508,0xaa550000)
    ftab=bytearray(fat*512);struct.pack_into('<III',ftab,0,0x0ffffff8,0x0fffffff,0x0fffffff)
    for c in range(3,3+count):struct.pack_into('<I',ftab,c*4,c+1 if c<2+count else 0x0fffffff)
    root=bytearray(512);root[:11]=b'MODEL   RAM';root[11]=0x20;struct.pack_into('<H',root,26,3);struct.pack_into('<I',root,28,n)
    with image.open('xb') as f:
        f.truncate((disk_end+1)*512)
        def put(lba,data):f.seek(lba*512);f.write(data)
        put(0,mbr);put(1,header(1,disk_end,2));put(2,entries);put(disk_end-32,entries);put(disk_end,header(disk_end,1,disk_end-32));put(base,b);put(base+1,fsinfo);put(base+6,b);put(base+7,fsinfo);put(base+32,ftab);put(base+32+fat,root);f.seek((base+32+fat+spc)*512)
        with payload.open('rb') as src:shutil.copyfileobj(src,f)
    return image
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('payload');p.add_argument('image');a=p.parse_args();make_image(a.payload,a.image)
