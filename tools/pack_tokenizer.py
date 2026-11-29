"""Convert pinned Qwen3 tokenizer data into native ATK1 tables (no runtime Python)."""
import json, struct, sys, unicodedata
from pathlib import Path
from array import array
PAT=r"(?i:'s|'t|'re|'ve|'m|'ll|'d)|[^\r\n\p{L}\p{N}]?\p{L}+|\p{N}| ?[^\s\p{L}\p{N}]+[\r\n]*|\s*[\r\n]+|\s+(?!\S)|\s+"
def pack(source,dest):
    j=json.loads(Path(source).read_text()); m=j['model']; assert m['type']=='BPE' and not m.get('dropout') and not m.get('continuing_subword_prefix') and not m.get('end_of_word_suffix')
    # Fail closed if upstream changes pre-tokenizer; NFC normalization not implemented in guest.
    pre=j['pre_tokenizer']; assert pre['type']=='Sequence'; parts=pre['pretokenizers']; assert len(parts)==2 and parts[0]['type']=='Split' and parts[0]['pattern']['Regex']==PAT and parts[1]['type']=='ByteLevel' and not parts[1]['add_prefix_space'],pre
    vocab=m['vocab']; added={x['content']:x['id'] for x in j['added_tokens']}; allv={**vocab,**added}; n=max(allv.values())+1
    bs=list(range(33,127))+list(range(161,173))+list(range(174,256)); cs=bs[:]; extra=0
    for b in range(256):
        if b not in bs:bs.append(b);cs.append(256+extra);extra+=1
    enc=dict(zip(bs,map(chr,cs))); dec={v:k for k,v in enc.items()}; values=[b'']*n
    for s,i in vocab.items(): values[i]=bytes(dec[c] for c in s)
    for s,i in added.items():values[i]=s.encode()
    merges=[]
    for rank,p in enumerate(m['merges']):
        a,b=p.split(' ') if isinstance(p,str) else p;merges.append((vocab[a],vocab[b],rank,vocab[a+b]))
    merges.sort();ranges=[]
    for c in range(0x110000):
        ch=chr(c);k=1 if unicodedata.category(ch).startswith('L') else 2 if unicodedata.category(ch).startswith('N') else 3 if ch.isspace() and not 0x1c<=c<=0x1f else 0
        if k:
            if ranges and ranges[-1][2]==k and ranges[-1][1]==c-1:ranges[-1][1]=c
            else:ranges.append([c,c,k])
    offsets=[0]
    for b in values:offsets.append(offsets[-1]+len(b))
    ints=[vocab[enc[b]] for b in range(256)]+offsets+[x for row in merges for x in row]+[x for row in ranges for x in row]
    data=struct.pack('<%dI'%len(ints),*ints)+b''.join(values)
    hdr=struct.pack('<8I',0x314b5441,32+len(data),n,len(merges),len(ranges),added['<|im_start|>'],added['<|im_end|>'],added['<|endoftext|>'])
    Path(dest).write_bytes(hdr+data)
if __name__=='__main__':pack(*sys.argv[1:])
