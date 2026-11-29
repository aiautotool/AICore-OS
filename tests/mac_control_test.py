#!/usr/bin/env python3
"""Host-only controller acceptance with a mock QMP peer, not a real HVF VM."""
import contextlib
import json
import os
import socket
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import mac_control as m

FAKE = '''import json,socket,sys
p,name=sys.argv[1:];s=socket.socket(socket.AF_UNIX);s.bind(p);s.listen()
while True:
 c,_=s.accept()
 with c,c.makefile('rwb') as f:
  def send(d): f.write(json.dumps(d).encode()+b'\\n');f.flush()
  send({'QMP':{}})
  for line in f:
   x=json.loads(line);cmd=x['execute'];r={}
   if cmd=='query-name':r={'name':name}
   elif cmd=='query-status':r={'running':True}
   send({'return':r,'id':x['id']})
   if cmd=='quit':sys.exit(0)
'''

class ControlTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.state = self.root/'state'; self.state.mkdir()
        self.elf = self.root/'aicore.elf'; self.elf.write_bytes(b'ELF')
        self.payload = self.root/'model.ram'; self.payload.write_bytes(b'cache')
        self.mock = self.root/'mock.py'; self.mock.write_text(FAKE)
        self.child = None
        self.addCleanup(self.cleanup)
        self.addCleanup(patch.stopall)
        patch.multiple(m, STATE=self.state, LOG=self.state/'qemu.log', META=self.state/'instance.json', ELF=self.elf).start()
        def mock_cmd(*args,**kwargs): return [sys.executable,str(self.mock)]
        patch.object(m,'command',side_effect=mock_cmd).start()
        patch("storage_image.model_disk",return_value=self.payload).start()
        real_popen = subprocess.Popen
        def popen(cmd,*args,**kwargs):
            if '-qmp' in cmd:
                qmp = cmd[cmd.index('-qmp')+1].split(',')[0].removeprefix('unix:')
                name = cmd[cmd.index('-name')+1]
                self.child=real_popen(cmd[:2]+[qmp,name],*args,**kwargs)
                return self.child
            return real_popen(cmd,*args,**kwargs)
        patch.object(m.subprocess,'Popen',side_effect=popen).start()
        with socket.socket() as s:
            s.bind(('127.0.0.1',0)); self.port=s.getsockname()[1]
        self.cfg={'cores':4,'port':self.port,'accel':'tcg','payload':str(self.payload)}
    def cleanup(self):
        if self.child is not None:
            if self.child.poll() is None: self.child.terminate()
            self.child.wait(timeout=5)
        p=self.state/'instance.json'
        if p.exists():
            s=json.loads(p.read_text()); d=Path(s['socket']).parent
            if d.name.startswith('aicore-qmp-'):
                import shutil; shutil.rmtree(d,ignore_errors=True)
    def test_lifecycle(self):
        m.start(self.cfg,self.payload); s=m.current(); self.assertEqual(s['cores'],4)
        with self.assertRaisesRegex(RuntimeError,'Already running'):m.start(self.cfg,self.payload)
        bad=dict(s,name='other-vm')
        with self.assertRaisesRegex(RuntimeError,'identity mismatch'):m.stop(bad)
        self.assertIsNotNone(m.current());m.stop(s);self.child.wait(timeout=5)
        self.assertIsNone(m.current());self.assertEqual(self.payload.read_bytes(),b'cache')
        m.start(self.cfg,self.payload);m.stop();self.child.wait(timeout=5)
    def test_port_conflict(self):
        with socket.socket() as s:
            s.bind(('127.0.0.1',self.port));s.listen()
            with self.assertRaisesRegex(RuntimeError,'Port .* unavailable'):m.start(self.cfg,self.payload)
        self.assertIsNone(m.current())
    def test_lock(self):
        with m.locked():
            with self.assertRaises(BlockingIOError):
                with m.locked(): pass
    def test_failed_rebuild_does_not_stop(self):
        m.start(self.cfg,self.payload)
        with patch.object(m,'build',side_effect=RuntimeError('build failed')),patch.object(sys,'argv',['mac_control.py','rebuild']):
            with self.assertRaisesRegex(RuntimeError,'build failed'):m.main()
        self.assertIsNotNone(m.current());self.assertEqual(self.payload.read_bytes(),b'cache');m.stop();self.child.wait(timeout=5)

if __name__=='__main__':unittest.main(verbosity=2)
