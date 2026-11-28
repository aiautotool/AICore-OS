"""Host harness: native compiled kernel handles chat with synthetic model and tokenizer."""
import os, subprocess, http.client, json, time, sys
from pathlib import Path
import numpy as np
from pack import pack
B=Path('build');subprocess.run([sys.executable,'tools/tokenizer_test.py'],check=True)
rng=np.random.default_rng(317);d=32;h=2;kv=1;hd=16;n=2;vocab=267
# Deterministic zero logits -> token zero. Make token 'A' uniquely highest via
# tied embedding and all token vectors except A equal to a smaller positive vector.
def get(k):
    if k=='model.embed_tokens.weight':
        a=np.ones((vocab,d),dtype=np.float32);a[65]*=2;return a
    if k=='model.norm.weight' or k.endswith('layernorm.weight'):return np.ones(d,dtype=np.float32)
    if k.endswith('_norm.weight'):return np.ones(hd,dtype=np.float32)
    if k.endswith(('k_proj.weight','v_proj.weight')):return np.zeros((kv*hd,d),dtype=np.float32)
    return np.zeros((d,d),dtype=np.float32)
pack(B/'chat-fixture.aqw',(d,d,h,kv,hd,n,vocab),get)
subprocess.run([sys.executable,'tools/ram_payload.py',str(B/'chat-fixture.aqw'),str(B/'chat-fixture.ram'),str(B/'synthetic.atk')],check=True)
syms=dict((a[2],a[0]) for l in subprocess.check_output(['nm','build/kernel.elf'],text=True).splitlines() if len(a:=l.split())==3)
env=dict(os.environ,AICORE_TEST_PAYLOAD=str(B/'chat-fixture.ram'),AICORE_TEST_COMMAND='')
p=subprocess.Popen(['build/native_rest_test',syms['kmain'],syms['__bss_start']],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1,env=env)
try:
    port=int(p.stdout.readline().split('=')[1]);
    while True:
        line=p.stdout.readline();assert line,'guest exited';print(line.rstrip())
        if 'AQW model ready;' in line:break
    def req(method,path,payload=None,status=200):
        c=http.client.HTTPConnection('127.0.0.1',port,timeout=10)
        try:
            c.request(method,path,body=None if payload is None else json.dumps(payload),headers={'Content-Type':'application/json'});r=c.getresponse();data=json.loads(r.read());assert r.status==status,(r.status,data);return data
        finally:c.close()
    assert req('GET','/health')['chat_ready'] is True
    for msg in ['AI là gì?','中文😀','a\n\t"b"']:
        data=req('POST','/v1/chat/completions',{'model':'qwen3:0.6b','messages':[{'role':'user','content':msg}],'max_tokens':4,'stream':False,'temperature':0.0});assert data['choices'][0]['message']['content']=='AAAA',data;assert data['usage']['completion_tokens']==4;print('PASS native text chat:',repr(msg),data['choices'][0]['message']['content'])
    h=req('GET','/health');assert h['context_window']==1024 and h['max_output_tokens']==512,h
    for count in (65,256,512):
        data=req('POST','/v1/chat/completions',{'messages':[{'role':'user','content':'abc'}],'max_tokens':count});assert data['choices'][0]['message']['content']=='A'*count and data['usage']['completion_tokens']==count,data;print('PASS extended native chat:',count)
    req('POST','/v1/chat/completions',{'messages':[{'role':'user','content':'abc'}],'max_tokens':513},400)
    req('POST','/v1/token-completions',{'tokens':[3],'max_tokens':65},400)
    req('POST','/v1/chat/completions',{'messages':[{'role':'user','content':'abc'},{'role':'assistant','content':'a'}]},400)
    req('POST','/v1/chat/completions',{'messages':[{'role':'user','content':'abc'}],'stream':True},400)
    print('PASS kernel chat integration (synthetic weights, simulated UART; not real Qwen or BIOS boot)')
finally:p.terminate();p.wait(timeout=5)
