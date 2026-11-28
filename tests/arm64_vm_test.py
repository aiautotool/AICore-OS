#!/usr/bin/env python3
"""Actual ARM VM acceptance: synthetic first, optional official Qwen3."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from webui_http import check_webui
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import argparse, json, socket, subprocess, sys, time
from pathlib import Path
from run_arm64 import ROOT,ELF,command
from auto_vm_bench import request,request_sse,REV,PAYLOAD,provision

def fixture():
    # Build the same deterministic synthetic model as the native chat harness.
    subprocess.run([sys.executable,'tests/tokenizer_test.py'],check=True)
    import numpy as np
    from pack import pack
    d,h,kv,hd,n,vocab=32,2,1,16,2,267
    def get(k):
        if k=='model.embed_tokens.weight':
            x=np.ones((vocab,d),dtype=np.float32);x[65]*=2;return x
        if k=='model.norm.weight' or k.endswith('layernorm.weight'):return np.ones(d,dtype=np.float32)
        if k.endswith('_norm.weight'):return np.ones(hd,dtype=np.float32)
        if k.endswith(('k_proj.weight','v_proj.weight')):return np.zeros((kv*hd,d),dtype=np.float32)
        return np.zeros((d,d),dtype=np.float32)
    pack(ROOT/'build/arm64-fixture.aqw',(d,d,h,kv,hd,n,vocab),get)
    payload=ROOT/'build/arm64-fixture.ram'
    subprocess.run([sys.executable,'tools/ram_payload.py','build/arm64-fixture.aqw',str(payload),'build/synthetic.atk'],check=True)
    return payload

def run(a,payload,n):
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=ROOT/f'build/arm64/vm-{n}.log'
    with log.open('wb') as f:
        from storage_image import model_disk
        disk=model_disk(payload) if a.disk else None
        if a.fat:
            from fat_model_disk import make_image
            disk=ROOT/"build/arm64/model-fat.img"
            disk.unlink(missing_ok=True);make_image(payload,disk)
        proc=subprocess.Popen(command(ELF,None if disk else payload,a.accel,n,port,ram_gib=a.ram_gib,disk=disk),stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT)
        try:
            deadline=time.monotonic()+120
            while True:
                if proc.poll() is not None:raise RuntimeError(f'QEMU exited; inspect {log}')
                if 'Native TCP HTTP ready' not in log.read_text(errors='replace'):
                    if time.monotonic()>deadline:raise RuntimeError(f'ARM NIC boot timeout; inspect {log}')
                    time.sleep(.25);continue
                try:h,_,_=request(port,'/health',timeout=5);break
                except (OSError,ValueError,RuntimeError):
                    if time.monotonic()>deadline:raise RuntimeError(f'ARM boot timeout; inspect {log}')
                    time.sleep(.25)
            check_webui(port)
            assert h['arch']=='arm64' and h['selftests'] and h['chat_ready'] and h['workers']==n and h['transport']=='native-tcp',h
            assert h['backend'] in ('ARM-DotProd','ARM-NEON'),h
            m,_,_=request(port,'/system/memory');assert m['pmm_ready'] and m['allocated_bytes']>0 and m['free_bytes']>0 and m['usable_bytes']==m['reserved_bytes']+m['allocated_bytes']+m['free_bytes'],m
            assert m['vmm_ready'] and m['heap_virtual_bytes']==32*1024*1024 and m['heap_allocated_bytes']==0,m
            assert m['usable_bytes']==a.ram_gib*(1<<30) and m['allocator_capacity']==4096,m
            if a.ram_gib>=4: assert m['high_test_address']>=1<<32,m
            print('PASS native ARM PMM/VMM',m)
            hw,_,_=request(port,'/system/hardware');assert hw['interrupt_ready'] and hw['breakpoints']==1 and hw['nic_ready'] and hw['tcp_connections']>=1 and hw['dhcp'] and hw['ip']=='10.0.2.15',hw
            assert hw['disk_model']==bool(a.disk or a.fat),hw
            if disk:
                st,_,_=request(port,'/system/storage');assert st['driver']=='virtio-blk' and st['model_from_disk'] and st['filesystem']==('gpt-fat32' if a.fat else 'aicfs1'),st
                print('PASS guest disk model and storage API',st)
            print('PASS native ARM BRK exception return',hw)
            print('PASS native ARM boot and selftests',json.dumps(h),flush=True)
            body={'model':'qwen3:0.6b','messages':[{'role':'user','content':'AI là gì?'}],'max_tokens':a.tokens}
            out,ts,te=request(port,'/v1/chat/completions',body,a.timeout)
            streamed=request_sse(port,body,a.timeout)
            print('JSON:',json.dumps(out,ensure_ascii=False),'SSE:',streamed,flush=True)
            text=out['choices'][0]['message']['content']
            assert streamed['text']==text and streamed['finish_reason']==out['choices'][0]['finish_reason'],(out,streamed)
            if not a.official: assert text=='A'*a.tokens,text
            else:
                from transformers import AutoTokenizer
                from auto_vm_bench import MODEL
                tok=AutoTokenizer.from_pretrained(str(MODEL),local_files_only=True,trust_remote_code=False)
                ids=tok.encode(tok.apply_chat_template(body['messages'],tokenize=False,add_generation_prompt=True,enable_thinking=False),add_special_tokens=False)
                result,_,_=request(port,'/v1/token-completions',{'model':'aicore-aqw','tokens':ids,'max_tokens':a.tokens},a.timeout)
                assert tok.decode(result['tokens'],skip_special_tokens=True)==text,(result,text)
            print('PASS ARM chat + SSE parity',n,'workers',flush=True)
            return {'health':h,'text':text,'wall_seconds':te-ts,'stream':streamed}
        finally:
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()

def main():
    import os
    os.chdir(ROOT)
    p=argparse.ArgumentParser();p.add_argument('--accel',choices=['tcg','hvf','kvm'],default='tcg');p.add_argument('--cores',default='1,2');p.add_argument('--ram-gib',type=int,choices=[1,2,4,8,16,32,64],default=1);p.add_argument('--tokens',type=int,default=4);p.add_argument('--timeout',type=int,default=900);p.add_argument('--disk',action='store_true');p.add_argument('--fat',action='store_true');p.add_argument('--official',action='store_true');a=p.parse_args()
    if not 1<=a.tokens<=64:p.error('tokens 1..64 (reference endpoint limit)')
    if a.official:provision(REV);payload=PAYLOAD
    else:payload=fixture()
    results=[run(a,payload,int(n)) for n in a.cores.split(',')]
    assert all(x['text']==results[0]['text'] for x in results),results
    (ROOT/'build/arm64/report.json').write_text(json.dumps({'accelerator':a.accel,'official_model':a.official,'results':results},ensure_ascii=False,indent=2)+'\n')
if __name__=='__main__':main()
