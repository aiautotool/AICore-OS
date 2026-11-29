"""Host-only exact cross-worker test for a synthetic Qwen-shaped model."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from pack import pack
from pathlib import Path
import numpy as np, subprocess, os
cfg=(256,512,4,2,64,2,1024);d,ff,h,k,hd,l,v=cfg
rng=np.random.default_rng(8128)
def get(key):
    if key=='model.embed_tokens.weight':shape=(v,d)
    elif key=='model.norm.weight' or key.endswith('layernorm.weight'):shape=(d,)
    elif key.endswith('_norm.weight'):shape=(hd,)
    elif key.endswith(('k_proj.weight','v_proj.weight')):shape=(k*hd,d)
    elif key.endswith(('gate_proj.weight','up_proj.weight')):shape=(ff,d)
    elif key.endswith('down_proj.weight'):shape=(d,ff)
    else:shape=(d,d)
    return (rng.normal(1,.06,shape) if len(shape)==1 else rng.normal(0,.04,shape)).astype(np.float32)
path=Path('build/smp-fixture.aqw');pack(path,cfg,get)
ref=None
for n in [1,2,4]:
    p=subprocess.run(['build/qwen-run',str(path),'32','8','3','7','12','5'],env={**os.environ,'AICORE_THREADS':str(n)},capture_output=True,text=True,check=True)
    out=p.stdout.strip();print(f'synthetic model workers={n} token_ids={out} {p.stderr.strip()}')
    if ref is None:ref=out
    else:assert out==ref
print('PASS greedy exact 1/2/4 workers on synthetic Qwen-shaped model; not official Qwen3.')
