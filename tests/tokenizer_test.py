"""Synthetic tests offline; optional exact Qwen3 reference checks with pinned tokenizer."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import ctypes as C, json, subprocess, sys
from pathlib import Path
from pack_tokenizer import pack, PAT
from array import array
B=Path('build');B.mkdir(exist_ok=True)
subprocess.run(['gcc','-O2','-shared','-fPIC','-Iarch','-Ikernel/scheduler','-Iai/tensor','-Iai/transformer','-Iai/tokenizer','-Iservices/http','ai/tokenizer/tokenizer.c','-o',str(B/'libtok.so')],check=True)
lib=C.CDLL(str((B/'libtok.so').resolve()));P=C.c_void_p;U=C.c_uint
for name,args in [('tok_open',[P,P,C.c_size_t]),('tok_encode',[P,C.c_char_p,P,U]),('tok_chat',[P,C.c_char_p,P,U]),('tok_decode',[P,P,U,P,U])]:
    f=getattr(lib,name);f.argtypes=args;f.restype=C.c_int

class Decoder(C.Structure):
    _fields_=[('pending',C.c_ubyte*4),('n',U)]
lib.tok_decode_part.argtypes=[P,P,U,C.c_int,P,U];lib.tok_decode_part.restype=C.c_int
def stream_decode(t,seq):
    d=Decoder();out=[]
    for x,final in [(x,0) for x in seq]+[(0,1)]:
        b=C.create_string_buffer(8192);n=lib.tok_decode_part(t,C.byref(d),x,final,b,len(b));assert n>=0
        out.append(b.value.decode('utf-8'))
    return out

def load(path):
    raw=Path(path).read_bytes();buf=C.create_string_buffer(raw);t=C.create_string_buffer(128);assert not lib.tok_open(t,buf,31);assert lib.tok_open(t,buf,len(raw));return t,buf

def ids(t,s,chat=False):
    out=(U*1024)();n=(lib.tok_chat if chat else lib.tok_encode)(t,s.encode(),out,len(out));assert n>=0,s;return list(out[:n])
def decode(t,seq):
    b=C.create_string_buffer(8192);a=(U*len(seq))(*seq);n=lib.tok_decode(t,a,len(a),b,len(b));assert n>=0;return b.value.decode()
if len(sys.argv)>1:
    from transformers import AutoTokenizer
    path=Path(sys.argv[1]);pack(path/'tokenizer.json',B/'reference.atk');t,buf=load(B/'reference.atk');ref=AutoTokenizer.from_pretrained(path,local_files_only=True,trust_remote_code=False)
    corpus=['AI là gì?','Thủ đô Việt Nam là gì?','What is 2 + 2?',"We're here, isn't it?",'  spaces   and\n\nnewlines','中文测试。','Hello 😀 café','1234567890','abc\r\n\tdef','Xin chào!\nHôm nay thế nào?']
    for text in corpus:
        a=ids(t,text);b=ref.encode(text,add_special_tokens=False);assert a==b,(text,a,b);assert decode(t,a)==ref.decode(b,skip_special_tokens=True),(text,a)
        a=ids(t,text,True);b=ref.encode(ref.apply_chat_template([{'role':'user','content':text}],tokenize=False,add_generation_prompt=True,enable_thinking=False),add_special_tokens=False);assert a==b,(text,a,b)
    print(f'PASS official Qwen3 native tokenizer and chat-template parity: {len(corpus)} prompts')
else:
    bs=list(range(33,127))+list(range(161,173))+list(range(174,256));cs=bs[:];extra=0
    for b in range(256):
        if b not in bs:bs.append(b);cs.append(256+extra);extra+=1
    enc=dict(zip(bs,map(chr,cs)));vocab={enc[b]:b for b in range(256)};pairs=[('a','b'),('ab','c'),('a','a'),('a','Ġ'),('Ġ','a'),('1','2')];
    for a,b in pairs:vocab[a+b]=len(vocab)
    special=['<|im_start|>','<|im_end|>','<|endoftext|>','<think>','</think>'];added=[{'content':s,'id':len(vocab)+i} for i,s in enumerate(special)]
    j={'model':{'type':'BPE','vocab':vocab,'merges':pairs},'added_tokens':added,'pre_tokenizer':{'type':'Sequence','pretokenizers':[{'type':'Split','pattern':{'Regex':PAT}},{'type':'ByteLevel','add_prefix_space':False}]}}
    (B/'synthetic-tokenizer.json').write_text(json.dumps(j));pack(B/'synthetic-tokenizer.json',B/'synthetic.atk');t,buf=load(B/'synthetic.atk')
    assert ids(t,'abc')==[257];assert ids(t,'aaa')==[258,97];assert ids(t,'12')==[49,50];assert ids(t,' a')==[260]
    for s in ['AI là gì?', '中文😀', 'abc abc\n  123', "We're ready",'café']:
        assert decode(t,ids(t,s))==s
        a=ids(t,s,True);assert a[0]==262 and a.count(262)==2 and a.count(263)==1 and 265 in a and 266 in a
    out=(U*10)();assert lib.tok_encode(t,b'\xff',out,10)<0;assert lib.tok_encode(t,b'abc abc',out,1)<0
    assert decode(t,[0,0xf0])=='\ufffd\ufffd'
    for seq in ([0xe1,0xba,0xbf],[0xf0,0x9f,0x98,0x80],[0xf0,65,66],[0,0xe2,0x82],[0xc0,0xaf],[0xe1,263,0xba,0xbf]):
        assert ''.join(stream_decode(t,seq))==decode(t,seq),seq
    assert stream_decode(t,[0xe1,0xba,0xbf])==['','','ế','']
    assert stream_decode(t,[0xf0,0x9f,0x98,0x80])==['','','','😀','']
    print('PASS incremental UTF-8: split Vietnamese, emoji, malformed bytes, stop tokens and final flush')
    print('PASS synthetic BPE ranks, pre-token boundaries, Vietnamese/Chinese/emoji byte roundtrip, chat template, invalid UTF-8 and capacity checks')
