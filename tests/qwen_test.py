"""Independent numpy Q8 reference against the freestanding C runtime."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import ctypes as C, numpy as np
from pathlib import Path
from pack import pack,quant
rng=np.random.default_rng(1729); d=32; ff=32; heads=2; kv=1; hd=16; layers=2; vocab=32; cfg=(d,ff,heads,kv,hd,layers,vocab)
weights={}
def get(k):
    if k in weights:return weights[k]
    if k=='model.embed_tokens.weight': shape=(vocab,d)
    elif k=='model.norm.weight' or k.endswith('layernorm.weight'): shape=(d,)
    elif k.endswith('_norm.weight'):shape=(hd,)
    elif k.endswith(('k_proj.weight','v_proj.weight')):shape=(kv*hd,d)
    else:shape=(d,d)
    a=(rng.normal(1,.06,shape) if len(shape)==1 else rng.normal(0,.12,shape)).astype(np.float32);weights[k]=a;return a
pack('build/fixture.aqw',cfg,get)
def dq(a):
    raw=np.frombuffer(quant(a),dtype=np.uint8).reshape(-1,34);sc=raw[:,:2].copy().view('<f2').astype(np.float32);return (raw[:,2:].view('i1')*sc).reshape(a.shape)
W={k:(dq(a) if a.ndim==2 else a) for k,a in weights.items()}
def mv(k,x):return W[k]@dq(x)
def norm(x,w):return x/np.sqrt(np.mean(x*x)+1e-6)*w
def rotate(x,pos):
    a=pos*(1000000.**(-np.arange(0,hd,2)/hd));z=x.copy();z[:,:hd//2]=x[:,:hd//2]*np.cos(a)-x[:,hd//2:]*np.sin(a);z[:,hd//2:]=x[:,hd//2:]*np.cos(a)+x[:,:hd//2]*np.sin(a);return z
keys=[[] for _ in range(layers)];vals=[[] for _ in range(layers)]
def forward(t,pos):
    x=W['model.embed_tokens.weight'][t].copy()
    for i in range(layers):
        p=f'model.layers.{i}.';n=norm(x,W[p+'input_layernorm.weight']);q=mv(p+'self_attn.q_proj.weight',n).reshape(heads,hd);k=mv(p+'self_attn.k_proj.weight',n).reshape(kv,hd);v=mv(p+'self_attn.v_proj.weight',n).reshape(kv,hd)
        q=rotate(np.stack([norm(a,W[p+'self_attn.q_norm.weight']) for a in q]),pos);k=rotate(np.stack([norm(a,W[p+'self_attn.k_norm.weight']) for a in k]),pos);keys[i].append(k);vals[i].append(v);K=np.array(keys[i]);V=np.array(vals[i]);att=[]
        for h in range(heads):
            kh=h//(heads//kv);score=K[:,kh,:]@q[h]/np.sqrt(hd);a=np.exp(score-score.max());att.append((a/a.sum())@V[:,kh,:])
        x+=mv(p+'self_attn.o_proj.weight',np.array(att).reshape(-1));n=norm(x,W[p+'post_attention_layernorm.weight']);g=mv(p+'mlp.gate_proj.weight',n);u=mv(p+'mlp.up_proj.weight',n);x+=mv(p+'mlp.down_proj.weight',g/(1+np.exp(-g))*u)
    return mv('model.embed_tokens.weight',norm(x,W['model.norm.weight']))
lib=C.CDLL(str(Path('build/libqw.so').resolve())); P=C.c_void_p
for name,args,res in [('qw_open',[P,P,C.c_size_t],C.c_int),('qw_workspace',[P,C.c_uint],C.c_size_t),('qw_init',[P,P,C.c_uint,P,C.c_size_t,P],C.c_int),('qw_step',[P,C.c_uint,P],C.c_int)]:
    f=getattr(lib,name);f.argtypes=args;f.restype=res
raw=Path('build/fixture.aqw').read_bytes();model=C.create_string_buffer(16384);blob=C.create_string_buffer(raw);assert lib.qw_open(model,blob,len(raw));assert not lib.qw_open(model,blob,len(raw)-1);assert lib.qw_open(model,blob,len(raw));size=lib.qw_workspace(model,8);work=C.create_string_buffer(size);state=C.create_string_buffer(1024);assert lib.qw_init(state,model,8,work,size,C.cast(lib.dot_scalar,P));out=(C.c_float*vocab)();errors=[];expected=[]
for i,t in enumerate([3,7,12,5]):
    assert lib.qw_step(state,t,out);ref=forward(t,i);err=float(np.max(np.abs(np.array(out)-ref)));errors.append(err);expected.append(np.array(out).tolist());assert err<.012,(i,err);assert np.argmax(out)==np.argmax(ref),(i,np.argmax(out),np.argmax(ref))
assert not lib.qw_step(state,100,out)
print('PASS Qwen-shaped 2-layer Q8 synthetic model, 4 sequential tokens; greedy 4/4; max logits error %.8f'%max(errors))
print('PASS truncated model and invalid token rejected')
lib.host_dot.restype=P
assert lib.qw_init(state,model,8,work,size,lib.host_dot())
for t,ex in zip([3,7,12,5],expected):
    assert lib.qw_step(state,t,out)
    assert np.array_equal(np.array(out),np.array(ex,dtype=np.float32))
print('PASS selected CPU SIMD backend matches scalar full logits bit-exact')

class Profile(C.Structure):
    _fields_=[('qkv',C.c_uint64),('attention',C.c_uint64),('output',C.c_uint64),('ffn',C.c_uint64),('logits',C.c_uint64),('steps',C.c_uint)]
lib.test_profile_attach.argtypes=[P,P]
profile=Profile();assert lib.qw_init(state,model,8,work,size,C.cast(lib.dot_scalar,P));lib.test_profile_attach(state,C.byref(profile))
for token,ex in zip([3,7,12,5],expected):
    assert lib.qw_step(state,token,out)
    assert np.array_equal(np.array(out),np.array(ex,dtype=np.float32))
assert (profile.steps,profile.qkv,profile.attention,profile.output,profile.ffn,profile.logits)==(4,8,8,8,8,4),tuple(getattr(profile,n) for n,_ in profile._fields_)
print('PASS opt-in phase profiler counts and full logits parity')

# Exercise cached scales/correction on every supported backend, including -128
# and half subnormals. Compare against independent per-row scalar execution.
lib.q8_row.argtypes=[P,P,C.c_size_t,P];lib.q8_row.restype=C.c_float
lib.q8_matvec_local.argtypes=[P,P,P,C.c_size_t,C.c_size_t,P]
backends=[C.cast(lib.dot_scalar,P)]
if lib.host_dot()!=backends[0].value:
    backends.append(C.cast(lib.dot_avx2,P))
if lib.host_dot()==C.cast(lib.dot_vnni,P).value:
    backends.append(C.cast(lib.dot_vnni,P))
for blocks in (1,64,1024,1025):
    rows=7
    def matrix(n):
        raw=rng.integers(0,256,(n,34),dtype=np.uint8)
        scales=rng.choice(np.array([0,1,1023,0x0400,0x2500,0x3c00,0x7bff,0xbc00],dtype='<u2'),n)
        raw[:,:2]=scales.view(np.uint8).reshape(-1,2)
        raw[:,2]=128
        return C.create_string_buffer(raw.tobytes())
    w=matrix(rows*blocks);x=matrix(blocks)
    expected_rows=(C.c_float*rows)(*[lib.q8_row(C.byref(w,r*blocks*34),x,blocks,backends[0]) for r in range(rows)])
    actual=(C.c_float*rows)()
    for backend in backends:
        lib.q8_matvec_local(w,x,actual,rows,blocks*32,backend)
        assert bytes(actual)==bytes(expected_rows),(blocks,backend.value)
print('PASS optimized matrix vs scalar row: full signed bytes, half subnormal scales, scratch boundary and fallback')
# Longer sequence to cover attention at nonzero positions and cached RoPE.
seq=[int(t) for t in rng.integers(0,vocab,128)]
long_size=lib.qw_workspace(model,len(seq));long_work=C.create_string_buffer(long_size)
assert lib.qw_init(state,model,len(seq),long_work,long_size,backends[0])
long_ref=[]
for t in seq:
    assert lib.qw_step(state,t,out);long_ref.append(bytes(out))
for backend in backends[1:]:
    assert lib.qw_init(state,model,len(seq),long_work,long_size,backend)
    for t,ref in zip(seq,long_ref):
        assert lib.qw_step(state,t,out) and bytes(out)==ref
print('PASS 128-step full-logit parity across supported CPU backends')
# Export the synthetic fixture for guest selftest, no real Qwen weights.
with open('ai/transformer/qw_fixture.h','w') as f:
    f.write('static const unsigned char qw_fixture[] __attribute__((aligned(4)))={\n')
    for i in range(0,len(raw),24):f.write(','.join(str(x) for x in raw[i:i+24])+',\n')
    f.write('};\nstatic const float qw_expected[4][32]={\n')
    for r in expected:f.write('{'+','.join(f'{x:.9e}f' for x in r)+'},\n')
    f.write('};\n')

# Cooperative cancellation must interrupt a token before committing its position,
# and a fresh init must clear the callback so later requests work.
lib.test_qwen_cancel.argtypes=[P,P]
assert lib.qw_init(state,model,8,work,size,C.cast(lib.dot_scalar,P))
calls=C.c_uint(0);lib.test_qwen_cancel(state,C.byref(calls))
assert not lib.qw_step(state,3,out) and calls.value==1
assert lib.qw_init(state,model,8,work,size,C.cast(lib.dot_scalar,P))
assert lib.qw_step(state,3,out)
print('PASS cooperative cancellation and subsequent request reinitialization')
