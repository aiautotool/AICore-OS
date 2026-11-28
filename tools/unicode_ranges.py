"""Generate the same letter/number/whitespace ranges as pack_tokenizer.py."""
import sys, unicodedata
from pathlib import Path
ranges=[]
for c in range(0x110000):
    ch=chr(c); k=1 if unicodedata.category(ch).startswith('L') else 2 if unicodedata.category(ch).startswith('N') else 3 if ch.isspace() and not 0x1c<=c<=0x1f else 0
    if k:
        if ranges and ranges[-1][2]==k and ranges[-1][1]==c-1:ranges[-1][1]=c
        else:ranges.append([c,c,k])
Path(sys.argv[1]).write_text('static const uint64_t unicode_ranges[]={\n'+',\n'.join(hex(a|(b<<21)|(k<<42))+'ull' for a,b,k in ranges)+'\n};\n')
