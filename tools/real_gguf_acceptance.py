#!/usr/bin/env python3
"""Host acceptance ONLY: fetch public GGUF, validate LFS hash, run native guest.
No host inference or model conversion. HF tokenizer used solely as reference.
"""
import argparse, hashlib, json, subprocess, sys
from pathlib import Path
from huggingface_hub import HfApi, hf_hub_download
from tokenizers import Tokenizer
ROOT=Path(__file__).resolve().parents[1]
MODELS={'0.6B':('bartowski/Qwen_Qwen3-0.6B-GGUF',2),'1.7B':('ggml-org/Qwen3-1.7B-GGUF',4),'4B':('Qwen/Qwen3-4B-GGUF',8),'8B':('Qwen/Qwen3-8B-GGUF',8)}
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--size',choices=MODELS,required=True);p.add_argument('--arch',choices=['x86_64','arm64'],required=True);p.add_argument('--accel',choices=['tcg','hvf','kvm'],default='tcg');p.add_argument('--ram-gib',type=int);p.add_argument('--cores',type=int,choices=range(1,9),default=1);p.add_argument('--max-tokens',type=int,default=4);a=p.parse_args()
repo,default_ram=MODELS[a.size];api=HfApi();info=api.model_info(repo,files_metadata=True);files=[f for f in info.siblings if f.rfilename.lower().endswith('q4_k_m.gguf') and f.lfs];assert len(files)==1, 'Expected one single-file Q4_K_M GGUF';f=files[0]
folder=ROOT/'models'/repo.replace('/','--');path=Path(hf_hub_download(repo,f.rfilename,revision=info.sha,local_dir=folder));sha=hashlib.sha256()
with path.open('rb') as fp:
 for b in iter(lambda:fp.read(4*1024*1024),b''):sha.update(b)
assert path.stat().st_size==f.size and sha.hexdigest()==f.lfs.sha256, 'Weight checksum mismatch'
original='Qwen/Qwen3-'+a.size;reference=api.model_info(original);tokenizer=Tokenizer.from_file(hf_hub_download(original,'tokenizer.json',revision=reference.sha));ids=tokenizer.encode('AI là gì? 😀',add_special_tokens=False).ids
report=ROOT/'build'/f'real-{a.size}-{a.arch}.json';provenance={'repo':repo,'revision':info.sha,'filename':f.rfilename,'sha256':sha.hexdigest(),'reference_tokenizer_repo':original,'reference_tokenizer_revision':reference.sha}
print(json.dumps(provenance),flush=True);report.with_suffix('.provenance.json').write_text(json.dumps(provenance,indent=2))
subprocess.run([sys.executable,str(ROOT/'tests/gguf_vm_test.py'),'--arch',a.arch,'--accel',a.accel,'--model',str(path),'--ram-gib',str(a.ram_gib or default_ram),'--cores',str(a.cores),'--max-tokens',str(a.max_tokens),'--chat','--expect-prompt',*map(str,ids),'--report',str(report)],cwd=ROOT,check=True)
