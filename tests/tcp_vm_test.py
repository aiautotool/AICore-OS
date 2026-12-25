#!/usr/bin/env python3
"""Real RTL8139 + guest TCP/HTTP. No COM2 HTTP channel and no RAM model loader."""
import sys,subprocess,socket,time,os,shutil,http.client
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from auto_vm_bench import request,request_sse
from webui_http import check_webui
qemu=os.environ.get('QEMU') or shutil.which('qemu-system-x86_64')
if not qemu:raise SystemExit('BLOCKED: qemu missing')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
subprocess.run([sys.executable,'tools/model_disk.py','build/chat-fixture.ram','build/model.aicfs'],check=True)
cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m',os.getenv('AICORE_TEST_RAM','64M'),'-smp','1','-drive','file=build/aicore.img,format=raw,if=ide,index=0,snapshot=on','-drive','file=build/model.aicfs,format=raw,if=ide,index=1,snapshot=on','-display','none','-serial','stdio','-serial','null','-monitor','none','-no-reboot','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56']
if os.getenv('AICORE_TEST_NVME')=='1':
    pos=cmd.index('file=build/model.aicfs,format=raw,if=ide,index=1,snapshot=on');cmd[pos]='file=build/model.aicfs,format=raw,if=none,id=nvmedisk,snapshot=on';cmd += ['-device','nvme,drive=nvmedisk,serial=aicore-test']
log=Path('build/tcp-vm.log')
with log.open('wb') as f:
    p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
    try:
        deadline=time.monotonic()+90
        while True:
            if p.poll() is not None or time.monotonic()>deadline:raise RuntimeError('boot timeout')
            if 'REST: COM2 HTTP ready' in log.read_text(errors='replace'):break
            time.sleep(.1)
        def denied():
            c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
            try:
                c.request('GET','/health')
                r=c.getresponse();body=r.read()
                assert r.status==403 and b'disabled' in body,(r.status,body)
            finally:c.close()
        denied()
        print('PASS network HTTP denied by default')
        p.stdin.write(b'httpdev enable\r');p.stdin.flush()
        deadline=time.monotonic()+15
        while 'Development HTTP enabled; unauthenticated' not in log.read_text(errors='replace'):
            if p.poll() is not None or time.monotonic()>deadline:raise RuntimeError('console opt-in timeout')
            time.sleep(.2)
        h,_,_=request(port,'/health',timeout=20);assert h['chat_ready'] and h['selftests'] and h['transport']=='native-tcp',h
        check_webui(port)
        m,_,_=request(port,'/system/memory',timeout=20);assert m['pmm_ready'] and m['vmm_ready'] and m['allocator_capacity']==4096,m
        if os.getenv('AICORE_TEST_RAM')=='4G': assert m['high_test_address']>=1<<32 and m['usable_bytes']>3*(1<<30),m
        print('PASS memory map and high RAM probe',m)
        hw,_,_=request(port,'/system/hardware',timeout=20);assert hw['disk_model'] and hw['nic_ready'] and hw['tcp_connections']>=3 and hw['dhcp'] and hw['ip']=='10.0.2.15',hw
        st,_,_=request(port,'/system/storage',timeout=20);assert st['model_from_disk'] and st['driver']==('nvme' if os.getenv('AICORE_TEST_NVME')=='1' else 'ata-pio'),st
        b={'model':'qwen3:0.6b','messages':[{'role':'user','content':'AI là gì?'}],'max_tokens':4}
        r,_,_=request(port,'/v1/chat/completions',b,30);s=request_sse(port,b,30);assert r['choices'][0]['message']['content']==s['text']=='AAAA',(r,s)
        print('PASS disk model, embedded WebUI and SSE over actual guest TCP/RTL8139 (no serial HTTP)')
        p.stdin.write(b'httpdev disable\r');p.stdin.flush()
        deadline=time.monotonic()+15
        while 'Development HTTP disabled.' not in log.read_text(errors='replace'):
            if p.poll() is not None or time.monotonic()>deadline:raise RuntimeError('console opt-out timeout')
            time.sleep(.2)
        denied()
        print('PASS network HTTP denied after local revocation')
    finally:
        p.terminate()
        try:p.wait(timeout=3)
        except subprocess.TimeoutExpired:p.kill();p.wait()
        print(log.read_text(errors='replace'))
