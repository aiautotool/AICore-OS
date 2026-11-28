#!/usr/bin/env python3
"""Boot the real guest from an unconverted GGUF on AICFS, no RAM loader.
Default fixtures exercise all supported architecture paths. --model allows an
external real GGUF, but only --expect with a trusted reference asserts parity.
"""
import argparse, os, shutil, socket, subprocess, sys, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from auto_vm_bench import request
from run_arm64 import command
from storage_image import model_disk
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--arch',choices=['x86_64','arm64'],required=True);p.add_argument('--model',type=Path);p.add_argument('--ram-gib',type=int,default=1);p.add_argument('--accel',choices=['tcg','hvf','kvm'],default='tcg');p.add_argument('--tokens',type=int,nargs='+',default=[3,7]);p.add_argument('--expect',type=int,nargs='+');p.add_argument('--max-tokens',type=int,default=4);a=p.parse_args()

def check(model, expected, label):
 disk=model_disk(model)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 if a.arch=='arm64':cmd=command(ROOT/'build/arm64/aicore.elf',None,a.accel,1,port,ram_gib=a.ram_gib,disk=disk)
 else:
  if a.accel!='tcg':p.error('x86 acceptance uses TCG')
  qemu=os.getenv('QEMU') or shutil.which('qemu-system-x86_64');assert qemu,'QEMU required'
  cmd=[qemu,'-machine','pc','-accel','tcg','-cpu','max','-m',f'{a.ram_gib}G' if a.model else '64M','-smp','1','-drive','file=build/aicore.img,format=raw,if=ide,index=0,snapshot=on','-drive',f'file={disk},format=raw,if=ide,index=1,readonly=on','-display','none','-serial','stdio','-serial','null','-monitor','none','-no-reboot','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56']
 assert not any('loader,file=' in v for v in cmd)
 log=Path('build')/f'gguf-{a.arch}-{label}.log'
 with log.open('wb') as f:
  proc=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT)
  try:
   deadline=time.monotonic()+(600 if a.model else 90)
   while 'Native TCP HTTP ready' not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('guest boot timeout')
    time.sleep(.1)
   h,_,_=request(port,'/health',timeout=20);assert h['selftests'] and h['qwen_loaded'] and h['transport']=='native-tcp' and not h['chat_ready'],h
   m,_,_=request(port,'/system/model',timeout=20);assert m['format']=='gguf' and m['context'] and not m['chat_ready'],m
   if not a.model:assert m['architecture']==('llama' if label=='mistral' else label),m
   st,_,_=request(port,'/system/storage',timeout=20);assert st['model_from_disk'] and st['driver']==('virtio-blk' if a.arch=='arm64' else 'ata-pio'),st
   models,_,_=request(port,'/v1/models');assert any(x['id']=='aicore-gguf' for x in models['data']),models
   r,_,_=request(port,'/v1/token-completions',{'model':'aicore-gguf','tokens':a.tokens,'max_tokens':a.max_tokens},timeout=1800 if a.model else 60);assert r['model']=='aicore-gguf' and len(r['tokens'])==a.max_tokens,r
   if expected is not None:assert r['tokens']==expected,(r,expected)
   print(f'PASS {a.arch} {label}: native GGUF disk + TCP token inference, {r["tokens"]}'+(' matches reference' if expected is not None else ' (no parity reference supplied)'))
  finally:
   proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
   print(log.read_text(errors='replace'))
if a.model:check(a.model,a.expect,'external')
else:
 for label in ('qwen3','llama','mistral','gemma'):
  check(Path(f'build/{label}-fixture.gguf'),list(map(int,Path(f'build/{label}-fixture.ids').read_text().split())),label)
