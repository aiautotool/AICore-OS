"""Atomically provision persistent AICFS AQW or GGUF model disk; no guest RAM loader."""
import os, struct, shutil, tempfile, stat
from pathlib import Path

def model_disk(payload):
    payload=Path(payload).resolve(); st=payload.stat()
    if not stat.S_ISREG(st.st_mode): raise ValueError('Model payload must be a regular file')
    target=payload.with_suffix(payload.suffix+'.aicfs')
    with payload.open('rb') as src:
        h=src.read(16)
        if len(h)!=16 or not ((h[:8]==b'ACQWRAM1' and 32<=struct.unpack_from('<Q',h,8)[0]<=st.st_size-16) or (h[:8]==b'GGUF\x03\x00\x00\x00' and st.st_size>=24)): raise ValueError('Invalid AQW or GGUF v3 payload')
        header=struct.pack('<8sQ',b'AICFS1\0\0',st.st_size).ljust(512,b'\0')
        size=512+((st.st_size+511)//512)*512
        if target.is_file() and target.stat().st_size==size and target.stat().st_mtime_ns>=st.st_mtime_ns:
            with target.open('rb') as f:
                if f.read(512)==header:return target
        fd,tmp=tempfile.mkstemp(prefix=target.name+'.',dir=target.parent)
        try:
            with os.fdopen(fd,'wb') as out:
                out.write(header);src.seek(0);shutil.copyfileobj(src,out);out.write(b'\0'*((-st.st_size)%512));out.flush();os.fsync(out.fileno())
            os.replace(tmp,target)
        finally:
            if os.path.exists(tmp):os.unlink(tmp)
    return target
