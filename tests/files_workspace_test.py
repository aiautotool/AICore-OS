#!/usr/bin/env python3
"""Real QEMU IDE document disk, local file browsing, no network."""
import os, shutil, socket, struct, subprocess, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from uefi_usb import build
from fat_model_disk import make_image
def document_disk(path,tmp):
    seed=tmp/'seed';seed.write_bytes(bytes(1536));make_image(seed,path)
    with path.open('r+b') as f:
        def get(lba):f.seek(lba*512);return bytearray(f.read(512))
        def put(lba,b):f.seek(lba*512);f.write(b)
        base=2048;b=get(base);fat=base+struct.unpack_from('<H',b,14)[0];root=fat+struct.unpack_from('<I',b,36)[0]
        def entry(name,c,n=0,attr=32):
            x=bytearray(32);x[:11]=name;x[11]=attr;struct.pack_into('<H',x,26,c);struct.pack_into('<I',x,28,n);return x
        def lfn(name,alias):
            units=list(struct.unpack('<'+'H'*(len(name.encode('utf-16le'))//2),name.encode('utf-16le')))
            units.append(0)
            while len(units)%13:units.append(0xffff)
            checksum=0
            for c in alias:checksum=(((checksum&1)<<7)+(checksum>>1)+c)&255
            out=bytearray();offsets=(1,3,5,7,9,14,16,18,20,22,24,28,30)
            for order in range(len(units)//13,0,-1):
                x=bytearray(32);x[0]=order|(0x40 if order==len(units)//13 else 0);x[11]=15;x[13]=checksum
                for off,c in zip(offsets,units[(order-1)*13:order*13]):struct.pack_into('<H',x,off,c)
                out+=x
            return out
        table=get(fat)
        for c in (6,7):struct.pack_into('<I',table,c*4,0x0fffffff)
        for c in range(8,13):struct.pack_into('<I',table,c*4,c+1 if c<12 else 0x0fffffff)
        put(fat,table)
        put(root,entry(b'DOCS       ',6,attr=16)+bytes(480))
        put(root+4,entry(b'NOTES      ',7,attr=16)+bytes(480))
        prefix=b'First line of the local document\nSecond line is different\n'
        content=prefix+b'A'*(2047-len(prefix))+'ếtail'.encode('utf-8')
        alias=b'KEHOAC~1TXT';records=lfn('Kế hoạch tháng.txt',alias)+entry(alias,8,len(content))
        put(root+5,records+bytes(512-len(records)))
        padded=content+bytes(2560-len(content))
        for i in range(5):put(root+6+i,padded[512*i:512*(i+1)])
qemu=shutil.which('qemu-system-x86_64');assert qemu
pairs=[('/usr/share/OVMF/OVMF_CODE_4M.fd','/usr/share/OVMF/OVMF_VARS_4M.fd'),('/usr/share/OVMF/OVMF_CODE.fd','/usr/share/OVMF/OVMF_VARS.fd')]
code,vars=next((c,v) for c,v in pairs if Path(c).is_file() and Path(v).is_file())
with tempfile.TemporaryDirectory() as td:
    d=Path(td);usb=d/'usb.img';disk=d/'docs.img';nv=d/'vars.fd';shutil.copyfile(vars,nv)
    build('build/uefi/BOOTX64.EFI','build/uefi/kernel.elf',usb);document_disk(disk,d)
    log=ROOT/'build/uefi-files-workspace.log'
    cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m','256M','-smp','1',
         '-drive',f'if=pflash,format=raw,readonly=on,file={code}','-drive',f'if=pflash,format=raw,file={nv}',
         '-device','qemu-xhci,id=xhci','-drive',f'if=none,id=usb,format=raw,file={usb},snapshot=on',
         '-device','usb-storage,drive=usb,bus=xhci.0,bootindex=1',
         '-drive',f'if=ide,index=1,format=raw,file={disk},snapshot=on',
         '-nic','none','-display','none','-serial','stdio','-monitor',f'unix:{d/"mon"},server=on,wait=off','-no-reboot']
    with log.open('wb') as out:
        proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=out,stderr=subprocess.STDOUT)
        try:
            deadline=time.monotonic()+120
            while 'UEFI kernel handoff and selftests: PASS' not in log.read_text(errors='replace'):
                if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('workspace boot timeout')
                time.sleep(.2)
            with socket.socket(socket.AF_UNIX) as mon:
                mon.settimeout(10);mon.connect(str(d/'mon'));time.sleep(.2);mon.recv(4096)
                def hmp(c):
                    mon.sendall((c+'\n').encode());time.sleep(.5);return mon.recv(65536)
                def shot(name):
                    p=ROOT/f'build/uefi-gui-workspace-{name}.ppm';hmp('screendump '+str(p));magic,dims,maxval,data=p.read_bytes().split(b'\n',3)
                    w,h=map(int,dims.split());assert magic==b'P6' and maxval==b'255' and len(data)==w*h*3
                    # Exclude clock, sidebars and pointer; compare application interior.
                    left=(225 if w>=800 else 135)+12;right=235 if w>1050 else 0;area=w-left-right-24
                    return b''.join(data[(y*w+left+32)*3:(y*w+left+area-32)*3] for y in range(150,h-100))
                time.sleep(3);hmp('sendkey f');time.sleep(1);hmp('sendkey d');time.sleep(1)
                root=shot('root');hmp('sendkey ret');time.sleep(1);nested=shot('nested')
                hmp('sendkey ret');time.sleep(1);preview=shot('preview')
                assert root!=nested and nested!=preview,'directory or preview did not open'
                hmp('sendkey n');time.sleep(1);second=shot('page2');assert second!=preview,'next page did not open'
                hmp('sendkey p');time.sleep(1);assert shot('page1-return')==preview,'previous page did not restore'
                hmp('sendkey down');time.sleep(1);assert shot('scroll')!=preview,'document did not scroll'
                hmp('sendkey backspace');time.sleep(1);back=shot('back')
                # Compare central panel; status clock is outside this region.
                assert back==nested,'preview did not restore nested directory'
                hmp('sendkey backspace');time.sleep(1);parent=shot('parent')
                assert parent==root,'parent navigation did not restore root directory'
                print('PASS live workspace navigation and preview framebuffer transitions')
        finally:
            proc.terminate()
            try:proc.wait(timeout=10)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
