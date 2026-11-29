#!/usr/bin/env python3
"""Loopback-only browser controller for aicore.sh; never runs in the guest."""
import argparse
import json
import os
import secrets
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from mac_control import ROOT, STATE, LOG, META
from public_api import Publisher

ASSETS = ROOT / 'tools/devui'
ACTIONS = frozenset(('setup','build','start','stop','restart','rebuild','update-rebuild','status','health','publish','unpublish','load-model','unload-model'))
LAUNCH = frozenset(('start','restart','rebuild','update-rebuild'))


def source_info():
    def read(*args):
        try:
            r=subprocess.run(['git', *args], cwd=ROOT, capture_output=True, text=True, timeout=2)
            return r.stdout.strip() if r.returncode==0 else None
        except (OSError, subprocess.TimeoutExpired): return None
    return {'branch':read('branch','--show-current'),'commit':read('rev-parse','--short','HEAD'),'fetched':read('rev-parse','--short','refs/remotes/origin/dev-latest')}


def tail(path):
    try:
        with path.open('rb') as f:
            f.seek(max(0, f.seek(0, 2) - 32768))
            return f.read().decode('utf-8', errors='replace')
    except FileNotFoundError:
        return ''


def catalog(root=None):
    """List only regular GGUF v3 files within the repository model directory."""
    root=(root or ROOT/'models').resolve()
    models=[]
    if not root.is_dir(): return models
    for folder, dirs, files in os.walk(root, followlinks=False):
        dirs[:]=sorted(d for d in dirs if not (Path(folder)/d).is_symlink())
        for name in sorted(files):
            if not name.lower().endswith('.gguf'): continue
            p=Path(folder)/name
            try:
                if p.is_symlink() or not p.is_file(): continue
                rel=p.relative_to(root).as_posix()
                if len(rel.encode())>512: continue
                with p.open('rb') as f:
                    if f.read(8)!=b'GGUF\x03\x00\x00\x00': continue
                models.append({'id':rel,'bytes':p.stat().st_size})
                if len(models)>=256:return models
            except OSError: continue
    return models


def catalog_payload(value):
    if not isinstance(value,str) or len(value.encode())>512 or '\x00' in value: raise ValueError('Invalid model selection')
    if value=='official': return ''
    root=(ROOT/'models').resolve(); rel=Path(value)
    if rel.is_absolute() or '..' in rel.parts or not value.lower().endswith('.gguf'):raise ValueError('Select a model from models/')
    path=root/rel
    if path.resolve()!=path or not path.is_file():raise ValueError('Model must be a regular file inside models/')
    with path.open('rb') as f:
        if f.read(8)!=b'GGUF\x03\x00\x00\x00':raise ValueError('GGUF v3 required')
    return str(path)


def command(data, port):
    if not isinstance(data, dict) or set(data) - {'action','cores','port','accel','publish','ram_gib','model'}:
        raise ValueError('Unknown request fields')
    a = data.get('action')
    if not isinstance(a, str) or a not in ACTIONS:
        raise ValueError('Unknown action')
    args = [str(ROOT/'aicore.sh'), a]
    if 'publish' in data and (a not in LAUNCH or type(data['publish']) is not bool):
        raise ValueError('Invalid public API option')
    if a in LAUNCH:
        c,p,k = data.get('cores'),data.get('port'),data.get('accel')
        if type(c) is not int or not 1 <= c <= 8 or type(p) is not int or not 1 <= p <= 65535 or p == port or k not in ('hvf','tcg'):
            raise ValueError('Invalid launch configuration (guest and control ports must differ)')
        args += ['--cores',str(c),'--port',str(p),'--accel',k]
        if 'ram_gib' in data:
            ram=data['ram_gib']
            if type(ram) is not int or ram not in (1,2,4,8,16,32,64): raise ValueError('Invalid RAM size')
            args += ['--ram-gib',str(ram)]
        if 'model' in data: args += ['--payload',catalog_payload(data['model'])]
    elif set(data) != {'action'}:
        raise ValueError('Options apply only to start/restart/rebuild/update-rebuild')
    return args


class Control:
    def __init__(self, port, state=STATE, runner=subprocess.run):
        self.port=port; self.state=state; self.runner=runner
        self.token=secrets.token_urlsafe(32); self.lock=threading.Lock(); self.publisher=Publisher()
        self.job=None; self.log=state/'dev-action.log'
        state.mkdir(mode=0o700,exist_ok=True)

    def submit(self,data):
        args=command(data,self.port)
        with self.lock:
            if self.job and self.job['running']:
                return False
            self.job={'action':data['action'],'running':True,'exit_code':None,'started':time.time()}
            self.log.write_text('> '+ ' '.join(args[1:])+'\n')
            threading.Thread(target=self.run,args=(args,data.get('publish',False)),daemon=False).start()
            return True

    def run(self,args,publish=False):
        code=1
        try:
            with self.log.open('ab') as f:
                action=args[1]
                if action=='publish':
                    self.publisher.start(); code=0
                elif action=='unpublish':
                    self.publisher.stop(); code=0
                else:
                    if action in ('stop','restart','rebuild','update-rebuild','unload-model','load-model'): self.publisher.stop()
                    result=self.runner(args,cwd=ROOT,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env={**os.environ,'PYTHONUNBUFFERED':'1'},check=False)
                    code=result.returncode
                    if code==0 and publish:
                        code=1; self.publisher.start(); code=0
                f.write(b'\nAction complete.\n')
        except Exception as e:
            with self.log.open('a') as f: f.write('\nControl error: '+str(e)+'\n')
        finally:
            with self.lock:
                self.job.update(running=False,exit_code=code,finished=time.time())

    def snapshot(self):
        with self.lock:
            job=dict(self.job) if self.job else None
        try:
            raw=json.loads((self.state/'instance.json').read_text())
            instance={k:raw[k] for k in ('cores','port','accel','pid')}
            instance['ram_gib']=raw.get('ram_gib',1)
            payload=raw.get('payload')
            if payload:
                try: instance['model']=Path(payload).resolve().relative_to((ROOT/'models').resolve()).as_posix()
                except ValueError: instance['model']='custom'
            else: instance['model']='official'
        except (OSError,ValueError,KeyError,TypeError): instance=None
        return {'job':job,'instance':instance,'source':source_info(),'public_api':self.publisher.snapshot(),'action_log':tail(self.log),'qemu_log':tail(self.state/'qemu.log')}


class Handler(BaseHTTPRequestHandler):
    server_version='AICoreDev/1'
    def log_message(self,*args): pass
    def response(self,code,body,kind='application/json; charset=utf-8'):
        self.send_response(code); self.send_header('Content-Type',kind)
        self.send_header('Content-Length',str(len(body)))
        self.send_header('Cache-Control','no-store'); self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Referrer-Policy','no-referrer')
        self.send_header('Content-Security-Policy',"default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
        self.end_headers(); self.wfile.write(body)
    def send_json(self,code,value): self.response(code,json.dumps(value).encode())
    def valid_host(self):
        return self.headers.get_all('Host')==[f'127.0.0.1:{self.server.control.port}']
    def do_GET(self):
        if not self.valid_host(): return self.send_json(403,{'error':'Invalid Host'})
        control=self.server.control
        if self.path=='/api/models': return self.send_json(200,{'models':catalog()})
        if self.path=='/api/state':
            # Token also protects against cross-origin request forgery; never log it.
            return self.send_json(200,{**control.snapshot(),'token':control.token})
        files={'/':('index.html','text/html; charset=utf-8'),'/app.js':('app.js','application/javascript; charset=utf-8'),'/style.css':('style.css','text/css; charset=utf-8')}
        if self.path not in files: return self.send_json(404,{'error':'Not found'})
        name,kind=files[self.path]; self.response(200,(ASSETS/name).read_bytes(),kind)
    def do_POST(self):
        c=self.server.control
        if not self.valid_host() or self.headers.get_all('Origin')!=[f'http://127.0.0.1:{c.port}'] or not secrets.compare_digest(self.headers.get('X-AICore-Token','').encode(),c.token.encode()):
            return self.send_json(403,{'error':'Invalid origin or control token'})
        if self.path!='/api/action': return self.send_json(404,{'error':'Not found'})
        if self.headers.get('Content-Type')!='application/json' or self.headers.get('Transfer-Encoding') or len(self.headers.get_all('Content-Length',[]))!=1:
            return self.send_json(400,{'error':'JSON body required'})
        try:
            n=int(self.headers['Content-Length'])
            if not 1<=n<=1024: raise ValueError('Invalid body size')
            self.connection.settimeout(5)
            data=json.loads(self.rfile.read(n))
            if not c.submit(data): return self.send_json(409,{'error':'Another action is running'})
        except (ValueError,TypeError,UnicodeError,OSError) as e: return self.send_json(400,{'error':str(e)})
        self.send_json(202,{'accepted':True})


def server(port,state=STATE,runner=subprocess.run):
    http=ThreadingHTTPServer(('127.0.0.1',port),Handler)
    http.control=Control(http.server_port,state,runner)
    return http


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port',type=int,default=8765,help='host control port, not guest API port')
    p.add_argument('--no-open',action='store_true'); a=p.parse_args()
    if not 1<=a.port<=65535:p.error('port must be 1..65535')
    with server(a.port) as http:
        url=f'http://127.0.0.1:{http.server_port}/'
        print('AICore Mac Dev Control: '+url,flush=True)
        print('Keep this terminal open. Ctrl-C closes control only; the VM is independent.',flush=True)
        if not a.no_open and os.uname().sysname=='Darwin': subprocess.run(['open',url],check=False)
        try: http.serve_forever()
        except KeyboardInterrupt: pass
        finally:
            # Wait for an active lifecycle job before closing its tunnel.
            while (http.control.snapshot()['job'] or {}).get('running'): time.sleep(.2)
            http.control.publisher.stop()

if __name__=='__main__': main()
