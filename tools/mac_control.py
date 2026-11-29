#!/usr/bin/env python3
"""Host-only AICore VM lifecycle controller. No code runs inside guest."""
import argparse
import contextlib
import fcntl
import json
import os
import platform
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request
import uuid
from pathlib import Path

from run_arm64 import ROOT, ELF, command, RAM_GIB_CHOICES

STATE = ROOT / '.aicore-mac'
LOG = STATE / 'qemu.log'
META = STATE / 'instance.json'


def read_state():
    if not META.exists():
        return None
    return json.loads(META.read_text())


def write_state(s):
    tmp = STATE / 'instance.tmp'
    tmp.write_text(json.dumps(s, indent=2) + '\n')
    os.replace(tmp, META)


@contextlib.contextmanager
def locked():
    STATE.mkdir(mode=0o700, exist_ok=True)
    with (STATE / 'lock').open('a') as f:
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield


def alive(pid):
    r = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True)
    return r.returncode == 0 and bool(r.stdout.strip()) and not r.stdout.strip().startswith('Z')


class Qmp:
    def __init__(self, state):
        self.state = state
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(2)
        try:
            self.sock.connect(state['socket'])
            self.file = self.sock.makefile('rwb')
            if 'QMP' not in self.read():
                raise RuntimeError('Invalid QMP greeting')
            self.call('qmp_capabilities')
            if self.call('query-name').get('name') != state['name']:
                raise RuntimeError('QMP identity mismatch; refusing to control VM')
        except BaseException:
            if hasattr(self, 'file'):
                self.file.close()
            self.sock.close()
            raise

    def read(self):
        line = self.file.readline(65536)
        if not line:
            raise RuntimeError('QMP disconnected')
        return json.loads(line)

    def call(self, cmd):
        self.file.write(json.dumps({'execute': cmd, 'id': cmd}).encode() + b'\n')
        self.file.flush()
        while True:
            r = self.read()
            if r.get('id') == cmd:
                if 'error' in r:
                    raise RuntimeError(str(r['error']))
                return r['return']

    def __enter__(self): return self
    def __exit__(self, *args):
        self.file.close()
        self.sock.close()


def forget(s):
    # Only remove the private QMP directory created by this controller.
    path = Path(s['socket'])
    if path.name == 'qmp.sock' and path.parent.parent == Path('/tmp') and path.parent.name.startswith('aicore-qmp-'):
        shutil.rmtree(path.parent, ignore_errors=True)
    META.unlink(missing_ok=True)


def current():
    s = read_state()
    if s is None:
        return None
    if not alive(s['pid']):
        forget(s)
        return None
    # Never signal by PID or stop a VM unless its QMP identity matches.
    with Qmp(s) as q:
        q.call('query-status')
    return s


def require_mac(accel):
    if accel == 'hvf' and (sys.platform != 'darwin' or platform.machine() != 'arm64'):
        raise RuntimeError('HVF requires native Apple Silicon Python. Use --accel tcg only for diagnosis.')


def build():
    if not shutil.which('brew'):
        raise RuntimeError('Homebrew not found. Run ./aicore.sh setup on Mac.')
    cc = subprocess.check_output(['brew', '--prefix', 'llvm'], text=True).strip() + '/bin/clang'
    ld = subprocess.check_output(['brew', '--prefix', 'lld'], text=True).strip() + '/bin/ld.lld'
    # A failed build leaves the current ELF and running VM untouched. Never make clean:
    # build/qwen3.ram and its provision manifest are expensive model cache files.
    ELF.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='arm64-stage-', dir=ROOT / 'build') as d:
        subprocess.run(['make', '-f', 'Makefile.arm64', 'arm64', 'ARM_DIR=' + d, 'ARM_CC=' + cc, 'ARM_LD=' + ld], cwd=ROOT, check=True)
        os.replace(Path(d) / 'aicore.elf', ELF)
    print('Built', ELF)


def prepare(payload):
    if payload:
        p = Path(payload).expanduser().resolve()
        if not p.is_file():
            raise RuntimeError('Payload not found: ' + str(p))
        return p
    from auto_vm_bench import REV, PAYLOAD, provision
    if not ELF.is_file():
        raise RuntimeError('Build kernel first: ./aicore.sh build')
    provision(REV)
    return PAYLOAD


def config(args, old):
    return dict(cores=args.cores if args.cores is not None else (old or {}).get('cores', 4),
                port=args.port if args.port is not None else (old or {}).get('port', 8080),
                accel=args.accel if args.accel is not None else (old or {}).get('accel', 'hvf'),
                ram_gib=args.ram_gib if args.ram_gib is not None else (old or {}).get('ram_gib', 1),
                payload=args.payload if args.payload is not None else (old or {}).get('payload'))


def check_ram(cfg):
    ram=cfg.get('ram_gib',1)
    if type(ram) is not int or ram not in RAM_GIB_CHOICES: raise RuntimeError('Invalid RAM size')
    if sys.platform=='darwin':
        total=int(subprocess.check_output(['sysctl','-n','hw.memsize'],text=True))
        if (ram+2)*(1<<30)>total: raise RuntimeError('Leave at least 2 GiB for macOS; select smaller guest RAM.')


def start(cfg, prepared=None):
    check_ram(cfg)
    if current():
        raise RuntimeError('Already running. Use restart or rebuild.')
    require_mac(cfg['accel'])
    if not ELF.is_file():
        raise RuntimeError('Kernel missing. Run ./aicore.sh build first.')
    with socket.socket() as sock:
        try:
            sock.bind(('127.0.0.1', cfg['port']))
        except OSError as e:
            raise RuntimeError(f"Port {cfg['port']} unavailable; choose --port 8081. No other process was stopped.") from e
    payload = prepared if prepared is not None else prepare(cfg['payload'])
    from storage_image import model_disk
    if payload.stat().st_size >= cfg.get('ram_gib',1)*(1<<30)-(32<<20): raise RuntimeError('Model payload exceeds guest RAM')
    disk = model_disk(payload)
    cmd = command(ELF, None, cfg['accel'], cfg['cores'], cfg['port'], ram_gib=cfg.get('ram_gib',1), disk=disk)
    d = Path(tempfile.mkdtemp(prefix='aicore-qmp-', dir='/tmp'))
    s = dict(cfg, ram_gib=cfg.get('ram_gib',1), socket=str(d / 'qmp.sock'), name='aicore-' + uuid.uuid4().hex)
    cmd += ['-name', s['name'], '-qmp', 'unix:' + s['socket'] + ',server=on,wait=off']
    p = None
    try:
        with LOG.open('ab') as log:
            log.write(f"\n--- start {time.strftime('%Y-%m-%d %H:%M:%S')} ---\n".encode())
            p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        s['pid'] = p.pid
        write_state(s)
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            if p.poll() is not None:
                raise RuntimeError(f'QEMU exited ({p.returncode}); see {LOG}')
            try:
                with Qmp(s) as q:
                    if q.call('query-status')['running']:
                        print(f"VM running: PID {p.pid}, {cfg['accel']}, {cfg['cores']} vCPU requested")
                        print(f"WebUI: http://127.0.0.1:{cfg['port']}/ (guest readiness not yet checked)")
                        return
            except (OSError, RuntimeError):
                pass
            time.sleep(.2)
        raise RuntimeError('QMP startup timeout; see ' + str(LOG))
    except BaseException:
        # Popen owns this specific child, unlike an arbitrary saved PID.
        if p is not None and p.poll() is None:
            p.terminate()
            try: p.wait(timeout=5)
            except subprocess.TimeoutExpired: p.kill(); p.wait()
        forget(s)
        raise


def stop(s=None):
    s = s or current()
    if not s:
        print('Already stopped.')
        return
    with Qmp(s) as q:
        q.call('quit')
    deadline = time.monotonic() + 10
    while alive(s['pid']) and time.monotonic() < deadline:
        time.sleep(.1)
    if alive(s['pid']):
        raise RuntimeError('VM did not exit; state retained, no forced kill.')
    forget(s)
    print('Stopped AICore VM.')


def health(s):
    if not s:
        raise RuntimeError('VM not running')
    with urllib.request.urlopen(f"http://127.0.0.1:{s['port']}/health", timeout=10) as r:
        data = json.load(r)
    print(json.dumps(data, indent=2))
    if not (data.get('selftests') and (data.get('chat_ready') or (s.get('payload') and str(s['payload']).lower().endswith('.gguf') and data.get('qwen_loaded'))) and data.get('arch') == 'arm64' and data.get('workers') == s['cores']):
        raise RuntimeError('Guest not ready or worker count differs from requested configuration.')


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog='Run ./aicore.sh setup once on Mac. Browser control: ./aicore.sh ui. Health is manual; avoid during chat.')
    parser.add_argument('action', nargs='?', default='help', choices=['help','build','start','stop','restart','rebuild','status','health','logs','open','load-model','unload-model'])
    parser.add_argument('--cores', type=int, choices=range(1,9))
    parser.add_argument('--port', type=int, metavar='PORT')
    parser.add_argument('--ram-gib',type=int,choices=RAM_GIB_CHOICES)
    parser.add_argument('--accel', choices=['hvf','tcg'])
    parser.add_argument('--payload', help='Optional native GGUF v3 or AQW/ATK1 payload instead of official provisioning')
    a = parser.parse_args()
    if a.port is not None and not 1 <= a.port <= 65535: parser.error('port must be 1..65535')
    if a.action == 'help':
        parser.print_help(); return
    if a.action == 'logs':
        if not LOG.exists(): raise RuntimeError('No VM log yet')
        subprocess.run(['tail', '-n', '80', '-f', str(LOG)], check=True); return
    if a.action not in ('start','restart','rebuild') and any(v is not None for v in (a.cores,a.port,a.accel,a.payload,a.ram_gib)):
        parser.error('Launch options apply to start, restart or rebuild only')
    with locked():
        s = current()
        if a.action == 'build': build()
        elif a.action == 'stop': stop(s)
        elif a.action == 'status':
            if s: print(f"Running: PID {s['pid']}, {s['accel']}, {s['cores']} vCPU requested, http://127.0.0.1:{s['port']}/")
            else: print('Stopped')
        elif a.action == 'health': health(s)
        elif a.action in ('load-model','unload-model'):
            if not s: raise RuntimeError('VM not running')
            req=urllib.request.Request(f"http://127.0.0.1:{s['port']}/system/model/"+('load' if a.action=='load-model' else 'unload'),data=b'',method='POST')
            with urllib.request.urlopen(req,timeout=600) as r: print(json.dumps(json.load(r),indent=2))
        elif a.action == 'open':
            if not s: raise RuntimeError('VM not running')
            subprocess.run(['open', f"http://127.0.0.1:{s['port']}/"], check=True)
        else:
            cfg = config(a,s)
            require_mac(cfg['accel'])
            check_ram(cfg)
            if a.action == 'start': start(cfg)
            else:
                if a.action == 'rebuild': build()
                if not ELF.is_file(): raise RuntimeError('Build kernel first')
                payload = prepare(cfg['payload'])
                if payload.stat().st_size >= cfg['ram_gib']*(1<<30)-(32<<20): raise RuntimeError('Model payload exceeds guest RAM')
                from storage_image import model_disk
                model_disk(payload)  # validate/provision before stopping old VM
                stop(s)
                start(cfg, payload)


if __name__ == '__main__':
    try: main()
    except KeyboardInterrupt: sys.exit(130)
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as e:
        print('AICore control:', e, file=sys.stderr); sys.exit(1)
