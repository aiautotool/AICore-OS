import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from update_control import update

class UpdateTest(unittest.TestCase):
    def git(self, root, *args):
        return subprocess.check_output(['git','-C',str(root),*args],text=True,stderr=subprocess.STDOUT).strip()
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);root=Path(t.name)
        self.remote=root/'remote';self.remote.mkdir();self.git(self.remote,'init','--bare')
        self.author=root/'author';self.author.mkdir();self.git(self.author,'init','-b','dev-latest')
        self.identity(self.author);self.commit(self.author,'one');self.git(self.author,'remote','add','origin',str(self.remote));self.git(self.author,'push','-u','origin','dev-latest')
        self.client=root/'client';self.git(root,'clone','-b','dev-latest',str(self.remote),str(self.client));self.identity(self.client)
    def identity(self,root):
        self.git(root,'config','user.name','Test');self.git(root,'config','user.email','test@example.invalid')
    def commit(self,root,value):
        (root/'source.txt').write_text(value);self.git(root,'add','source.txt');self.git(root,'commit','-m',value)
    def advance(self):
        self.commit(self.author,'two');self.git(self.author,'push')
    def test_fast_forward_and_noop(self):
        self.advance();self.assertEqual(update(self.client),self.git(self.author,'rev-parse','HEAD'));self.assertEqual((self.client/'source.txt').read_text(),'two');self.assertEqual(update(self.client),self.git(self.client,'rev-parse','HEAD'))
    def test_dirty_and_untracked(self):
        self.advance();(self.client/'source.txt').write_text('local')
        with self.assertRaisesRegex(RuntimeError,'dirty'):update(self.client)
        self.assertEqual((self.client/'source.txt').read_text(),'local');self.git(self.client,'restore','source.txt');(self.client/'new.txt').write_text('local')
        with self.assertRaisesRegex(RuntimeError,'dirty'):update(self.client)
    def test_local_commit_and_divergence(self):
        self.commit(self.client,'local');head=self.git(self.client,'rev-parse','HEAD')
        with self.assertRaisesRegex(RuntimeError,'ahead or diverged'):update(self.client)
        self.advance()
        with self.assertRaisesRegex(RuntimeError,'ahead or diverged'):update(self.client)
        self.assertEqual(self.git(self.client,'rev-parse','HEAD'),head)
    def test_wrong_branch_and_fetch_failure(self):
        self.git(self.client,'switch','-c','experiment')
        with self.assertRaisesRegex(RuntimeError,'Switch once'):update(self.client)
        self.git(self.client,'switch','dev-latest');self.git(self.client,'remote','set-url','origin',str(self.remote/'missing'))
        with self.assertRaises(subprocess.CalledProcessError):update(self.client)
        self.assertEqual((self.client/'source.txt').read_text(),'one')

if __name__=='__main__':unittest.main(verbosity=2)
