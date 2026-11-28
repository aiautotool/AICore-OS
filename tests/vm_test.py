"""Real BIOS guest integration test; QEMU required, Windows/Linux compatible."""
import subprocess, shutil, os, time, queue, threading, sys, socket, http.client, json
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
cores=int(os.environ.get('AICORE_VM_CORES','2'))
qemu=os.environ.get('QEMU') or shutil.which('qemu-system-x86_64') or shutil.which('qemu-system-x86_64.exe')
if not qemu: raise SystemExit('BLOCKED: QEMU is not installed; set QEMU to executable path')
subprocess.run([sys.executable,'tools/ram_payload.py','build/fixture.aqw','build/fixture.ram'],check=True)
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m','64M','-smp',f'{cores},sockets=1,cores={cores},threads=1','-drive','file=build/aicore.img,format=raw,if=ide,snapshot=on','-device','loader,file=build/fixture.ram,addr=0x1000000,force-raw=on','-display','none','-serial','stdio','-chardev',f'socket,id=api,host=127.0.0.1,port={port},server=on,wait=off','-serial','chardev:api','-monitor','none','-no-reboot','-no-shutdown','-nic','none']
p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,bufsize=0)
chunks=queue.Queue();pending=b'';transcript=bytearray()
def read():
    while True:
        chunk=os.read(p.stdout.fileno(),4096)
        chunks.put(chunk)
        if not chunk:return
threading.Thread(target=read,daemon=True).start()
def wait(target,timeout=45):
    global pending
    target=target.encode();deadline=time.monotonic()+timeout
    while target not in pending:
        remaining=deadline-time.monotonic()
        if remaining<=0:raise RuntimeError('Timeout: '+str(target))
        try:chunk=chunks.get(timeout=remaining)
        except queue.Empty:raise RuntimeError('Timeout: '+str(target)) from None
        if not chunk:raise RuntimeError('QEMU exited')
        pending+=chunk;transcript.extend(chunk)
    i=pending.index(target)+len(target);pending=pending[i:]
def send(line):p.stdin.write((line+'\r').encode());p.stdin.flush()
try:
    wait('Reference logits: PASS');wait('Q8 selftest: PASS');wait('Qwen architecture fixture: PASS');wait(f'AI workers: {cores}');wait('AI worker matrix selftest: PASS');wait('PMM selftest: PASS');wait('VMM selftest: PASS');wait('Interrupt selftest: PASS');wait('ai> ')
    def api(method,path,payload=None,status=200):
        c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
        try:
            c.request(method,path,body=None if payload is None else json.dumps(payload),headers={'Content-Type':'application/json'})
            r=c.getresponse();data=json.loads(r.read());assert r.status==status,(r.status,data);print(f'{method} {path} -> {r.status} {data}');return data
        finally:c.close()
    assert api('GET','/health')['qwen_loaded'] is True
    hw=api('GET','/system/hardware');assert hw['interrupt_ready'] and hw['breakpoints']==1 and hw['timer_ticks']>=1 and hw['pci_devices']>=1,hw
    m=api('GET','/system/memory');assert m['vmm_ready'] and m['heap_virtual_bytes']==32*1024*1024 and m['heap_allocated_bytes']==0,m
    assert api('POST','/v1/completions',{'prompt':'ai','max_tokens':4})['choices'][0]['text']=='runs on cpu'
    assert api('GET','/clock')['workers']==cores
    assert api('POST','/v1/token-completions',{'tokens':[3,7],'max_tokens':4})['tokens']==[17]*4
    api('GET','/missing',None,404)
    send('gen ai');wait('AI: ai runs on cpu');wait('ai> ')
    send('qload 8');wait('AQW model ready; direct RAM, context 8');wait('ai> ')
    send('qrun 4 3 7');wait('Tokens: 17 17 17 17');wait('ai> ')
    send('qrun 8 3');wait('Usage: qrun N TOKEN_ID...');wait('ai> ')
    send('halt');wait('Halted.')
    print('PASS guest BIOS boot, REST over QEMU TCP serial, model RAM handoff and greedy output')
finally:
    p.terminate()
    try:p.wait(timeout=3)
    except subprocess.TimeoutExpired:p.kill();p.wait()
    print(transcript.decode(errors='replace'))
