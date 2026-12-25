"""Real HTTP over TCP to the compiled guest kernel, with simulated UART only."""
import subprocess, os, re, http.client, json, sys, time, socket
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
syms=dict((a[2],a[0]) for l in subprocess.check_output(['nm','build/kernel.elf'],text=True).splitlines() if len(a:=l.split())==3)
p=subprocess.Popen(['build/native_rest_test',syms['kmain'],syms['__bss_start']],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1)
try:
    line=p.stdout.readline();print(line.strip());port=int(line.split('=')[1]);
    while True:
        line=p.stdout.readline();print(line.rstrip());
        if not line:raise RuntimeError('kernel exited')
        if 'AQW model ready; direct RAM, context 1024' in line:print('PASS auto-load at boot entry')
        if 'AQW model ready; direct RAM, context 8' in line:break
    def request(method,path,payload=None,expected=200):
        c=http.client.HTTPConnection('127.0.0.1',port,timeout=5)
        try:
            c.request(method,path,body=None if payload is None else json.dumps(payload),headers={'Content-Type':'application/json'})
            r=c.getresponse(); data=json.loads(r.read());assert r.status==expected,(path,r.status,data);print(f'{method} {path} -> {r.status} {json.dumps(data)}');return data
        finally:c.close()
    health=request('GET','/health');assert health['qwen_loaded'] is True and health['selftests'],health
    m=request('GET','/system/memory');assert m['pmm_ready'] and m['allocated_bytes']>0 and m['free_bytes']>0 and m['usable_bytes']==m['reserved_bytes']+m['allocated_bytes']+m['free_bytes'],m
    print('PASS native PMM metrics',m)
    assert len(request('GET','/v1/models')['data'])==2
    assert request('POST','/v1/completions',{'model':'aicore-tiny','prompt':'ai','max_tokens':4})['choices'][0]['text']=='runs on cpu'
    assert request('POST','/v1/token-completions',{'tokens':[3,7],'max_tokens':4})['tokens']==[17]*4
    request('POST','/v1/token-completions',{'tokens':[999],'max_tokens':1},400)
    request('POST','/v1/token-completions',{'tokens':[3],'max_tokens':8},400)
    request('POST','/v1/completions',{'prompt':'unknown'},400)
    request('POST','/v1/completions',{'prompt':'ai','stream':True},400)
    request('GET','/missing',None,404)
    request('PUT','/health',None,405)
    assert request('GET','/health')['status']=='ok'
    print('PASS: 12 independent TCP/HTTP requests, native guest API and model inference')
finally:
    p.terminate();p.wait(timeout=5)
