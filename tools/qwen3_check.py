#!/usr/bin/env python3
"""Host-only Qwen3 acceptance harness; no inference library in the guest."""
import argparse, hashlib, json, os, struct, subprocess, sys, time, urllib.request
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
MODEL = ROOT / 'models/Qwen3-0.6B'
AQW = ROOT / 'build/qwen3.aqw'
RAM = ROOT / 'build/qwen3.ram'

def run(*cmd):
    subprocess.run([str(x) for x in cmd], cwd=ROOT, check=True)

def prepare(a):
    model = a.model_dir.resolve()
    if not a.local:
        from huggingface_hub import snapshot_download
        snapshot_download('Qwen/Qwen3-0.6B', revision=a.revision, local_dir=model,
                          allow_patterns=['*.json','*.safetensors','*.txt','*.jinja','LICENSE*'])
    AQW.parent.mkdir(exist_ok=True)
    run(sys.executable, ROOT/'tools/pack.py', model, AQW)
    run(sys.executable, ROOT/'tools/pack_tokenizer.py', model/'tokenizer.json', ROOT/'build/tokenizer.atk')
    run(sys.executable, ROOT/'tools/ram_payload.py', AQW, RAM, ROOT/'build/tokenizer.atk')
    with AQW.open('rb') as f:
        sha = hashlib.file_digest(f,'sha256').hexdigest() if hasattr(hashlib,'file_digest') else None
    print(json.dumps({'source':str(model),'revision_requested':None if a.local else a.revision,'aqw_bytes':AQW.stat().st_size,'sha256':sha,'ram_payload':str(RAM)},indent=2))

def request(url, payload=None, timeout=600):
    r=urllib.request.Request(url, data=None if payload is None else json.dumps(payload).encode(),headers={'Content-Type':'application/json','Connection':'close'})
    with urllib.request.urlopen(r,timeout=timeout) as response:
        return json.load(response)

def execute(a, ids):
    start=time.perf_counter()
    if a.backend=='rest':
        url=a.url.rstrip('/')
        if not request(url+'/health',timeout=10).get('qwen_loaded'):
            raise RuntimeError('AQW is not loaded in guest')
        start=time.perf_counter()
        out=request(url+'/v1/token-completions',{'model':'aicore-aqw','tokens':ids,'max_tokens':a.tokens},a.timeout)['tokens']
    else:
        runner=ROOT/'build/qwen-run'
        if not runner.exists(): raise RuntimeError('Run make host-runner first')
        proc=subprocess.run([str(runner),str(a.aqw.resolve()),str(len(ids)+a.tokens),str(a.tokens),*map(str,ids)],check=True,capture_output=True,text=True,timeout=a.timeout)
        out=list(map(int,proc.stdout.split()))
    elapsed=time.perf_counter()-start
    if len(out)!=a.tokens: raise RuntimeError(f'Expected {a.tokens} tokens; received {len(out)}')
    return out,elapsed

def check(a):
    if not 1<=a.tokens<=64: raise ValueError('Choose 1..64 generated tokens')
    tok=None
    if a.ids is not None:
        ids=[int(x) for x in a.ids.split(',')]
    else:
        from transformers import AutoTokenizer
        tok=AutoTokenizer.from_pretrained(str(a.model_dir.resolve()),local_files_only=True,trust_remote_code=False)
        text=tok.apply_chat_template([{'role':'user','content':a.prompt}],tokenize=False,add_generation_prompt=True,enable_thinking=False)
        ids=tok.encode(text,add_special_tokens=False)
    if not 1<=len(ids)<=128 or any(i<0 for i in ids): raise ValueError('API accepts 1..128 non-negative input IDs')
    if a.backend=='native':
        with a.aqw.open('rb') as f:
            h=struct.unpack('<8I',f.read(32))
        if h[0]!=0x31575141 or any(i>=h[-1] for i in ids): raise ValueError('Invalid AQW header or token ID')
    out,elapsed=execute(a,ids)
    result={'backend':a.backend,'prompt':None if a.ids is not None else a.prompt,'input_ids':ids,'output_ids':out,'output_text':None if tok is None else tok.decode(out,skip_special_tokens=True),'elapsed_seconds':round(elapsed,6),'end_to_end_generated_tokens_per_second':round(len(out)/elapsed,3),'timing_note':'Includes prefill and transport, plus model file loading for native; not steady-state decode throughput.'}
    if a.reference:
        import torch
        from transformers import AutoModelForCausalLM
        m=AutoModelForCausalLM.from_pretrained(str(a.model_dir.resolve()),torch_dtype=torch.float32,local_files_only=True,trust_remote_code=False).eval()
        x=torch.tensor([ids],dtype=torch.long)
        ref=[]
        with torch.inference_mode():
            # Fixed-length greedy continuation, deliberately ignore EOS to match AICore.
            cache=None
            for _ in range(a.tokens):
                r=m(input_ids=x,past_key_values=cache,use_cache=True)
                token=int(r.logits[0,-1].argmax());ref.append(token);cache=r.past_key_values;x=torch.tensor([[token]])
        prefix=next((i for i,(x,y) in enumerate(zip(out,ref)) if x!=y),len(out))
        result.update(reference='PyTorch FP32 greedy; quantized output may differ',reference_ids=ref,reference_text=None if tok is None else tok.decode(ref,skip_special_tokens=True),matching_positions=sum(x==y for x,y in zip(out,ref)),matching_prefix=prefix,exact_match=out==ref)
    data=json.dumps(result,ensure_ascii=False,indent=2)
    print(data)
    if a.report:
        a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(data+'\n',encoding='utf-8')
    if a.require_exact and not result.get('exact_match',False): raise SystemExit(2)

def main():
    p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest='action',required=True)
    q=sub.add_parser('prepare');q.add_argument('--model-dir',type=Path,default=MODEL);q.add_argument('--local',action='store_true');q.add_argument('--revision',default='main');q.set_defaults(func=prepare)
    q=sub.add_parser('check');q.add_argument('--model-dir',type=Path,default=MODEL);q.add_argument('--aqw',type=Path,default=AQW);q.add_argument('--backend',choices=['native','rest'],default='native');q.add_argument('--url',default='http://127.0.0.1:8080');q.add_argument('--prompt',default='Thủ đô Việt Nam là gì?');q.add_argument('--ids',help='comma-separated IDs; bypass tokenizer');q.add_argument('--tokens',type=int,default=16);q.add_argument('--timeout',type=int,default=600);q.add_argument('--reference',action='store_true');q.add_argument('--require-exact',action='store_true');q.add_argument('--report',type=Path);q.set_defaults(func=check)
    a=p.parse_args();a.func(a)
if __name__=='__main__':main()
