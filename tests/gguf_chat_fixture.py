"""Generate a deterministic Qwen3 GGUF with byte BPE, merge ranks and tied output.
Synthetic test model: greedy output is always A, not a language model."""
import struct as s
from pathlib import Path

def string(v):
    b=v.encode();return s.pack('<Q',len(b))+b
bs=list(range(33,127))+list(range(161,173))+list(range(174,256));cs=bs[:];extra=0
for b in range(256):
    if b not in bs:bs.append(b);cs.append(256+extra);extra+=1
enc=dict(zip(bs,map(chr,cs)))
tokens=[enc[b] for b in range(256)]+['<|im_start|>','<|im_end|>','<|endoftext|>','<think>','</think>','ab','abc']
meta=[]
def val(k,t,v):meta.append(string(k)+s.pack('<I',t)+(string(v) if t==8 else s.pack('<f' if t==6 else '<I',v)))
def arr(k,t,vs):meta.append(string(k)+s.pack('<IIQ',9,t,len(vs))+b''.join(string(v) if t==8 else s.pack('<I',v) for v in vs))
val('general.architecture',8,'qwen3');val('general.alignment',4,32)
for k,v in [('embedding_length',32),('feed_forward_length',32),('attention.head_count',2),('attention.head_count_kv',1),('block_count',1),('context_length',1024),('rope.dimension_count',16)]:val('qwen3.'+k,4,v)
val('qwen3.attention.layer_norm_rms_epsilon',6,1e-5);val('qwen3.rope.freq_base',6,10000.)
val('tokenizer.ggml.model',8,'gpt2');val('tokenizer.ggml.pre',8,'qwen2');val('tokenizer.ggml.eos_token_id',4,257)
arr('tokenizer.ggml.tokens',8,tokens);arr('tokenizer.ggml.token_type',5,[1]*256+[3]*5+[1]*2);arr('tokenizer.ggml.merges',8,['a b','ab c'])
data=bytearray();desc=[]
def tensor(name,cols,rows,values):
    data.extend(b'\0'*((-len(data))%32));off=len(data);data.extend(s.pack('<%df'%len(values),*values));desc.append(string(name)+(s.pack('<IQQ',2,cols,rows) if rows else s.pack('<IQ',1,cols))+s.pack('<IQ',0,off))
tensor('token_embd.weight',32,len(tokens),[2. if i//32==65 else 1. for i in range(len(tokens)*32)])
tensor('output_norm.weight',32,0,[1.]*32)
for n in ('attn_norm','ffn_norm','attn_q_norm','attn_k_norm'):
    d=16 if n in ('attn_q_norm','attn_k_norm') else 32;tensor('blk.0.'+n+'.weight',d,0,[1.]*d)
for n in ('attn_q','attn_k','attn_v','attn_output','ffn_gate','ffn_up','ffn_down'):
    r=16 if n in ('attn_k','attn_v') else 32;tensor('blk.0.'+n+'.weight',32,r,[0.]*(32*r))
h=b'GGUF'+s.pack('<IQQ',3,len(desc),len(meta))+b''.join(meta)+b''.join(desc)
Path('build/qwen3-chat-fixture.gguf').write_bytes(h+b'\0'*((-len(h))%32)+data)

# Standalone metadata fixture for native SentencePiece score-BPE.
meta.clear();tokens=['<unk>','<s>','</s>']+[f'<0x{i:02X}>' for i in range(256)]+['▁','a','b','ab','▁ab','é']
val('tokenizer.ggml.model',8,'llama');val('tokenizer.ggml.bos_token_id',4,1);val('tokenizer.ggml.eos_token_id',4,2)
val('tokenizer.chat_template',8,'fixture template: deliberately not executed')
arr('tokenizer.ggml.tokens',8,tokens);arr('tokenizer.ggml.token_type',5,[2,3,3]+[6]*256+[1]*6)
meta.append(string('tokenizer.ggml.scores')+s.pack('<IIQ',9,6,len(tokens))+s.pack('<%df'%len(tokens),*([-100.] *259+[0.,0.,0.,3.,4.,0.])))
Path('build/spm-fixture.gguf').write_bytes(b'GGUF'+s.pack('<IQQ',3,0,len(meta))+b''.join(meta))
