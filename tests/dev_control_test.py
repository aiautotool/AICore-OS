#!/usr/bin/env python3
"""Exercise the actual loopback HTTP controller with a deterministic command runner."""
import http.client
import json
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import dev_control as d

class DevTest(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.state=Path(self.tmp.name)
        self.enter=threading.Event();self.release=threading.Event();self.calls=[]
        def runner(args,**kw):
            self.calls.append(args);kw['stdout'].write(b'build output\n');kw['stdout'].flush();self.enter.set()
            self.release.wait(3);return subprocess.CompletedProcess(args,0 if args[1]!='health' else 1)
        self.http=d.server(0,self.state,runner);self.port=self.http.server_port
        self.t=threading.Thread(target=self.http.serve_forever,daemon=True);self.t.start()
        self.origin=f'http://127.0.0.1:{self.port}'
        self.token=self.request('GET','/api/state')[1]['token']
    def tearDown(self):
        self.release.set()
        self.http.shutdown();self.http.server_close();self.t.join()
        for _ in range(100):
            if not (self.http.control.snapshot()['job'] or {}).get('running'):break
            time.sleep(.01)
        self.tmp.cleanup()
    def request(self,method,path,data=None,headers=None):
        c=http.client.HTTPConnection('127.0.0.1',self.port,timeout=3)
        try:
            c.request(method,path,body=None if data is None else json.dumps(data),headers=headers or {})
            r=c.getresponse();body=r.read();kind=r.getheader('Content-Type');self.assertEqual(int(r.getheader('Content-Length')),len(body));return r.status,json.loads(body) if kind.startswith('application/json') else body,r.headers
        finally:c.close()
    def post(self,data,**overrides):
        h={'Origin':self.origin,'X-AICore-Token':self.token,'Content-Type':'application/json'};h.update(overrides)
        return self.request('POST','/api/action',data,h)
    def wait_job(self):
        for _ in range(100):
            s=self.request('GET','/api/state')[1]
            if not s['job']['running']:return s
            time.sleep(.02)
        self.fail('job not finished')
    def test_assets_and_security(self):
        for url,marker in [('/',b'Update & Rebuild'),('/app.js',b'/api/action'),('/style.css',b'--accent')]:
            status,body,h=self.request('GET',url);self.assertEqual(status,200);self.assertIn(marker,body);self.assertIn("frame-ancestors 'none'",h['Content-Security-Policy']);self.assertIsNone(h.get('Access-Control-Allow-Origin'))
        self.assertEqual(self.request('GET','/api/state',headers={'Host':'evil.test'})[0],403)
        self.assertEqual(self.post({'action':'stop'},Origin='https://evil.test')[0],403)
        self.assertEqual(self.post({'action':'stop'},**{'X-AICore-Token':'wrong'})[0],403)
        self.assertEqual(self.post({'action':'stop'},Origin='null')[0],403)
        self.assertEqual(self.post({'action':'stop'},**{'Content-Type':'text/plain'})[0],400)
        for data in [{'action':'rm -rf /'},{'action':'start','cores':4,'port':self.port,'accel':'hvf'},{'action':'start','cores':'4;cmd','port':8080,'accel':'hvf'},{'action':'build','extra':'cmd'},{'action':'start','cores':True,'port':8080,'accel':'hvf'},{'action':'status','extra':'x'*1024}]: self.assertEqual(self.post(data)[0],400,data)
        self.assertEqual(self.calls,[])
    def test_async_single_job_and_logs(self):
        self.assertEqual(self.post({'action':'rebuild','cores':4,'port':8080,'accel':'hvf'})[0],202)
        self.assertTrue(self.enter.wait(1));s=self.request('GET','/api/state')[1];self.assertTrue(s['job']['running']);self.assertIn('build output',s['action_log'])
        self.assertEqual(self.post({'action':'stop'})[0],409)
        self.release.set();s=self.wait_job();self.assertEqual(s['job']['exit_code'],0)
        self.assertEqual(self.calls[0],[str(d.ROOT/'aicore.sh'),'rebuild','--cores','4','--port','8080','--accel','hvf'])
        self.assertEqual(self.post({'action':'health'})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],1)
        self.assertEqual(self.post({'action':'stop'})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],0)
    def test_update_rebuild_action(self):
        self.release.set()
        self.assertEqual(self.post({'action':'update-rebuild','cores':4,'port':8080,'accel':'hvf'})[0],202)
        self.assertEqual(self.wait_job()['job']['exit_code'],0)
        self.assertEqual(self.calls[0],[str(d.ROOT/'aicore.sh'),'update-rebuild','--cores','4','--port','8080','--accel','hvf'])
    def test_publish_actions(self):
        from unittest.mock import Mock
        pub=Mock();pub.snapshot.return_value={'active':False};self.http.control.publisher=pub
        self.assertEqual(self.post({'action':'publish'})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],0);pub.start.assert_called_once()
        self.assertEqual(self.post({'action':'unpublish'})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],0);pub.stop.assert_called_once()
        self.assertEqual(self.post({'action':'rebuild','cores':4,'port':8080,'accel':'hvf','publish':'yes'})[0],400)
        self.release.set();pub.start.side_effect=RuntimeError('no tunnel')
        self.assertEqual(self.post({'action':'rebuild','cores':4,'port':8080,'accel':'hvf','publish':True})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],1)
        self.assertIn('no tunnel',self.wait_job()['action_log'])
        self.assertEqual(self.calls[-1],[str(d.ROOT/'aicore.sh'),'rebuild','--cores','4','--port','8080','--accel','hvf'])
    def test_ram_validation(self):
        for bad in (0,3,65,True,'8'):
            self.assertEqual(self.post({'action':'rebuild','cores':4,'port':8080,'accel':'hvf','ram_gib':bad})[0],400)
        for ram in (1,2,4,8,16,32,64):
            args=d.command({'action':'rebuild','cores':4,'port':8080,'accel':'hvf','ram_gib':ram},self.port)
            self.assertEqual(args[-2:],['--ram-gib',str(ram)])
    def test_model_catalog_and_actions(self):
        from unittest.mock import patch
        root=self.state/'repo'; models=root/'models';models.mkdir(parents=True)
        (models/'good.gguf').write_bytes(b'GGUF\x03\x00\x00\x00'+bytes(16))
        (models/'bad.gguf').write_bytes(b'bad'); (models/'link.gguf').symlink_to(models/'good.gguf')
        with patch.object(d,'ROOT',root):
            self.assertEqual(self.request('GET','/api/models')[1]['models'],[{'id':'good.gguf','bytes':24}])
            base={'action':'restart','cores':4,'port':8080,'accel':'hvf'}
            for value in ('../good.gguf','bad.gguf','link.gguf','/tmp/model.gguf'):
                self.assertEqual(self.post(dict(base,model=value))[0],400)
            self.assertEqual(d.command(dict(base,model='official'),self.port)[-2:],['--payload',''])
            self.assertEqual(d.command(dict(base,model='good.gguf'),self.port)[-2:],['--payload',str(models/'good.gguf')])
            self.assertEqual(self.post({'action':'stop','model':'good.gguf'})[0],400)
            self.release.set()
            for action in ('load-model','unload-model'):
                self.assertEqual(self.post({'action':action})[0],202);self.assertEqual(self.wait_job()['job']['exit_code'],0)
    def test_metadata_minimization(self):
        (self.state/'instance.json').write_text(json.dumps({'pid':42,'cores':8,'port':8080,'accel':'hvf','socket':'private','name':'secret','payload':'private'}))
        s=self.request('GET','/api/state')[1];self.assertEqual(s['instance'],{'pid':42,'cores':8,'port':8080,'accel':'hvf','ram_gib':1,'model':'custom'})
        (self.state/'qemu.log').write_text('a'*40000);self.assertEqual(len(self.request('GET','/api/state')[1]['qemu_log']),32768)

if __name__=='__main__':unittest.main(verbosity=2)
