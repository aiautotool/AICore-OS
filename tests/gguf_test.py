"""Independent GGUF v3 fixture writer and dense FP32 reference (no llama.cpp runtime)."""
import ctypes as C, struct as S
from pathlib import Path
import numpy as np
P=C.c_void_p
rng=np.random.default_rng(923)
lib=C.CDLL(str(Path('build/libqw.so').resolve()))
for name,args,res in [('gguf_open',[P,P,C.c_size_t],C.c_int),('gguf_decode',[C.c_uint,P,P],C.c_int),('qw_from_gguf',[P,P],None),('qw_workspace',[P,C.c_uint],C.c_size_t),('qw_init',[P,P,C.c_uint,P,C.c_size_t,P],C.c_int),('qw_step',[P,C.c_uint,P],C.c_int)]:
 f=getattr(lib,name);f.argtypes=args;f.restype=res

def encode(t):
 if t==0:
  v=np.float32(rng.normal(0,.02));return S.pack('<f',v),np.array([v],np.float32)
 if t==1:
  v=np.float16(rng.normal(0,.02));return S.pack('<e',v),np.array([v],np.float32)
 if t==8:
  q=rng.integers(-100,101,32,dtype=np.int8);d=np.float16(.0002);return S.pack('<e',d)+q.tobytes(),q.astype(np.float32)*np.float32(d)
 if t in (12,13):
  d,m=np.float16(.00009),np.float16(.0003);sc=rng.integers(1,64,8);mn=rng.integers(0,64,8);q=rng.integers(0,16 if t==12 else 32,(8,32));packed=np.zeros(12,dtype=np.uint8)
  for j in range(4):
   packed[j]=sc[j]|((sc[j+4]>>4)<<6);packed[j+4]=mn[j]|((mn[j+4]>>4)<<6);packed[j+8]=(sc[j+4]&15)|((mn[j+4]&15)<<4)
  high=bytes(sum(int(q[j,i]>>4)<<j for j in range(8)) for i in range(32)) if t==13 else b''
  low=bytes(int(q[j,i]&15)|int(q[j+1,i]&15)<<4 for j in range(0,8,2) for i in range(32))
  return S.pack('<ee',d,m)+packed.tobytes()+high+low,(np.float32(d)*sc[:,None]*q-np.float32(m)*mn[:,None]).astype(np.float32).ravel()
 if t==14:
  d=np.float16(.0001);sc=rng.integers(-8,9,16,dtype=np.int8);q=rng.integers(0,64,(2,4,32));low=bytes(int(q[g,j,i]&15)|int(q[g,j+2,i]&15)<<4 for g in range(2) for j in range(2) for i in range(32));high=bytes(sum(int(q[g,j,i]>>4)<<(2*j) for j in range(4)) for g in range(2) for i in range(32));return low+high+sc.tobytes()+S.pack('<e',d),((q.ravel()-32)*np.repeat(sc.astype(np.float32),16)*np.float32(d)).astype(np.float32)
 raise ValueError(t)

for t in (0,1,8,12,13,14):
 for _ in range(32):
  b,v=encode(t);out=(C.c_float*len(v))();assert lib.gguf_decode(t,C.create_string_buffer(b),out);np.testing.assert_allclose(np.array(out),v,atol=2e-7,rtol=2e-6)
print('PASS 192 independent blocks: F32 F16 Q8_0 Q4_K Q5_K Q6_K')

# Independent packed K matrix and scalar/SIMD parity, including arbitrary byte offsets.
import time
class Tensor(C.Structure):
 _fields_=[('data',P),('type',C.c_uint),('cols',C.c_uint),('rows',C.c_uint),('stride',C.c_size_t)]
lib.gguf_test_k.argtypes=[C.POINTER(Tensor),P,P,C.c_uint];lib.gguf_test_k.restype=C.c_int
lib.gguf_matvec.argtypes=[C.POINTER(Tensor),P,P];lib.gguf_matvec.restype=None
for typ in (12,13,14):
 rows,cols=128,1024;parts=[encode(typ) for _ in range(rows*cols//256)];packed=b''.join(p[0] for p in parts);weights=np.concatenate([p[1] for p in parts]).reshape(rows,cols);data=C.create_string_buffer(b'X'+packed);tensor=Tensor(C.addressof(data)+1,typ,cols,rows,len(packed)//rows);x=rng.normal(0,1,cols).astype(np.float32);scalar=np.zeros(rows,np.float32);out=np.zeros_like(scalar)
 lib.gguf_matvec(C.byref(tensor),x.ctypes.data,scalar.ctypes.data);np.testing.assert_allclose(scalar,weights@x,atol=2e-5,rtol=2e-5)
 def timed(fn):
  times=[]
  for _ in range(3):
   start=time.perf_counter()
   for _ in range(30):fn()
   times.append(time.perf_counter()-start)
  return min(times)
 baseline=timed(lambda:lib.gguf_matvec(C.byref(tensor),x.ctypes.data,scalar.ctypes.data))
 for mode,name in [(1,'AVX2/NEON'),(2,'AVX-512')]:
  if not lib.gguf_test_k(C.byref(tensor),x.ctypes.data,out.ctypes.data,mode):continue
  np.testing.assert_allclose(out,scalar,atol=3e-5,rtol=3e-5);elapsed=timed(lambda:lib.gguf_test_k(C.byref(tensor),x.ctypes.data,out.ctypes.data,mode));print(f'PASS K type={typ} {name}, {baseline/elapsed:.2f}x scalar (host microbenchmark 128x1024; not tokens/s)')

# Experimental integer-dot path is opt-in and uses per-32 Q8_0 activations,
# not GGML Q8_K. Verify its asymmetric correction independently.
lib.gguf_q4k_q8_matvec.argtypes=[P,P,P,P];lib.gguf_q4k_q8_matvec.restype=C.c_int
lib.q8_quantize.argtypes=[P,P,C.c_size_t];lib.host_dot.restype=P
rows,cols=47,1024
parts=[encode(12) for _ in range(rows*cols//256)]
packed=b''.join(p[0] for p in parts);weights=np.concatenate([p[1] for p in parts]).reshape(rows,cols)
data=C.create_string_buffer(b'X'+packed);tensor=Tensor(C.addressof(data)+1,12,cols,rows,len(packed)//rows)
for kind in ('random','zero','extreme'):
 x=rng.normal(0,1,cols).astype(np.float32) if kind=='random' else np.zeros(cols,np.float32)
 quant=C.create_string_buffer((cols//32)*34)
 if kind=='extreme':
  # Full int8 range, including -128; per-block FP16 scale 1.
  for block in range(cols//32):
   chunk=S.pack('<H',0x3c00)+bytes([128 if (block+i)%2 else 127 for i in range(32)])
   C.memmove(C.addressof(quant)+block*34,chunk,34)
 else:lib.q8_quantize(x.ctypes.data,quant,cols)
 blocks=np.frombuffer(quant.raw,dtype=np.uint8).reshape(-1,34)
 scale=blocks[:,:2].copy().view('<f2').astype(np.float32)
 xq=(blocks[:,2:].view(np.int8).astype(np.float32)*scale).ravel()
 expected=weights@xq;out=np.zeros(rows,np.float32)
 assert lib.gguf_q4k_q8_matvec(C.byref(tensor),quant,out.ctypes.data,C.cast(lib.dot_scalar,P))
 np.testing.assert_allclose(out,expected,atol=0.003,rtol=2e-5)
 simd=np.zeros_like(out);assert lib.gguf_q4k_q8_matvec(C.byref(tensor),quant,simd.ctypes.data,lib.host_dot())
 np.testing.assert_array_equal(out,simd)
 if kind=='random':
  original=weights@x;err=np.max(np.abs(out-original));print(f'PASS experimental Q4_K x Q8_0, SIMD parity; max quantization error {err:.6f} on synthetic matrix')
invalid=Tensor(tensor.data,13,cols,rows,tensor.stride)
assert not lib.gguf_q4k_q8_matvec(C.byref(invalid),quant,out.ctypes.data,C.cast(lib.dot_scalar,P))
print('PASS integer-dot asymmetric correction, zero/full-range activations and unsupported type rejection')

# Q8K uses one float scale per 256 values and precomputed sums per 16.
class Q8K(C.Structure):
 _fields_=[('scale',C.c_float),('v',C.c_int8*256),('sums',C.c_int16*16)]
assert C.sizeof(Q8K)==292
lib.q8k_quantize.argtypes=[P,P,C.c_size_t];lib.q8k_quantize.restype=C.c_int
lib.gguf_q4k_q8k_matvec.argtypes=[P,P,P,P];lib.gguf_q4k_q8k_matvec.restype=C.c_int
for kind in ('random','zero','extreme'):
 x=rng.normal(0,1,cols).astype(np.float32) if kind=='random' else np.zeros(cols,np.float32)
 qk=(Q8K*(cols//256))()
 if kind=='extreme':
  for block in qk:
   block.scale=1
   for i in range(256):block.v[i]=-128 if i%2 else 127
   for g in range(16):block.sums[g]=sum(block.v[g*16:g*16+16])
 else:assert lib.q8k_quantize(x.ctypes.data,qk,cols)
 xq=np.concatenate([np.array(list(b.v),dtype=np.float32)*b.scale for b in qk])
 for b in qk:
  assert list(b.sums)==[sum(b.v[g*16:g*16+16]) for g in range(16)]
 expected=weights@xq;out=np.zeros(rows,np.float32)
 assert lib.gguf_q4k_q8k_matvec(C.byref(tensor),qk,out.ctypes.data,C.cast(lib.dot_scalar,P))
 np.testing.assert_allclose(out,expected,atol=0.003,rtol=2e-5)
 simd=np.zeros_like(out);assert lib.gguf_q4k_q8k_matvec(C.byref(tensor),qk,simd.ctypes.data,lib.host_dot())
 np.testing.assert_array_equal(out,simd)
 if kind=='random':print(f'PASS experimental Q4_K x Q8K, SIMD parity; max synthetic quantization error {np.max(np.abs(out-weights@x)):.6f}')
assert not lib.q8k_quantize(x.ctypes.data,qk,cols-1)
x[0]=np.inf;assert not lib.q8k_quantize(x.ctypes.data,qk,cols)
x[0]=np.nan;assert not lib.q8k_quantize(x.ctypes.data,qk,cols)
assert not lib.gguf_q4k_q8k_matvec(C.byref(invalid),qk,out.ctypes.data,C.cast(lib.dot_scalar,P))
print('PASS Q8K sums, full signed range, nonfinite rejection and asymmetric correction')

def string(x):
 b=x.encode();return S.pack('<Q',len(b))+b

def fixture(arch):
 dim=ff=256;heads=2;kv=1;hd=128;vocab=32;eps=1e-5;theta=10000.;weights={};descs=[];buf=bytearray();meta=[]
 def m(k,t,val):meta.append(string(k)+S.pack('<I',t)+(string(val) if t==8 else S.pack('<f' if t==6 else '<I',val)))
 tag='llama' if arch=='mistral' else arch
 m('general.architecture',8,tag);m('general.name',8,'Test '+arch);m('general.alignment',4,32)
 if arch=='mistral':m('llama.attention.sliding_window',4,2)
 for k,v in [('embedding_length',dim),('feed_forward_length',ff),('attention.head_count',heads),('attention.head_count_kv',kv),('block_count',1),('context_length',128),('rope.dimension_count',hd)]:m(tag+'.'+k,4,v)
 m(tag+'.attention.layer_norm_rms_epsilon',6,eps);m(tag+'.rope.freq_base',6,theta)
 # String arrays are skipped safely, not interpreted as tokenizer support.
 meta.append(string('tokenizer.ggml.tokens')+S.pack('<IIQ',9,8,vocab)+b''.join(string(str(i)) for i in range(vocab)))
 def put(name,cols,rows,t):
  pad=(-len(buf))%32;buf.extend(b'\0'*pad);off=len(buf)
  if rows==0:
   v=rng.uniform(.9,1.1,cols).astype('<f4');buf.extend(v.tobytes());shape=S.pack('<IQ',1,cols)
  else:
   bsz={0:1,1:1,8:32,12:256,13:256,14:256}[t];a=[]
   for _ in range(rows*cols//bsz):
    b,x=encode(t);buf.extend(b);a.append(x)
   v=np.concatenate(a).reshape(rows,cols);shape=S.pack('<IQQ',2,cols,rows)
  weights[name]=v;descs.append(string(name)+shape+S.pack('<IQ',t,off))
 put('token_embd.weight',dim,vocab,8)
 if arch!='gemma':put('output.weight',dim,vocab,12)
 else:weights['output.weight']=weights['token_embd.weight']
 put('output_norm.weight',dim,0,0)
 for n in ['attn_norm','ffn_norm']:put('blk.0.'+n+'.weight',dim,0,0)
 if arch=='qwen3':
  for n in ['attn_q_norm','attn_k_norm']:put('blk.0.'+n+'.weight',hd,0,0)
 for n,t in [('attn_q',12),('attn_k',13),('attn_v',14),('attn_output',8),('ffn_gate',12),('ffn_up',13),('ffn_down',1)]:put('blk.0.'+n+'.weight',dim,kv*hd if n in ('attn_k','attn_v') else dim,t)
 h=b'GGUF'+S.pack('<IQQ',3,len(descs),len(meta))+b''.join(meta)+b''.join(descs);raw=h+b'\0'*((-len(h))%32)+buf
 # Independent reference, including blockwise Q8 activation quantization only for Q8_0 matrices.
 def aq(x):
  b=x.reshape(-1,32);d=(np.max(np.abs(b),axis=1,keepdims=True)/127).astype(np.float16).astype(np.float32);v=np.divide(b,d,out=np.zeros_like(b),where=d>0);v=np.clip(v,-127,127);return (np.trunc(v+np.where(v>=0,.5,-.5))*d).astype(np.float32).ravel()
 def norm(x,w):return x/np.sqrt(np.mean(x*x,axis=-1,keepdims=True)+eps)*w
 def rope(x,pos):
  a=pos*theta**(-np.arange(0,hd,2,dtype=np.float32)/hd);co=np.cos(a);si=np.sin(a);y=x.copy()
  if arch in ('qwen3','gemma'):y[:,:hd//2]=x[:,:hd//2]*co-x[:,hd//2:]*si;y[:,hd//2:]=x[:,hd//2:]*co+x[:,:hd//2]*si
  else:y[:,::2]=x[:,::2]*co-x[:,1::2]*si;y[:,1::2]=x[:,1::2]*co+x[:,::2]*si
  return y
 w=lambda n:weights['blk.0.'+n+'.weight'];keys=[];vals=[]
 def step(tok,pos):
  x=weights['token_embd.weight'][tok].copy();x*=np.sqrt(dim) if arch=='gemma' else 1;n=norm(x,w('attn_norm'));q=(w('attn_q')@n).reshape(heads,hd);k=(w('attn_k')@n).reshape(kv,hd);v=(w('attn_v')@n).reshape(kv,hd)
  if arch=='qwen3':q=norm(q,w('attn_q_norm'));k=norm(k,w('attn_k_norm'))
  q=rope(q,pos);k=rope(k,pos);keys.append(k);vals.append(v);first=max(0,pos-1) if arch=='mistral' else 0;scores=np.einsum('thd,hd->th',np.repeat(np.array(keys[first:]),heads//kv,axis=1),q)/np.sqrt(hd);a=np.exp(scores-scores.max(axis=0));a/=a.sum(axis=0);att=np.einsum('th,thd->hd',a,np.repeat(np.array(vals[first:]),heads//kv,axis=1));x+=w('attn_output')@aq(att.ravel());n=norm(x,w('ffn_norm'));g=w('ffn_gate')@n;x+=w('ffn_down')@((.5*g*(1+np.tanh(np.sqrt(2/np.pi)*(g+.044715*g**3))) if arch=='gemma' else g/(1+np.exp(-g)))*(w('ffn_up')@n));n=norm(x,weights['output_norm.weight']);return weights['output.weight']@(aq(n) if arch=='gemma' else n)
 return raw,step

for arch in ('qwen3','llama','mistral','gemma'):
 raw,ref=fixture(arch);blob=C.create_string_buffer(raw);gm=C.create_string_buffer(65536);qm=C.create_string_buffer(16384);st=C.create_string_buffer(1024)
 assert lib.gguf_open(gm,blob,len(raw));lib.test_gguf_name.argtypes=[P];lib.test_gguf_name.restype=C.c_char_p;assert lib.test_gguf_name(gm)==('Test '+arch).encode();lib.qw_from_gguf(qm,gm);size=lib.qw_workspace(qm,16);work=C.create_string_buffer(size);assert lib.qw_init(st,qm,16,work,size,C.cast(lib.dot_scalar,P));out=(C.c_float*32)();errors=[];seq=[3,7,12,5];reference=[]
 for pos,tok in enumerate(seq):
  assert lib.qw_step(st,tok,out);expected=ref(tok,pos);err=np.max(np.abs(np.array(out)-expected));errors.append(err);assert err<.035,(arch,err);assert np.argmax(out)==np.argmax(expected),(arch,pos,np.argmax(out),np.argmax(expected));reference.append(np.array(out).copy())
 lib.host_dot.restype=P;assert lib.qw_init(st,qm,16,work,size,lib.host_dot())
 for pos,tok in enumerate(seq):
  assert lib.qw_step(st,tok,out);np.testing.assert_allclose(out,reference[pos],atol=3e-5,rtol=3e-5);assert np.argmax(out)==np.argmax(reference[pos])
 assert not lib.gguf_open(gm,blob,len(raw)-1)
 # Locate the embedding descriptor and corrupt its data offset/type, leaving metadata intact.
 desc=raw.index(string('token_embd.weight'))+len(string('token_embd.weight'));type_at=desc+4+16;offset_at=type_at+4
 for at,data in [(offset_at,S.pack('<Q',2**63)),(offset_at,S.pack('<Q',1)),(type_at,S.pack('<I',99)),(desc+4,S.pack('<Q',255))]:
  corrupt=bytearray(raw);corrupt[at:at+len(data)]=data;assert not lib.gguf_open(gm,C.create_string_buffer(bytes(corrupt)),len(corrupt))
 for n in (0,4,23,100,len(raw)//4):assert not lib.gguf_open(gm,blob,n)
 bad=raw.replace(('llama' if arch=='mistral' else arch).encode(),b'xxxxxx' if arch=='qwen3' else b'xxxxx',1);assert not lib.gguf_open(gm,C.create_string_buffer(bad),len(bad))
 print(f'PASS {arch} mixed native GGUF: 4 sequential logits, greedy 4/4, max absolute error {max(errors):.6f}; truncated/unsupported rejected')
 # Fixture and exact greedy sequence for actual guest acceptance (fresh state).
 assert lib.gguf_open(gm,blob,len(raw));lib.qw_from_gguf(qm,gm);assert lib.qw_init(st,qm,16,work,size,C.cast(lib.dot_scalar,P));assert lib.qw_step(st,3,out);assert lib.qw_step(st,7,out);ids=[]
 for _ in range(4):
  t=int(np.argmax(out));ids.append(t);assert lib.qw_step(st,t,out)
 Path(f'build/{arch}-fixture.gguf').write_bytes(raw);Path(f'build/{arch}-fixture.ids').write_text(' '.join(map(str,ids)))
