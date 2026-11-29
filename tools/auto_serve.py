#!/usr/bin/env python3
"""One-command host provisioner and guest launcher. Starts the native guest TCP server."""
import argparse, os, shutil, sys
from auto_vm_bench import REV, PAYLOAD, provision, cmd
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--cores',type=int,default=4);p.add_argument('--port',type=int,default=8080);p.add_argument('--accel',choices=['kvm','tcg'],default='kvm');p.add_argument('--bind',choices=['127.0.0.1','0.0.0.0'],default='127.0.0.1');p.add_argument('--revision',default=REV);a=p.parse_args()
if not 1<=a.cores<=16 or not 1<=a.port<=65535:p.error('cores 1..16, port 1..65535')
if not (os.environ.get('QEMU') or shutil.which('qemu-system-x86_64')):p.error('QEMU not installed on host')
if a.accel=='kvm' and not os.access('/dev/kvm',os.R_OK|os.W_OK):p.error('/dev/kvm unavailable; TCG is for functional tests only')
if len(a.revision)!=40 or any(c not in '0123456789abcdef' for c in a.revision):p.error('revision must be pinned commit SHA')
cmd('make','-B','all');provision(a.revision)
args=[sys.executable,'tools/run_rest.py','--memory','1024','--cores',str(a.cores),'--port',str(a.port),'--payload',str(PAYLOAD),'--bind',a.bind]
if a.accel=='kvm':args+=['--kvm']
os.execv(sys.executable,args)
