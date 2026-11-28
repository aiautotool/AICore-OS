#!/usr/bin/env python3
"""Launch the native AArch64 guest on QEMU virt (no x86 guest or Docker)."""
import argparse, os, platform, shutil, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
ELF=ROOT/'build/arm64/aicore.elf'
MODEL_ADDR=0x42000000
RAM_GIB_CHOICES=(1,2,4,8,16,32,64)
GIB=1<<30

def command(elf, payload, accel, cores, port, console=False, serial_http=False, ram_gib=1, disk=None):
    qemu=os.environ.get('QEMU_ARM64') or shutil.which('qemu-system-aarch64')
    if not qemu: raise RuntimeError('Install qemu-system-aarch64 (macOS: brew install qemu)')
    if not 1<=cores<=8 or not 1<=port<=65535: raise ValueError('cores 1..8, port 1..65535')
    if type(ram_gib) is not int or ram_gib not in RAM_GIB_CHOICES: raise ValueError('RAM must be 1, 2, 4, 8, 16, 32 or 64 GiB')
    if accel=='hvf' and (sys.platform!='darwin' or platform.machine()!='arm64'): raise RuntimeError('HVF requires Apple Silicon and native ARM64 Python')
    if accel=='kvm' and (sys.platform!='linux' or platform.machine() not in ('aarch64','arm64') or not os.access('/dev/kvm',os.R_OK|os.W_OK)): raise RuntimeError('ARM64 KVM and accessible /dev/kvm required')
    if not elf.is_file(): raise RuntimeError('ARM kernel ELF missing; make -f Makefile.arm64 arm64')
    args=[qemu,'-machine','virt,secure=off,virtualization=off,gic-version=3','-accel',accel,'-cpu','max' if accel=='tcg' else 'host','-m',f'{ram_gib*1024}M','-smp',f'{cores},sockets=1,cores={cores},threads=1','-kernel',str(elf),'-display','none','-monitor','none','-no-reboot','-nic','none']
    if console: args+=['-serial','stdio']
    elif serial_http: args+=['-chardev',f'socket,id=api,host=127.0.0.1,port={port},server=on,wait=off','-serial','chardev:api']
    else: args+=['-serial','stdio','-global','virtio-mmio.force-legacy=false','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','virtio-net-device,netdev=n,mac=52:54:00:12:34:56']
    for addr,value in [(0x41000000,0x41494337),(0x41000004,0 if console else 1 if serial_http else 2),(0x41000008,cores),(0x4100000c,ram_gib)]: args+=['-device',f'loader,addr={addr:#x},data={value:#x},data-len=4']
    if disk is not None:
        disk=Path(disk).resolve()
        if payload is not None or not disk.is_file() or "," in str(disk): raise ValueError("Invalid model disk or simultaneous RAM payload")
        args += ["-global","virtio-mmio.force-legacy=false","-drive",f"file={disk},if=none,format=raw,id=modeldisk,readonly=on","-device","virtio-blk-device,drive=modeldisk"]
    if payload is not None:
        if not payload.is_file() or payload.stat().st_size>=GIB+ram_gib*GIB-MODEL_ADDR or ',' in str(payload): raise RuntimeError('missing or oversized payload, or comma in payload path')
        args+=['-device',f'loader,file={payload},addr={MODEL_ADDR:#x},force-raw=on']
    return args

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--accel',choices=['hvf','kvm','tcg'],default='hvf' if sys.platform=='darwin' and platform.machine()=='arm64' else 'tcg');p.add_argument('--cores',type=int,default=1);p.add_argument('--port',type=int,default=8080);p.add_argument('--ram-gib',type=int,choices=RAM_GIB_CHOICES,default=1);p.add_argument('--elf',type=Path,default=ELF);p.add_argument('--console',action='store_true');p.add_argument('--serial-http',action='store_true',help='legacy diagnostic transport');g=p.add_mutually_exclusive_group();g.add_argument('--payload',type=Path);g.add_argument('--disk',type=Path);g.add_argument('--official',action='store_true',help='download and provision pinned Qwen3 on host');a=p.parse_args()
    os.chdir(ROOT)
    if a.official:
        # Reuse the architecture-neutral pinned AQW/ATK1 packer, not the x86 launcher.
        from auto_vm_bench import REV,PAYLOAD,provision
        from storage_image import model_disk
        provision(REV);a.disk=model_disk(PAYLOAD)
    try: args=command(a.elf.resolve(),a.payload.resolve() if a.payload else None,a.accel,a.cores,a.port,a.console,a.serial_http,a.ram_gib,disk=a.disk)
    except (RuntimeError,ValueError) as e:p.error(str(e))
    print(f'AArch64 guest: {a.accel}, {a.cores} vCPU requested, {a.ram_gib} GiB; '+('PL011 console' if a.console else f'HTTP at http://127.0.0.1:{a.port} (loopback only)'),flush=True)
    raise SystemExit(subprocess.call(args))
if __name__=='__main__':main()
