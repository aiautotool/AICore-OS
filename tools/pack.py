"""Host-only native Qwen3 packer. No Python dependency inside guest."""
import argparse, json, struct
from pathlib import Path
import numpy as np

def quant(a):
    b=np.asarray(a,dtype=np.float32).reshape(-1,32)
    d=(np.max(np.abs(b),axis=1)/127).astype('<f2')
    v=np.divide(b,d.astype(np.float32)[:,None],out=np.zeros_like(b),where=d[:,None]!=0)
    v=(np.sign(v)*np.floor(np.abs(np.clip(v,-127,127))+.5)).astype('i1')
    result=np.empty((len(b),34),dtype='u1');result[:,:2]=d.view('u1').reshape(-1,2);result[:,2:]=v.view('u1');return result.tobytes()

def pack(out,c,get):
    dim,ff,heads,kv,hd,n,vocab=c
    def write(f,b): f.write(b);f.write(b'\0'*((-len(b))%4))
    def norm(f,name,shape):
        a=get(name);assert a.shape==shape,(name,a.shape,shape);write(f,np.asarray(a,dtype='<f4').tobytes())
    def mat(f,name,shape):
        a=get(name);assert a.shape==shape,(name,a.shape,shape);write(f,quant(a))
    with open(out,'wb') as f:
        f.write(struct.pack('<8I',0x31575141,*c))
        write(f,(1000000.**(-np.arange(0,hd,2,dtype=np.float64)/hd)).astype('<f4').tobytes())
        mat(f,'model.embed_tokens.weight',(vocab,dim));norm(f,'model.norm.weight',(dim,))
        for i in range(n):
            p=f'model.layers.{i}.'
            for name,shape in [('input_layernorm.weight',(dim,)),('post_attention_layernorm.weight',(dim,)),('self_attn.q_norm.weight',(hd,)),('self_attn.k_norm.weight',(hd,))]:norm(f,p+name,shape)
            for name,shape in [('self_attn.q_proj.weight',(heads*hd,dim)),('self_attn.k_proj.weight',(kv*hd,dim)),('self_attn.v_proj.weight',(kv*hd,dim)),('self_attn.o_proj.weight',(dim,heads*hd)),('mlp.gate_proj.weight',(ff,dim)),('mlp.up_proj.weight',(ff,dim)),('mlp.down_proj.weight',(dim,ff))]:mat(f,p+name,shape)

def main():
    p=argparse.ArgumentParser();p.add_argument('model_dir',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
    from safetensors import safe_open
    cfg=json.loads((a.model_dir/'config.json').read_text())
    assert cfg['model_type']=='qwen3' and cfg['tie_word_embeddings'] and not cfg.get('attention_bias',False) and cfg['rms_norm_eps']==1e-6 and cfg['rope_theta']==1000000 and not cfg.get('rope_scaling') and not cfg.get('use_sliding_window',False) and cfg.get('hidden_act')=='silu', 'Unsupported architecture'
    c=tuple(cfg[k] for k in ('hidden_size','intermediate_size','num_attention_heads','num_key_value_heads','head_dim','num_hidden_layers','vocab_size'))
    files=list(a.model_dir.glob('*.safetensors'));assert files,'No safetensors files'
    from contextlib import ExitStack
    with ExitStack() as stack:
        opened=[stack.enter_context(safe_open(str(x),framework='pt',device='cpu')) for x in files];bykey={k:f for f in opened for k in f.keys()}
        pack(a.out,c,lambda k:bykey[k].get_tensor(k).float().numpy())
    print(f'Packed {a.out}: {a.out.stat().st_size} bytes; model is NOT bundled in OS')
if __name__=='__main__':main()
