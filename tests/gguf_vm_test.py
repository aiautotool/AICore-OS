#!/usr/bin/env python3
"""Boot the real guest from an unconverted GGUF on AICFS, no RAM loader.
Default fixtures exercise all supported architecture paths. --model allows an
external real GGUF, but only --expect with a trusted reference asserts parity.
"""
import argparse, os, shutil, socket, subprocess, sys, time, http.client, json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from auto_vm_bench import request
from run_arm64 import command
from storage_image import model_disk
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--arch',choices=['x86_64','arm64'],required=True);p.add_argument('--model',type=Path);p.add_argument('--ram-gib',type=int,default=1);p.add_argument('--accel',choices=['tcg','hvf','kvm'],default='tcg');p.add_argument('--tokens',type=int,nargs='+',default=[3,7]);p.add_argument('--expect',type=int,nargs='+');p.add_argument('--max-tokens',type=int,default=4);p.add_argument('--cores',type=int,choices=range(1,9),default=1);p.add_argument('--chat',action='store_true');p.add_argument('--report',type=Path);p.add_argument('--expect-prompt',type=int,nargs='+');a=p.parse_args()

def check(model, expected, label):
 disk=model_disk(model)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 if a.arch=='arm64':cmd=command(ROOT/'build/arm64/aicore.elf',None,a.accel,a.cores,port,ram_gib=a.ram_gib,disk=disk)
 else:
  if a.accel!='tcg':p.error('x86 acceptance uses TCG')
  qemu=os.getenv('QEMU') or shutil.which('qemu-system-x86_64');assert qemu,'QEMU required'
  cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m',f'{a.ram_gib}G' if a.model else '64M','-smp',str(a.cores),'-drive','file=build/aicore.img,format=raw,if=ide,index=0,snapshot=on','-drive',f'file={disk},format=raw,if=ide,index=1,snapshot=on','-display','none','-serial','stdio','-serial','null','-monitor','none','-no-reboot','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56']
 assert not any('loader,file=' in v for v in cmd)
 log=Path('build')/f'gguf-{a.arch}-{label}.log'
 with log.open('wb') as f:
  proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
  try:
   deadline=time.monotonic()+(600 if a.model else 90)
   while 'ai> ' not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('guest boot timeout')
    time.sleep(.1)
   # Development HTTP is disabled on every architecture until local opt-in.
   c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
   try:
    c.request('GET','/health');res=c.getresponse();body=res.read()
    assert res.status==403 and b'disabled' in body,(res.status,body)
   finally:c.close()
   proc.stdin.write(b'httpdev enable\r');proc.stdin.flush()
   deadline=time.monotonic()+15
   while 'Development HTTP enabled; unauthenticated' not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('console opt-in timeout')
    time.sleep(.1)
   h,_,_=request(port,'/health',timeout=20);assert h['selftests'] and h['qwen_loaded'] and h['transport']=='native-tcp' and h['workers']==a.cores,h
   m,_,_=request(port,'/system/model',timeout=20);assert m['format']=='gguf' and m['context'],m
   assert h['chat_ready']==m['chat_ready']==h['streaming'],(h,m)
   if not a.model:assert h['chat_ready']==(label=='qwen3-chat'),h
   if not a.model:assert m['architecture']==('llama' if label=='mistral' else 'qwen3' if label=='qwen3-chat' else label),m
   st,_,_=request(port,'/system/storage',timeout=20);assert st['model_from_disk'] and st['driver']==('virtio-blk' if a.arch=='arm64' else 'ata-pio'),st
   models,_,_=request(port,'/v1/models');assert any(x['id']=='aicore-gguf' for x in models['data']),models
   r,_,_=request(port,'/v1/token-completions',{'model':'aicore-gguf','tokens':a.tokens,'max_tokens':a.max_tokens},timeout=1800 if a.model else 60);assert r['model']=='aicore-gguf' and len(r['tokens'])==a.max_tokens,r
   if expected is not None:assert r['tokens']==expected,(r,expected)
   if label=='qwen3-chat' or a.chat:
    assert h['chat_ready'],h
    msg={'model':'aicore-gguf','messages':[{'role':'user','content':'AI là gì? 😀'}],'max_tokens':a.max_tokens if a.model else 4}
    raw,_,_=request(port,'/v1/tokenize',{'prompt':msg['messages'][0]['content']},timeout=60);assert raw['tokens'];assert a.expect_prompt is None or raw['tokens']==a.expect_prompt,(raw,a.expect_prompt)
    chat,begin,end=request(port,'/v1/chat/completions',msg,timeout=1800 if a.model else 60);assert chat['model']=='aicore-gguf' and chat['usage']['completion_tokens']>0,chat
    if label=='qwen3-chat':assert chat['choices'][0]['message']['content']=='AAAA',chat
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=1800 if a.model else 60)
    try:
     c.request('POST','/v1/chat/completions',json.dumps(dict(msg,stream=True)),{'Content-Type':'application/json'});resp=c.getresponse();assert resp.status==200 and resp.chunked and resp.getheader('Content-Type').startswith('text/event-stream');events=[]
     while True:
      line=resp.readline();assert line.startswith(b'data: '),line;assert resp.readline()==b'\n'
      if line.strip()==b'data: [DONE]':break
      events.append(json.loads(line[6:]))
     assert resp.read()==b'' and all(e['model']=='aicore-gguf' for e in events);assert events[0]['choices'][0]['delta']['role']=='assistant';assert events[-1]['choices'][0]['finish_reason']==chat['choices'][0]['finish_reason'];assert ''.join(e['choices'][0]['delta'].get('content','') for e in events[1:-1])==chat['choices'][0]['message']['content']
    finally:c.close()
    print('PASS GGUF Qwen3 native text chat and SSE over actual TCP')
    if a.report:a.report.write_text(json.dumps({'model':str(model),'arch':a.arch,'accel':a.accel,'cores':a.cores,'ram_gib':a.ram_gib,'health':h,'model_info':m,'storage':st,'raw_prompt_ids':raw['tokens'],'chat':chat,'wall_seconds':end-begin,'sse_matches_json':True,'token_ids':r['tokens'],'reference_parity':expected is not None},indent=2))
   if label=='qwen3-chat':
    before,_,_=request(port,'/system/memory')
    def lifecycle(action):
     c=http.client.HTTPConnection('127.0.0.1',port,timeout=60)
     try:
      c.request('POST','/system/model/'+action,body=b'');res=c.getresponse();assert res.status==200,res.read();assert json.loads(res.read())['ok']
     finally:c.close()
    lifecycle('unload');empty,_,_=request(port,'/system/model');after,_,_=request(port,'/system/memory');assert empty['format']=='none' and not empty['chat_ready'] and after['allocated_bytes']<before['allocated_bytes'],(empty,before,after)
    lifecycle('load');loaded,_,_=request(port,'/system/model');restored,_,_=request(port,'/system/memory');assert loaded['chat_ready'] and restored['allocated_bytes']==before['allocated_bytes'],(loaded,before,restored)
    chat,_,_=request(port,'/v1/chat/completions',msg,timeout=60);assert chat['choices'][0]['message']['content']=='AAAA',chat
    print('PASS native GGUF unload releases PMM allocations, reload from same disk and chat')
   print(f'PASS {a.arch} {label}: native GGUF disk + TCP token inference, {r["tokens"]}'+(' matches reference' if expected is not None else ' (no parity reference supplied)'))
   proc.stdin.write(b'httpdev disable\r');proc.stdin.flush()
   deadline=time.monotonic()+15
   while 'Development HTTP disabled.' not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('console opt-out timeout')
    time.sleep(.1)
   c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
   try:
    c.request('GET','/health');res=c.getresponse();body=res.read()
    assert res.status==403 and b'disabled' in body,(res.status,body)
   finally:c.close()
  finally:
   proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
   print(log.read_text(errors='replace'))
if a.model:check(a.model,a.expect,'external')
else:
 for label in ('qwen3','llama','mistral','gemma'):
  check(Path(f'build/{label}-fixture.gguf'),list(map(int,Path(f'build/{label}-fixture.ids').read_text().split())),label)
 check(Path('build/qwen3-chat-fixture.gguf'),[65]*4,'qwen3-chat')
