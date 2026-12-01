#!/usr/bin/env python3
"""Real OVMF removable USB path; no BIOS/host RAM injection, synthetic GGUF only."""
import http.client, json, os, shutil, socket, subprocess, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from uefi_usb import build
from auto_vm_bench import request
qemu=shutil.which('qemu-system-x86_64');assert qemu,'QEMU required'
code=next((p for p in (Path('/usr/share/OVMF/OVMF_CODE_4M.fd'),Path('/usr/share/OVMF/OVMF_CODE.fd')) if p.is_file()),None);assert code,'OVMF required'
vars=code.with_name(code.name.replace('CODE','VARS'));assert vars.is_file()
empty='--empty' in sys.argv
graphics='--graphics' in sys.argv
assert not graphics or empty, '--graphics requires --empty'
with tempfile.TemporaryDirectory() as td:
 d=Path(td);img=d/'usb.img';v=d/'vars.fd';shutil.copyfile(vars,v)
 build('build/uefi/BOOTX64.EFI','build/uefi/kernel.elf',img,None if empty else 'build/qwen3-chat-fixture.gguf',not empty)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=Path('build/uefi-empty.log' if empty else 'build/uefi-boot.log')
 cmd=[qemu,'-machine','q35','-accel','tcg','-cpu','max','-m','256M','-smp','1','-drive',f'if=pflash,format=raw,readonly=on,file={code}','-drive',f'if=pflash,format=raw,file={v}','-device','qemu-xhci,id=xhci','-drive',f'if=none,id=usbdisk,format=raw,file={img},snapshot=on','-device','usb-storage,drive=usbdisk,bus=xhci.0,bootindex=1','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56','-display','none','-serial','stdio','-monitor','none','-no-reboot']
 if graphics:
  cmd[cmd.index('-monitor')+1]=f'unix:{d / "monitor.sock"},server=on,wait=off'
 if empty:
  # No NIC or user-mode network backend in offline acceptance.
  i=cmd.index('-netdev');del cmd[i:i+4];cmd.extend(['-nic','none'])
 with log.open('wb') as f:
  proc=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT)
  try:
   deadline=time.monotonic()+120
   while ('UEFI kernel handoff and selftests: PASS' if empty else 'Native TCP HTTP ready') not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('UEFI USB boot timeout')
    time.sleep(.2)
   if empty:
    assert 'No model: continuing to kernel' in log.read_text(errors='replace')
    if graphics:
     # Wait for the post-dashboard prompt, not just the earlier selftest marker.
     while 'ai> ' not in log.read_text(errors='replace'):
      if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('dashboard timeout')
      time.sleep(.2)
     shot=ROOT/'build/uefi-dashboard.ppm'
     shot.unlink(missing_ok=True)
     with socket.socket(socket.AF_UNIX) as mon:
      mon.settimeout(10);mon.connect(str(d/'monitor.sock'))
      mon.sendall(('screendump '+str(shot)+'\n').encode())
      until=time.monotonic()+10
      while not shot.exists() or shot.stat().st_size<100:
       if time.monotonic()>until:raise RuntimeError('screendump missing')
       time.sleep(.1)
      # P6 header and exact pixel count; verify dashboard palette, not firmware text.
      while True:
       data=shot.read_bytes()
       parts=data.split(b'\n',3)
       if len(parts)==4 and parts[0]==b'P6':
        w,h=map(int,parts[1].split())
        if len(parts[3])==w*h*3:break
       if time.monotonic()>until:raise RuntimeError('incomplete PPM')
       time.sleep(.1)
      assert parts[2]==b'255' and w>=320 and h>=200
      def pixel(x,y):return parts[3][(y*w+x)*3:(y*w+x)*3+3]
      assert pixel(2,2)==bytes.fromhex('17365b'), 'dashboard header absent'
      assert pixel(14,54)==bytes.fromhex('14532d'), 'ready panel absent'
      assert pixel(14,94)==bytes.fromhex('243247'), 'model panel absent'
      assert pixel(14,134)==bytes.fromhex('243247'), 'network panel absent'
      # Check actual white glyph pixels in each status panel, not just colored rectangles.
      for label, y0 in [('ready',60),('model',100),('network',140)]:
       assert any(pixel(x,y)==b'\xff\xff\xff' for y in range(y0,y0+14) for x in range(20,min(w,200))), label+' text absent'
      print(f'PASS guest GOP dashboard pixels {w}x{h}: {shot}')
    print('PASS model-free offline UEFI USB boot')
    sys.exit(0)
   h,_,_=request(port,'/health',timeout=20);assert h['selftests'] and h['chat_ready'] and h['workers']==1,h
   m,_,_=request(port,'/system/memory');assert m['memory_source']=='uefi' and m['pmm_ready'] and m['vmm_ready'],m
   st,_,_=request(port,'/system/storage');assert st['driver']=='uefi-handoff' and st['model_from_disk'],st
   msg={'model':'aicore-gguf','messages':[{'role':'user','content':'AI là gì? 😀'}],'max_tokens':4}
   chat,_,_=request(port,'/v1/chat/completions',msg);assert chat['choices'][0]['message']['content']=='AAAA',chat
   c=http.client.HTTPConnection('127.0.0.1',port,timeout=30)
   try:
    c.request('POST','/v1/chat/completions',json.dumps(dict(msg,stream=True)),{'Content-Type':'application/json'});r=c.getresponse();assert r.status==200 and r.chunked;data=r.read();assert b'data: [DONE]' in data,data
   finally:c.close()
   print('PASS actual OVMF USB boot, UEFI PMM/VMM, GGUF text chat and SSE')
  finally:
   proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
   print(log.read_text(errors='replace'))
