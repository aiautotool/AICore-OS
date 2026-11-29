"""Start hosted kernel for the Node UI script regression test."""
import os,subprocess
from pathlib import Path
os.chdir(Path(__file__).resolve().parents[1])
syms=dict((a[2],a[0]) for l in subprocess.check_output(['nm','build/kernel.elf'],text=True).splitlines() if len(a:=l.split())==3)
p=subprocess.Popen(['build/native_rest_test',syms['kmain'],syms['__bss_start']],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1,env=dict(os.environ,AICORE_TEST_PAYLOAD='build/chat-fixture.ram',AICORE_TEST_COMMAND=''))
try:
    port=int(p.stdout.readline().split('=')[1])
    while True:
        line=p.stdout.readline();assert line,'guest exited'
        if 'REST: COM2 HTTP ready' in line:break
    subprocess.run(['node','tests/webui_js_test.mjs',f'http://127.0.0.1:{port}'],check=True,timeout=30)
finally:p.terminate();p.wait(timeout=5)
