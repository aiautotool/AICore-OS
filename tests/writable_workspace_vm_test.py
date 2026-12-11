#!/usr/bin/env python3
"""Exercise real guest ATA writes and reopen a dedicated workspace disk."""
import shutil,socket,struct,subprocess,sys,tempfile,time,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
from uefi_usb import build
from workspace_disk import build as make_workspace
qemu=shutil.which('qemu-system-x86_64');assert qemu
pairs=[('/usr/share/OVMF/OVMF_CODE_4M.fd','/usr/share/OVMF/OVMF_VARS_4M.fd'),('/usr/share/OVMF/OVMF_CODE.fd','/usr/share/OVMF/OVMF_VARS.fd')]
code,vars=next((c,v) for c,v in pairs if Path(c).is_file() and Path(v).is_file())
def records(disk):
    data=disk.read_bytes();assert data[:8]==b'ACWORK1\0';valid=[]
    for sector in (1,34):
        h=data[sector*512:(sector+1)*512];body=data[(sector+1)*512:(sector+33)*512]
        if h[:8]==b'ACBANK1\0' and zlib.crc32(h[8:16]+body)==struct.unpack_from('<I',h,16)[0]:
            valid.append((struct.unpack_from('<Q',h,8)[0],body))
    generation,body=max(valid)
    items=[]
    for i in range(8):
        r=body[2048*i:2048*(i+1)];state,n=struct.unpack_from('<II',r)
        if state:items.append((state,r[8:72].split(b'\0')[0],r[72:72+n]))
    return generation,items
with tempfile.TemporaryDirectory() as td:
    d=Path(td);usb=d/'usb.img';disk=d/'workspace.img';nv=d/'vars.fd'
    build(ROOT/'build/uefi/BOOTX64.EFI',ROOT/'build/uefi/kernel.elf',usb);make_workspace(disk)
    def boot(run,keys):
        shutil.copyfile(vars,nv);monpath=d/'mon'
        monpath.unlink(missing_ok=True)
        log=ROOT/f'build/uefi-writable-{run}.log'
        cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m','256M','-smp','1',
             '-drive',f'if=pflash,format=raw,readonly=on,file={code}','-drive',f'if=pflash,format=raw,file={nv}',
             '-device','qemu-xhci,id=xhci','-drive',f'if=none,id=usb,format=raw,file={usb},snapshot=on','-device','usb-storage,drive=usb,bus=xhci.0,bootindex=1',
             '-drive',f'if=ide,index=1,format=raw,file={disk},cache=writethrough',
             '-nic','none','-display','none','-serial','stdio','-monitor',f'unix:{monpath},server=on,wait=off','-no-reboot']
        with log.open('wb') as out:
            proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=out,stderr=subprocess.STDOUT)
            try:
                deadline=time.monotonic()+120
                while 'UEFI kernel handoff and selftests: PASS' not in log.read_text(errors='replace'):
                    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('workspace boot timeout')
                    time.sleep(.2)
                with socket.socket(socket.AF_UNIX) as mon:
                    mon.settimeout(10);mon.connect(str(monpath));time.sleep(.2);mon.recv(4096)
                    def hmp(c):
                        mon.sendall((c+'\n').encode());time.sleep(.35);return mon.recv(65536)
                    time.sleep(3)
                    for index,key in enumerate(('f','w',*keys)):
                        hmp('sendkey '+key+' 100')
                        # HMP acknowledges scheduling, not guest consumption. Allow
                        # key release and a full software framebuffer redraw before
                        # the next event (especially consecutive identical keys).
                        time.sleep(.65)
                        if key in ('ctrl-s','ret') or key=='t':
                            time.sleep(1)
                            if run=='reopen':
                                checkpoint=ROOT/f'build/uefi-gui-writable-{run}-{index:02d}.ppm'
                                hmp('screendump '+str(checkpoint))
                                print(f'workspace checkpoint {index}: {key}: {records(disk)!r}',flush=True)
                                expected={10:3,19:4,25:5,27:6,30:7}.get(index)
                                if expected is not None:
                                    assert records(disk)[0]==expected, (index,key,records(disk))
                    p=ROOT/f'build/uefi-gui-writable-{run}.ppm';hmp('screendump '+str(p));assert p.is_file()
            finally:
                proc.terminate()
                try:proc.wait(timeout=10)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
    boot('create',('n','p','l','a','n','tab','h','e','l','l','o','ctrl-s'))
    assert records(disk)==(2,[(1,b'plan',b'hello')]),records(disk)
    boot('reopen',('ret','tab','spc','w','o','r','l','d','ctrl-s','r','backspace','backspace','backspace','backspace','d','a','y','ctrl-s','c','c','o','p','y','ctrl-s','d','ret','t','ret','ret'))
    gen,items=records(disk)
    assert gen==7 and items==[(1,b'day',b'hello world'),(1,b'copy',b'hello world')],(gen,items)
    print('PASS real QEMU persistent create/edit/rename/copy/trash/restore across reboot')
    boot('vietnamese',('n','ctrl-spc','k','e','e','s','spc','h','o','a','c','h','j','tab','t','i','e','e','n','g','s','spc','v','i','e','e','t','j','ctrl-s'))
    gen,items=records(disk)
    assert gen==8 and items[-1]==(1,'kế hoạch'.encode(),'tiếng việt'.encode()),(gen,items)
    boot('vietnamese-reopen',('down','down','ret'))
    assert records(disk)==(gen,items)
    print('PASS native Telex filename and document UTF-8 persisted across reboot')
