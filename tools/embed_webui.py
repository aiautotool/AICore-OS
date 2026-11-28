#!/usr/bin/env python3
"""Convert the self-contained management page to a freestanding C header."""
import base64, hashlib, json, re, sys
from pathlib import Path
source=Path(sys.argv[1]).read_text(encoding='utf-8')
def digest(tag):
    matches=re.findall(r'<'+tag+r'>(.*?)</'+tag+r'>',source,re.S)
    if len(matches)!=1: raise ValueError('Expected one inline '+tag)
    return base64.b64encode(hashlib.sha256(matches[0].encode()).digest()).decode()
# Style attributes are needed for live memory bar widths; scripts are hash-pinned.
csp="default-src 'none'; script-src 'sha256-"+digest('script')+"'; style-src 'sha256-"+digest('style')+"' 'unsafe-inline'; style-src-attr 'unsafe-inline'; connect-src 'self'; img-src data:; base-uri 'none'; form-action 'none'; frame-ancestors 'none'"
# C string literal lines. JSON's escaping is valid for the page's UTF-8 text.
output='/* Generated from webui/index.html; do not edit. */\nstatic const char webui_page[] =\n'+'\n'.join(json.dumps(line,ensure_ascii=False) for line in source.splitlines(keepends=True))+';\nstatic const char webui_csp[] = '+json.dumps(csp)+';\n'
Path(sys.argv[2]).write_text(output,encoding='utf-8')
