import tempfile, sys, unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from storage_image import model_disk
from run_arm64 import command
from unittest.mock import patch
import struct
class Storage(unittest.TestCase):
 def test_persistent_disk(self):
  with tempfile.TemporaryDirectory() as tmp:
   p=Path(tmp)/'model.ram';p.write_bytes(b'ACQWRAM1'+struct.pack('<Q',32)+b'A'*32);d=model_disk(p);before=d.stat();assert model_disk(p)==d;assert d.stat().st_mtime_ns==before.st_mtime_ns;assert d.read_bytes()[512:560]==p.read_bytes()
   elf=Path(tmp)/'kernel.elf';elf.touch()
   with patch.dict('os.environ',{'QEMU_ARM64':'qemu-system-aarch64'}):
    args=command(elf,None,'tcg',1,8080,disk=d);assert 'virtio-blk-device,drive=modeldisk' in args;assert not any('loader,file=' in a for a in args)
    with self.assertRaises(ValueError):command(elf,p,'tcg',1,8080,disk=d)
if __name__=='__main__':unittest.main()
