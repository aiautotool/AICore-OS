"""Start prebuilt AICore guest; only QEMU and Python on host are required."""
import argparse, os, shutil, subprocess
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--cores',type=int,default=1);p.add_argument('--port',type=int,default=8080);p.add_argument('--memory',type=int,default=64,help='guest MiB, at most 1024 currently');p.add_argument('--payload',type=Path,default=Path('build/fixture.ram'),help='AQW RAM wrapper, not raw GGUF');p.add_argument('--serial-http',action='store_true',help='legacy serial diagnostics');p.add_argument('--bind',choices=['127.0.0.1','0.0.0.0'],default='127.0.0.1');p.add_argument('--tiny-only',action='store_true');p.add_argument('--kvm',action='store_true',help='use host CPU and KVM instead of TCG');a=p.parse_args()
if not 1<=a.cores<=32:p.error('cores must be 1..32')
if not 1<=a.port<=65535 or not 64<=a.memory<=1024:p.error('port 1..65535 and memory 64..1024 MiB required')
qemu=os.environ.get('QEMU') or shutil.which('qemu-system-x86_64') or shutil.which('qemu-system-x86_64.exe')
if not qemu:p.error('QEMU not installed; install QEMU on host or set QEMU executable path')
cmd=[qemu,'-machine','pc','-accel','kvm' if a.kvm else 'tcg','-cpu','host' if a.kvm else 'max','-m',f'{a.memory}M','-smp',f'{a.cores},sockets=1,cores={a.cores},threads=1','-drive','file=build/aicore.img,format=raw,if=ide,snapshot=on','-display','none','-serial','stdio','-monitor','none','-no-reboot','-nic','none']
if a.serial_http:cmd+=['-chardev',f'socket,id=api,host=127.0.0.1,port={a.port},server=on,wait=off','-serial','chardev:api']
else:cmd+=['-serial','null','-netdev',f'user,id=n,hostfwd=tcp:{a.bind}:{a.port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56']
if not a.tiny_only:
    if not a.payload.is_file():p.error('payload missing')
    if a.payload.stat().st_size+16*1024*1024>=a.memory*1024*1024:p.error('payload cannot fit in selected RAM')
    if ',' in str(a.payload):p.error('payload path cannot contain a comma')
    cmd+=['-device',f'loader,file={a.payload},addr=0x1000000,force-raw=on']
print(f'Guest HTTP via {"COM2 diagnostic" if a.serial_http else "native TCP/RTL8139"} at http://127.0.0.1:{a.port}; local testing only.',flush=True)
raise SystemExit(subprocess.call(cmd))
