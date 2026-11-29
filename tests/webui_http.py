"""Verify the embedded page is served verbatim by a running guest."""
import hashlib,base64,re,http.client
from pathlib import Path

def check_webui(port):
    expected=Path('webui/index.html').read_bytes()
    for path in ('/','/index.html'):
        c=http.client.HTTPConnection('127.0.0.1',port,timeout=15)
        try:
            c.request('GET',path);r=c.getresponse();data=r.read()
            assert r.status==200 and r.getheader('Content-Type')=='text/html; charset=utf-8'
            assert data==expected,(len(data),len(expected))
            assert int(r.getheader('Content-Length'))==len(data)
            csp=r.getheader('Content-Security-Policy');script=re.search(rb'<script>(.*?)</script>',data,re.S).group(1)
            assert "'sha256-"+base64.b64encode(hashlib.sha256(script).digest()).decode()+"'" in csp
            assert "connect-src 'self'" in csp and "frame-ancestors 'none'" in csp
        finally:c.close()
    print('PASS embedded WebUI byte-for-byte, MIME, Content-Length and CSP')
