"""Actual x86 QEMU test: model disk (no RAM loader), RTL8139 ARP/ICMP via Ethernet socket."""
import socket,struct,subprocess,time,http.client,json,sys,os,shutil
from pathlib import Path
os.chdir(Path(__file__).resolve().parents[1]);qemu=os.environ.get('QEMU') or shutil.which('qemu-system-x86_64')
if not qemu: raise SystemExit('BLOCKED: qemu-system-x86_64 missing')
def freeport():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
api,eth=freeport(),freeport()
while eth==api:eth=freeport()
subprocess.run([sys.executable,'tools/model_disk.py','build/chat-fixture.ram','build/model.aicfs'],check=True)
cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m','64M','-smp','1','-drive','file=build/aicore.img,format=raw,if=ide,index=0,snapshot=on','-drive','file=build/model.aicfs,format=raw,if=ide,index=1,snapshot=on','-display','none','-serial','file:build/platform-vm.log','-chardev',f'socket,id=api,host=127.0.0.1,port={api},server=on,wait=off','-serial','chardev:api','-monitor','none','-no-reboot','-netdev',f'socket,id=n,listen=127.0.0.1:{eth}','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56']
Path("build/platform-vm.log").write_text("")
p=subprocess.Popen(cmd,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
def request(path,body=None):
    c=http.client.HTTPConnection('127.0.0.1',api,timeout=4)
    try:
        c.request('POST' if body else 'GET',path,body=json.dumps(body) if body else None,headers={'Content-Type':'application/json'});r=c.getresponse();d=json.loads(r.read());assert r.status==200,d;return d
    finally:c.close()
def recvn(s,n):
    b=bytearray()
    while len(b)<n:
        d=s.recv(n-len(b))
        if not d:raise RuntimeError('Ethernet socket closed')
        b.extend(d)
    return bytes(b)
def exchange(s,frame):
    frame=frame.ljust(60,b'\0');s.sendall(struct.pack('!I',len(frame))+frame)
    for _ in range(16):
        n=struct.unpack('!I',recvn(s,4))[0];assert 14<=n<=2048;r=recvn(s,n)
        if r[:6]==frame[6:12]:return r
    raise RuntimeError('no matching Ethernet reply')
def checksum(b):
    if len(b)%2:b+=b'\0'
    s=sum(struct.unpack('!%dH'%(len(b)//2),b))
    while s>>16:s=(s&65535)+(s>>16)
    return ~s&65535
try:
    deadline=time.monotonic()+40
    while True:
        try:s=socket.create_connection(('127.0.0.1',eth),1);break
        except OSError:
            if time.monotonic()>deadline:raise
            time.sleep(.2)
    with s:
        s.settimeout(8)
        while 'REST: COM2 HTTP ready' not in Path('build/platform-vm.log').read_text(errors='replace'):
            if time.monotonic()>deadline:raise RuntimeError('guest boot timeout')
            time.sleep(.1)
        h=request('/health')
        assert h['qwen_loaded'] and h['chat_ready'] and h['selftests'],h
        hw=request('/system/hardware');assert hw['disk_model'] and hw['nic_ready'] and hw['interrupt_ready'],hw
        result=request('/v1/chat/completions',{'model':'qwen3:0.6b','messages':[{'role':'user','content':'AI là gì?'}],'max_tokens':4});assert result['choices'][0]['message']['content']=='AAAA',result
        print('PASS model and tokenizer read from second IDE disk (no RAM loader)')
        mac=bytes.fromhex('525400123456');peer=bytes.fromhex('020000000001');ip=bytes([10,0,2,15]);src=bytes([10,0,2,2])
        frame=b'\xff'*6+peer+b'\x08\x06'+struct.pack('!HHBBH',1,0x800,6,4,1)+peer+src+b'\0'*6+ip
        r=exchange(s,frame);assert r[:6]==peer and r[6:12]==mac and r[20:22]==b'\0\x02' and r[28:32]==ip and r[38:42]==src,r.hex()
        icmp=struct.pack('!BBHHH',8,0,0,1,2)+b'aicore';icmp=icmp[:2]+struct.pack('!H',checksum(icmp))+icmp[4:]
        iph=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(icmp),123,0,64,1,0,src,ip);iph=iph[:10]+struct.pack('!H',checksum(iph))+iph[12:]
        r=exchange(s,mac+peer+b'\x08\x00'+iph+icmp);assert r[:6]==peer and r[34]==0 and r[26:30]==ip and r[30:34]==src and checksum(r[14:34])==0 and checksum(r[34:34+len(icmp)])==0,r.hex()
        hw=request('/system/hardware');assert hw['nic_rx']>=2 and hw['nic_tx']>=2,hw
        print('PASS RTL8139 Ethernet ARP/ICMP via real virtual NIC; API remains serial')
finally:
    p.terminate()
    try:p.wait(timeout=3)
    except subprocess.TimeoutExpired:p.kill();p.wait()
    print(Path('build/platform-vm.log').read_text(errors='replace') if Path('build/platform-vm.log').exists() else '')
    print(p.stderr.read().decode(errors='replace'))
