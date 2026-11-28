"""Opt-in, host-only HTTPS tunnel gateway. Never expose Dev Control or guest admin."""
import http.client
import json
import secrets
import shutil
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit

import mac_control as mac


class Gateway(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *args): pass  # no prompts or credentials in logs
    def setup(self):
        super().setup()
        self.connection.settimeout(15)
    def error_json(self, code, message):
        body = json.dumps({'error': {'message': message}}).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Connection', 'close')
        if code == 401: self.send_header('WWW-Authenticate', 'Bearer')
        if code == 429: self.send_header('Retry-After', '2')
        self.end_headers(); self.wfile.write(body)
        self.close_connection = True
    def do_GET(self): self.forward()
    def do_POST(self): self.forward()
    def forward(self):
        self.close_connection = True
        s = self.server
        if self.headers.get_all('Authorization') is None or len(self.headers.get_all('Authorization')) != 1 or not secrets.compare_digest(self.headers['Authorization'].encode(), ('Bearer '+s.key).encode()):
            return self.error_json(401, 'Valid API key required')
        if (self.command, self.path) not in {('GET','/v1/models'), ('POST','/v1/chat/completions')}:
            return self.error_json(404, 'Public API route not available')
        if self.headers.get('Transfer-Encoding') or self.headers.get('Expect'):
            return self.error_json(400, 'Fixed Content-Length required')
        lengths = self.headers.get_all('Content-Length', [])
        body = None
        if self.command == 'POST':
            if len(lengths)!=1 or not lengths[0].isascii() or not lengths[0].isdigit() or len(lengths[0])>5:
                return self.error_json(400, 'Invalid Content-Length')
            n = int(lengths[0])
            if not 1 <= n <= 3072: return self.error_json(413, 'Request too large')
            if self.headers.get_content_type()!='application/json': return self.error_json(400, 'JSON required')
            body = self.rfile.read(n)
            if len(body)!=n: return self.error_json(400, 'Incomplete body')
        elif lengths and lengths != ['0']:
            return self.error_json(400, 'GET body not supported')
        if not s.slot.acquire(blocking=False): return self.error_json(429, 'AICore is busy; retry later')
        conn = None; sent = False
        try:
            if not s.enabled or not s.verify(): return self.error_json(503, 'Guest is not available; publish again after restart')
            conn = http.client.HTTPConnection('127.0.0.1', s.guest_port, timeout=1800)
            conn.request(self.command,self.path,body=body,headers={'Connection':'close','Content-Type':'application/json'})
            res = conn.getresponse()
            kind = res.getheader('Content-Type','').split(';')[0].strip()
            if kind not in ('application/json','text/event-stream'): return self.error_json(502,'Unexpected guest response')
            self.send_response(res.status)
            self.send_header('Content-Type', kind+'; charset=utf-8')
            self.send_header('Cache-Control','no-store')
            self.send_header('X-Content-Type-Options','nosniff')
            self.send_header('X-Accel-Buffering','no')
            self.send_header('Transfer-Encoding','chunked')
            self.send_header('Connection','close'); self.end_headers(); sent=True
            while s.enabled:
                chunk = res.read1(4096)
                if not chunk:
                    if res.length not in (None,0): raise OSError('Incomplete upstream response')
                    self.wfile.write(b'0\r\n\r\n'); self.wfile.flush(); break
                self.wfile.write(f'{len(chunk):x}\r\n'.encode()+chunk+b'\r\n'); self.wfile.flush()
        except (OSError, http.client.HTTPException, ValueError):
            if not sent:
                try: self.error_json(502,'Guest API unavailable')
                except OSError: pass
        finally:
            if conn: conn.close()
            s.slot.release()


def gateway(port, key, verify):
    server = ThreadingHTTPServer(('127.0.0.1',0),Gateway)
    server.guest_port=port; server.key=key; server.verify=verify
    server.slot=threading.Lock(); server.enabled=True
    return server


class Publisher:
    def __init__(self):
        self.server=None; self.agent=None; self.thread=None; self.log=None; self.url=None
        self.guard=threading.RLock()
    def snapshot(self):
        if not self.guard.acquire(blocking=False): return {'active':False,'starting':True}
        try:
            if self.agent is None or self.agent.poll() is not None or not self.url:
                return {'active':False}
            return {'active':True,'url':self.url,'base_url':self.url+'/v1','api_key':self.server.key}
        finally: self.guard.release()
    def stop(self):
        with self.guard:
            self.url=None
            if self.server: self.server.enabled=False
            if self.agent:
                if self.agent.poll() is None:
                    self.agent.terminate()
                    try: self.agent.wait(timeout=5)
                    except subprocess.TimeoutExpired: self.agent.kill(); self.agent.wait()
                self.agent=None
            if self.server:
                self.server.shutdown(); self.server.server_close(); self.server=None
            if self.thread: self.thread.join(timeout=2); self.thread=None
            if self.log: self.log.close(); self.log=None
    def start(self):
        if not shutil.which('ngrok'): raise RuntimeError('Install ngrok and configure its authtoken first (see RUN-MAC.md).')
        self.stop()
        with mac.locked():
            guest=mac.current()
            if not guest: raise RuntimeError('Start AICore OS first.')
            # Wait for actual native TCP and model readiness; QMP alone is insufficient.
            until=time.monotonic()+45
            while True:
                c=http.client.HTTPConnection('127.0.0.1',guest['port'],timeout=3)
                try:
                    c.request('GET','/health',headers={'Connection':'close'})
                    r=c.getresponse(); h=json.loads(r.read(16384))
                    if r.status==200 and h.get('transport')=='native-tcp' and h.get('selftests') and h.get('chat_ready'): break
                except (OSError,ValueError,http.client.HTTPException): pass
                finally: c.close()
                if time.monotonic()>=until: raise RuntimeError('Guest native TCP / model not ready. Public API not opened.')
                time.sleep(1)
        def verify():
            try:
                s=mac.read_state()
                if not s or any(s.get(k)!=guest[k] for k in ('pid','name','socket','port')): return False
                with mac.Qmp(s) as q: return bool(q.call('query-status')['running'])
            except (OSError,ValueError,KeyError,RuntimeError): return False
        with self.guard:
            try:
                self.server=gateway(guest['port'],'aicore-'+secrets.token_urlsafe(32),verify)
                self.thread=threading.Thread(target=self.server.serve_forever,daemon=True); self.thread.start()
                self.log=tempfile.TemporaryFile(mode='w+b')
                self.agent=subprocess.Popen(['ngrok','http',f'http://127.0.0.1:{self.server.server_port}','--inspect=false','--log=stdout','--log-format=json'],stdin=subprocess.DEVNULL,stdout=self.log,stderr=subprocess.STDOUT)
                until=time.monotonic()+25
                while time.monotonic()<until:
                    # pread avoids moving the file position used by ngrok's stdout.
                    import os
                    for line in os.pread(self.log.fileno(),65536,0).splitlines():
                        try: d=json.loads(line); u=urlsplit(d.get('url',''))
                        except (ValueError,TypeError): continue
                        if d.get('msg')=='started tunnel' and u.scheme=='https' and u.hostname and not u.username and not u.password and not u.path and not u.query and not u.fragment:
                            self.url=u.geturl(); return
                    if self.agent.poll() is not None: break
                    time.sleep(.25)
                raise RuntimeError('ngrok did not report an HTTPS endpoint; verify login/authtoken and agent configuration.')
            except BaseException:
                self.stop(); raise
