#!/usr/bin/env python3
"""Official Qwen3 guest acceptance; host provisioner (NOT native guest downloader)."""
import argparse, hashlib, http.client, json, os, shutil, statistics, subprocess, sys, time
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
os.chdir(ROOT)
# Fixed official model revision; change explicitly for a different benchmark.
REV='167b8104f88905a951069f5f95f9776908da5f68'
BUILD=ROOT/'build'; PAYLOAD=BUILD/'qwen3.ram'; MODEL=ROOT/'models/Qwen3-0.6B'; CACHE=BUILD/'qwen3-provision.json'
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def cmd(*a):subprocess.run(list(map(str,a)),check=True)
def provision(revision):
    if CACHE.is_file() and PAYLOAD.is_file():
        m=json.loads(CACHE.read_text())
        if m.get('tokenizer_format')=='ATK1' and m.get('revision')==revision and m.get('payload_sha256')==sha(PAYLOAD) and (MODEL/'tokenizer.json').is_file() and (MODEL/'config.json').is_file():
            print('Verified cached model payload.',flush=True);return m
    cmd(sys.executable,'tools/qwen3_check.py','prepare','--revision',revision)
    m={'tokenizer_format':'ATK1','source':'Qwen/Qwen3-0.6B','revision':revision,'format':'AQW Q8 per 32 weights','payload_bytes':PAYLOAD.stat().st_size,'payload_sha256':sha(PAYLOAD),'provisioning':'automatic on host, then QEMU RAM handoff'}
    CACHE.write_text(json.dumps(m,indent=2));return m
def request(port,path,body=None,timeout=600):
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=timeout)
    try:
        a=time.monotonic();c.request('GET' if body is None else 'POST',path,body=None if body is None else json.dumps(body),headers={'Content-Type':'application/json','Connection':'close'})
        r=c.getresponse();b=json.loads(r.read());t=time.monotonic();
        if r.status!=200:raise RuntimeError(f'{path}: {r.status} {b}')
        return b,a,t
    finally:c.close()
def request_sse(port,body,timeout):
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=timeout)
    try:
        start=time.monotonic();c.request('POST','/v1/chat/completions',json.dumps(dict(body,stream=True)),{'Content-Type':'application/json','Connection':'close'})
        r=c.getresponse();assert r.status==200 and r.chunked and r.getheader('Content-Type').startswith('text/event-stream')
        fragments=[];first=None;finish=None;role=False
        while True:
            line=r.readline();assert line.startswith(b'data: ') and r.readline()==b'\n',line
            if line.strip()==b'data: [DONE]':break
            event=json.loads(line[6:]);assert 'error' not in event,event
            choice=event['choices'][0];delta=choice['delta']
            if delta.get('role')=='assistant':role=True
            if delta.get('content'):
                if first is None:first=time.monotonic()-start
                fragments.append(delta['content'])
            if choice['finish_reason'] is not None:finish=choice['finish_reason']
        assert r.read()==b'' and role and finish in ('stop','length')
        return {'text':''.join(fragments),'finish_reason':finish,'ttft_text_wall_seconds':first,'wall_seconds':time.monotonic()-start,'content_events':len(fragments)}
    finally:c.close()
def calibrate(port):
    rates=[];uncert=[]
    for _ in range(3):
        x,a,b=request(port,'/clock',timeout=10);time.sleep(1.0);y,c,d=request(port,'/clock',timeout=10)
        delta=(c+d-a-b)/2;rates.append((y['tsc']-x['tsc'])/delta);uncert.append(((b-a)+(d-c))/(2*delta))
    hz=statistics.median(rates)
    if hz<=0 or max(uncert)>.03 or (max(rates)-min(rates))/hz>.03:raise RuntimeError(f'Unstable TSC calibration: rates={rates}, uncertainty={uncert}')
    return hz,max(uncert)
def vm_case(qemu,args,n,ids,tok):
    import socket
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=BUILD/f'qwen3-vm-{n}.log'
    cpu='host' if args.accel=='kvm' else 'max'
    command=[qemu,'-machine','pc','-accel',args.accel,'-cpu',cpu,'-m','1024M','-smp',f'{n},sockets=1,cores={n},threads=1','-drive','file=build/aicore.img,format=raw,if=ide,snapshot=on','-device',f'loader,file={PAYLOAD},addr=0x1000000,force-raw=on','-display','none','-serial','stdio','-chardev',f'socket,id=api,host=127.0.0.1,port={port},server=on,wait=off','-serial','chardev:api','-monitor','none','-no-reboot','-nic','none']
    if PAYLOAD.stat().st_size+16*1024*1024>=1024*1024*1024:raise RuntimeError('Payload exceeds current guest mapping')
    boot_start=time.monotonic()
    with log.open('wb') as f:
        p=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT)
        try:
            deadline=time.monotonic()+args.boot_timeout
            while True:
                serial=log.read_text(errors='replace')
                if p.poll() is not None:raise RuntimeError(f'QEMU exited: {log}')
                if 'REST: COM2 HTTP ready' in serial:break
                if time.monotonic()>deadline:raise RuntimeError(f'Guest boot timeout: {log}')
                time.sleep(.1)
            boot_elapsed=time.monotonic()-boot_start
            for mark in ('Reference logits: PASS','Q8 selftest: PASS','Qwen architecture fixture: PASS',f'AI workers: {n}\n','AI worker matrix selftest: PASS','AQW model ready; direct RAM'):
                if mark not in serial:raise RuntimeError(f'Missing {mark!r}: {log}')
            health=request(port,'/health',timeout=20)[0]
            if not health['qwen_loaded'] or not health.get('chat_ready'):raise RuntimeError('Model/tokenizer not loaded')
            if request(port,'/clock',timeout=20)[0]['workers']!=n:raise RuntimeError('Guest worker count mismatch')
            hz,uncert=calibrate(port) if args.accel=='kvm' else (None,None)
            req={'model':'aicore-aqw','tokens':ids,'max_tokens':args.tokens}
            warm=request(port,'/v1/token-completions',req,args.timeout)[0]
            samples=[]
            for _ in range(args.repeats):
                out,a,b=request(port,'/v1/token-completions',req,args.timeout)
                if out['workers']!=n or len(out['tokens'])!=args.tokens or out['tokens']!=warm['tokens']:raise RuntimeError('Inconsistent inference')
                item={'wall_seconds':b-a,'prefill_ticks':out['prefill_ticks'],'decode_ticks':out['decode_ticks']}
                if hz:
                    item.update(prefill_tok_s=len(ids)*hz/out['prefill_ticks'],decode_tok_s=(args.tokens-1)*hz/out['decode_ticks'] if args.tokens>1 else None)
                samples.append(item)
            result={'cores':n,'boot_observed_seconds':boot_elapsed,'output_ids':warm['tokens'],'output_text':tok.decode(warm['tokens'],skip_special_tokens=True),'tsc_hz':hz,'calibration_relative_uncertainty':uncert,'samples':samples,'serial_log':str(log.relative_to(ROOT))}
            chat=request(port,'/v1/chat/completions',{'model':'qwen3:0.6b','messages':[{'role':'user','content':args.prompt}],'max_tokens':args.tokens,'temperature':0,'stream':False},args.timeout)[0]
            expected_ids=[]
            for x in warm['tokens']:
                if x in (tok.convert_tokens_to_ids('<|im_end|>'),tok.convert_tokens_to_ids('<|endoftext|>')):break
                expected_ids.append(x)
            expected=tok.decode(expected_ids,skip_special_tokens=True)
            if chat['usage']['prompt_tokens']!=len(ids) or chat['choices'][0]['message']['content']!=expected:raise RuntimeError(f'Native text chat differs from token endpoint: {chat!r}, expected {expected!r}')
            result['native_chat']=chat
            stream=request_sse(port,{'model':'qwen3:0.6b','messages':[{'role':'user','content':args.prompt}],'max_tokens':args.tokens,'temperature':0},args.timeout)
            if stream['text']!=chat['choices'][0]['message']['content'] or stream['finish_reason']!=chat['choices'][0]['finish_reason']:raise RuntimeError(f'SSE differs from non-stream chat: {stream!r}')
            result['native_stream']=stream
            print('PASS real guest SSE equals non-stream chat',flush=True)
            if hz:result.update(prefill_tok_s_median=statistics.median(x['prefill_tok_s'] for x in samples),decode_tok_s_median=statistics.median(x['decode_tok_s'] for x in samples) if args.tokens>1 else None)
            return result
        finally:
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cores',default='1,2,4');p.add_argument('--accel',choices=['kvm','tcg'],default='kvm');p.add_argument('--revision',default=REV);p.add_argument('--tokens',type=int,default=16);p.add_argument('--repeats',type=int,default=3);p.add_argument('--prompt',default='What is 2 + 2?');p.add_argument('--timeout',type=int,default=900);p.add_argument('--boot-timeout',type=int,default=120);p.add_argument('--reference',action='store_true');a=p.parse_args();cores=[int(x) for x in a.cores.split(',')]
    if not cores or any(not 1<=x<=16 for x in cores) or not 2<=a.tokens<=64 or a.repeats<1:p.error('cores 1..16, tokens 2..64, repeats >=1')
    qemu=os.environ.get('QEMU') or shutil.which('qemu-system-x86_64')
    if not qemu:raise SystemExit('BLOCKED: qemu-system-x86_64 not found')
    if a.accel=='kvm' and not os.access('/dev/kvm',os.R_OK|os.W_OK):raise SystemExit('BLOCKED: /dev/kvm unavailable; use --accel tcg for functional test only')
    if len(a.revision)!=40 or any(c not in '0123456789abcdef' for c in a.revision):p.error('revision must be a pinned 40-character commit SHA')
    BUILD.mkdir(exist_ok=True);cmd('make','all');model=provision(a.revision)
    cmd(sys.executable,'tests/tokenizer_test.py',MODEL)
    from transformers import AutoTokenizer
    tok=AutoTokenizer.from_pretrained(str(MODEL),local_files_only=True,trust_remote_code=False)
    text=tok.apply_chat_template([{'role':'user','content':a.prompt}],tokenize=False,add_generation_prompt=True,enable_thinking=False);ids=tok.encode(text,add_special_tokens=False)
    if not 1<=len(ids)<=128:raise RuntimeError('Prompt exceeds current API limit')
    report={'model':model,'prompt':a.prompt,'input_ids':ids,'generated_tokens':a.tokens,'accelerator':a.accel,'performance_valid_for_comparison':False,'timing_note':'KVM: guest TSC calibrated against host monotonic clock; decode counts N-1 forward passes, first token comes from prefill. TCG: correctness only. Not a head-to-head comparison with llm.asm.','results':[]}
    out=BUILD/'qwen3-vm-report.json'
    def save():out.write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    save()
    try:
        for n in cores:
            result=vm_case(qemu,a,n,ids,tok);report['results'].append(result);save();print(json.dumps(result,ensure_ascii=False,indent=2),flush=True)
        if any(r['output_ids']!=report['results'][0]['output_ids'] for r in report['results']):raise RuntimeError('Greedy tokens differ between CPU counts')
        report['cross_core_greedy_exact']=True
        if a.reference:
            cmd('make','host-runner')
            cmd(sys.executable,'tools/qwen3_check.py','check','--backend','native','--reference','--prompt',a.prompt,'--tokens',a.tokens,'--report',BUILD/'qwen3-reference.json')
            ref=json.loads((BUILD/'qwen3-reference.json').read_text());report['reference_fp32_ids']=ref['reference_ids'];report['reference_matching_positions']=sum(x==y for x,y in zip(report['results'][0]['output_ids'],ref['reference_ids']));report['native_guest_exact']=ref['output_ids']==report['results'][0]['output_ids']
            if not report['native_guest_exact']:raise RuntimeError('Guest and hosted native engine differ')
        report['status']='PASS functional checks';save()
    except Exception as e:report['status']='FAILED';report['error']=str(e);save();raise
if __name__=='__main__':main()
