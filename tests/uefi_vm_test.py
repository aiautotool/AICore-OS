#!/usr/bin/env python3
"""Real OVMF removable USB path; no BIOS/host RAM injection, synthetic GGUF only."""
import argparse, http.client, json, os, shutil, socket, subprocess, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];os.chdir(ROOT);sys.path.insert(0,str(ROOT/'tools'))
from uefi_usb import build
from auto_vm_bench import request
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--empty', action='store_true', help='boot without a model or network')
parser.add_argument('--cores', type=int, choices=range(1,9), default=1)
parser.add_argument('--sparse-apic', action='store_true', help='use six CPUs with non-contiguous APIC IDs')
parser.add_argument('--dns', action='store_true', help='also resolve a public hostname (requires host Internet)')
parser.add_argument('--gui-screenshots', action='store_true', help='capture Home and Chat after PS/2 navigation')
parser.add_argument('--firmware-code', type=Path)
parser.add_argument('--firmware-vars', type=Path)
a=parser.parse_args()
if a.empty and a.dns: parser.error('--dns cannot be used with --empty')
if a.sparse_apic and a.cores!=6: parser.error('--sparse-apic requires --cores 6')
qemu=shutil.which('qemu-system-x86_64');assert qemu,'QEMU required'
pairs=[(Path('/usr/share/OVMF/OVMF_CODE_4M.fd'),Path('/usr/share/OVMF/OVMF_VARS_4M.fd')),
       (Path('/usr/share/OVMF/OVMF_CODE.fd'),Path('/usr/share/OVMF/OVMF_VARS.fd')),
       (Path('/opt/homebrew/share/qemu/edk2-x86_64-code.fd'),Path('/opt/homebrew/share/qemu/edk2-i386-vars.fd'))]
if a.firmware_code or a.firmware_vars:
 if not a.firmware_code or not a.firmware_vars: parser.error('supply both firmware paths')
 code,vars=a.firmware_code,a.firmware_vars
else:
 pair=next(((c,v) for c,v in pairs if c.is_file() and v.is_file()),None)
 assert pair,'OVMF firmware pair required';code,vars=pair
assert code.is_file() and vars.is_file(),'firmware files do not exist'
empty=a.empty
with tempfile.TemporaryDirectory() as td:
 d=Path(td);img=d/'usb.img';v=d/'vars.fd';shutil.copyfile(vars,v)
 build('build/uefi/BOOTX64.EFI','build/uefi/kernel.elf',img,None if empty else 'build/qwen3-chat-fixture.gguf',not empty)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 log=Path('build/uefi-empty.log' if empty else 'build/uefi-boot.log')
 cmd=[qemu,'-machine','q35','-accel','tcg,thread=multi','-cpu','max','-m','256M','-smp','6,sockets=2,cores=3,threads=1' if a.sparse_apic else str(a.cores),'-drive',f'if=pflash,format=raw,readonly=on,file={code}','-drive',f'if=pflash,format=raw,file={v}','-device','qemu-xhci,id=xhci','-drive',f'if=none,id=usbdisk,format=raw,file={img},snapshot=on','-device','usb-storage,drive=usbdisk,bus=xhci.0,bootindex=1','-netdev',f'user,id=n,hostfwd=tcp:127.0.0.1:{port}-10.0.2.15:8080','-device','rtl8139,netdev=n,mac=52:54:00:12:34:56','-display','none','-serial','stdio','-monitor','none','-no-reboot']
 if a.gui_screenshots:
  i=cmd.index('-monitor');cmd[i+1]=f'unix:{d / "monitor.sock"},server=on,wait=off'
 if empty:
  # No NIC or user-mode network backend in offline acceptance.
  i=cmd.index('-netdev');del cmd[i:i+4];cmd.extend(['-nic','none'])
 with log.open('wb') as f:
  proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=f,stderr=subprocess.STDOUT)
  try:
   deadline=time.monotonic()+120
   while ('UEFI kernel handoff and selftests: PASS' if empty else 'Native TCP HTTP transport ready') not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('UEFI USB boot timeout')
    time.sleep(.2)
   if a.gui_screenshots:
    # Screenshots are artifacts for human visual inspection; the byte comparison
    # verifies navigation caused a change but is not visual acceptance.
    monitor=socket.socket(socket.AF_UNIX);monitor.settimeout(10)
    monitor.connect(str(d/'monitor.sock'));time.sleep(.2);monitor.recv(4096)
    def hmp(command):
     monitor.sendall((command+'\n').encode());time.sleep(.4);return monitor.recv(65536)
    time.sleep(3);home=(ROOT/'build/uefi-gui-home.ppm').resolve()
    hmp('screendump '+str(home))
    hmp('sendkey a');time.sleep(2)
    launcher=(ROOT/'build/uefi-gui-launcher.ppm').resolve();hmp('screendump '+str(launcher))
    assert home.read_bytes()!=launcher.read_bytes(), 'launcher did not open'
    hmp('sendkey a');time.sleep(1)
    hmp('sendkey s');time.sleep(2)
    single=(ROOT/'build/uefi-gui-window-system.ppm').resolve();hmp('screendump '+str(single))
    hmp('sendkey m');time.sleep(2)
    multiple=(ROOT/'build/uefi-gui-windows.ppm').resolve();hmp('screendump '+str(multiple))
    assert home.read_bytes()!=single.read_bytes() and single.read_bytes()!=multiple.read_bytes()
    print('PASS opening system and model windows changes framebuffer; screenshots require visual inspection')
    # Cursor starts at the center; the front window close control is at
    # (width/2+230, height/2-30). Split movement to stay within PS/2 limits.
    for _ in range(5): hmp('mouse_move 46 -6')
    hmp('mouse_button 1');hmp('mouse_button 0');time.sleep(2)
    closed=(ROOT/'build/uefi-gui-window-closed.ppm').resolve();hmp('screendump '+str(closed))
    def pixel(path,x,y):
     _,dims,_,data=path.read_bytes().split(b'\n',3);width,_=map(int,dims.split());return data[(y*width+x)*3:(y*width+x)*3+3]
    _,dims,_,_=multiple.read_bytes().split(b'\n',3);width,height=map(int,dims.split())
    assert pixel(multiple,width//2+200,height//2+40)!=pixel(closed,width//2+200,height//2+40), 'mouse close did not remove the front window'
    print('PASS mouse closes front window in QEMU')
    hmp('sendkey down');time.sleep(4)
    chatshot=(ROOT/'build/uefi-gui-chat.ppm').resolve();hmp('screendump '+str(chatshot))
    hmp('sendkey h');time.sleep(1)
    typed=(ROOT/'build/uefi-gui-typed.ppm').resolve();hmp('screendump '+str(typed))
    # A keystroke must affect only the input rectangle. This catches a return
    # to full-screen painting, which causes visible flashing on real displays.
    def ppm(path):
     raw=path.read_bytes();magic,dimensions,maxval,pixels=raw.split(b'\n',3)
     assert magic==b'P6' and maxval==b'255';w,h=map(int,dimensions.split())
     assert len(pixels)==w*h*3;return w,h,pixels
    w,ht,before=ppm(chatshot);w2,ht2,after=ppm(typed);assert (w,ht)==(w2,ht2)
    side=225 if w>=800 else 135;left=side+12;area=w-left-24
    mainx=left+170 if area>=800 and ht>=650 else left
    mainw=area-370 if area>=800 and ht>=650 else area
    x0=mainx+(21 if area>=800 and ht>=650 else 24)
    width=mainw-(102 if area>=800 and ht>=650 else 48)
    assert before!=after
    assert any(before[(row*w+w-205)*3:(row*w+w-90)*3] != after[(row*w+w-205)*3:(row*w+w-90)*3] for row in range(4,50)), 'RTC clock did not update'
    for row in range(54,ht):
     lo=(row*w+(x0 if ht-100<=row<ht-68 else 0))*3
     hi=(row*w+(x0+width if ht-100<=row<ht-68 else 0))*3
     end=(row+1)*w*3;start=row*w*3
     assert before[start:lo]==after[start:lo] and before[hi:end]==after[hi:end],row
    print('PASS typing changes only the chat input rectangle')
    hmp('sendkey esc');time.sleep(3);hmp('sendkey t');time.sleep(3)
    terminal=(ROOT/'build/uefi-gui-terminal.ppm').resolve();hmp('screendump '+str(terminal))
    for key in ('e','x','i','t','ret'):hmp('sendkey '+key)
    time.sleep(3);returned=(ROOT/'build/uefi-gui-return.ppm').resolve();hmp('screendump '+str(returned))
    for _ in range(5):hmp('sendkey down');time.sleep(.5)
    time.sleep(3);api=(ROOT/'build/uefi-gui-api.ppm').resolve();hmp('screendump '+str(api))
    hmp('sendkey tab');time.sleep(3);api_endpoints=(ROOT/'build/uefi-gui-api-endpoints.ppm').resolve();hmp('screendump '+str(api_endpoints))
    assert api.is_file() and api_endpoints.is_file() and api.read_bytes()!=api_endpoints.read_bytes()
    print('PASS AI API keyboard navigation and tab switching; screenshots require visual inspection')
    assert all(p.is_file() for p in (home,chatshot,terminal,returned))
    assert home.read_bytes()!=chatshot.read_bytes() and terminal.read_bytes()!=returned.read_bytes()
    print('PASS GUI changed after keyboard navigation and terminal exit; screenshots require visual inspection')
    hmp('sendkey esc');time.sleep(2)
    hmp('sendkey ctrl-k');time.sleep(2)
    search=(ROOT/'build/uefi-gui-search.ppm').resolve();hmp('screendump '+str(search))
    for key in ('f','i','l','e','s'):hmp('sendkey '+key)
    filtered=(ROOT/'build/uefi-gui-search-files.ppm').resolve();hmp('screendump '+str(filtered))
    assert search.read_bytes()!=filtered.read_bytes(),'search did not filter'
    hmp('sendkey ret');time.sleep(2)
    files=(ROOT/'build/uefi-gui-search-open-files.ppm').resolve();hmp('screendump '+str(files))
    assert filtered.read_bytes()!=files.read_bytes(),'search result did not open'
    # Compare the result with the existing direct Files shortcut below the
    # volatile top status bar. The same read-only page must actually open.
    hmp('sendkey esc');time.sleep(1);hmp('sendkey f');time.sleep(2)
    direct=(ROOT/'build/uefi-gui-direct-files.ppm').resolve();hmp('screendump '+str(direct))
    fw,fh,fp=ppm(files);dw,dh,dp=ppm(direct)
    assert (fw,fh)==(dw,dh) and fp[54*fw*3:]==dp[54*dw*3:], 'search did not navigate to the Files page'
    print('PASS Ctrl+K search, filtering and direct Files route parity')
    hmp('sendkey esc');time.sleep(1);hmp('sendkey q');time.sleep(1)
    quick=(ROOT/'build/uefi-gui-quick-settings.ppm').resolve();hmp('screendump '+str(quick))
    hmp('sendkey ret');time.sleep(1)
    dimmed=(ROOT/'build/uefi-gui-quick-dimmed.ppm').resolve();hmp('screendump '+str(dimmed))
    qw,qh,qp=ppm(quick);mw,mh,mp=ppm(dimmed)
    # A bottom-left wallpaper pixel is outside the overlay, rail and dock.
    assert (qw,qh)==(mw,mh) and pixel(quick,5,qh-8)!=pixel(dimmed,5,qh-8),'quick settings did not change wallpaper'
    hmp('sendkey ret');hmp('sendkey esc')
    print('PASS Quick Settings keyboard activation changes real wallpaper')
    # New sessions deny all agent scopes until explicitly granted.
    hmp('sendkey ctrl-g');time.sleep(1)
    for key in ('o','p','e','n','spc','f','i','l','e','s'):hmp('sendkey '+key)
    hmp('sendkey ret');time.sleep(1);hmp('sendkey ret');time.sleep(1)
    initial_denied=(ROOT/'build/uefi-gui-assistant-default-denied.ppm').resolve();hmp('screendump '+str(initial_denied))
    iw,ih,ip=ppm(initial_denied);assert (iw,ih)==(dw,dh) and ip[54*iw*3:]!=dp[54*dw*3:],'default scope allowed Files'
    hmp('sendkey esc');hmp('sendkey 5');hmp('sendkey 5');time.sleep(1)
    hmp('sendkey f');time.sleep(1);hmp('sendkey w');time.sleep(1)
    hmp('sendkey esc');time.sleep(1)
    hmp('sendkey ctrl-g');time.sleep(1)
    assistant=(ROOT/'build/uefi-gui-assistant.ppm').resolve();hmp('screendump '+str(assistant))
    for key in ('o','p','e','n','spc','f','i','l','e','s'):hmp('sendkey '+key)
    hmp('sendkey ret');time.sleep(1)
    preview=(ROOT/'build/uefi-gui-assistant-preview.ppm').resolve();hmp('screendump '+str(preview))
    assert assistant.read_bytes()!=preview.read_bytes(),'assistant preview did not change'
    hmp('sendkey ret');time.sleep(2)
    opened=(ROOT/'build/uefi-gui-assistant-files.ppm').resolve();hmp('screendump '+str(opened))
    aw,ah,ap=ppm(opened);assert (aw,ah)==(dw,dh) and ap[54*aw*3:]==dp[54*dw*3:],'assistant did not open Files after confirmation'
    print('PASS assistant typed request, preview, confirmation and Files route parity')
    # Exercise the actual PS/2 -> Telex -> UTF-8 renderer -> broker path.
    hmp('sendkey esc');time.sleep(1);hmp('sendkey ctrl-g');time.sleep(1)
    hmp('sendkey tab');time.sleep(.5)
    for key in ('m','o','w','r','spc','t','e','e','p','j'):hmp('sendkey '+key);time.sleep(.15)
    vn_input=(ROOT/'build/uefi-gui-assistant-vietnamese.ppm').resolve();hmp('screendump '+str(vn_input))
    hmp('sendkey ret');time.sleep(1)
    vn_preview=(ROOT/'build/uefi-gui-assistant-vietnamese-preview.ppm').resolve();hmp('screendump '+str(vn_preview))
    assert vn_input.read_bytes()!=vn_preview.read_bytes(),'Vietnamese preview did not change'
    hmp('sendkey ret');time.sleep(2)
    vn_files=(ROOT/'build/uefi-gui-assistant-vietnamese-files.ppm').resolve();hmp('screendump '+str(vn_files))
    vw,vh,vp=ppm(vn_files);assert (vw,vh)==(dw,dh) and vp[54*vw*3:]==dp[54*dw*3:],'Telex request failed to open Files'
    print('PASS PS/2 Telex Vietnamese request and confirmed Files route parity')
    # Restore ASCII mode before the following permission tests.
    hmp('sendkey esc');time.sleep(1);hmp('sendkey ctrl-g');time.sleep(1)
    hmp('sendkey tab');time.sleep(.5);hmp('sendkey esc');time.sleep(1)
    hmp('sendkey f');time.sleep(1)
    hmp('sendkey esc');hmp('sendkey 5');hmp('sendkey 5');time.sleep(2)
    privacy=(ROOT/'build/uefi-gui-ai-privacy.ppm').resolve();hmp('screendump '+str(privacy))
    hmp('sendkey 1');time.sleep(1)
    display=(ROOT/'build/uefi-gui-display-settings.ppm').resolve();hmp('screendump '+str(display))
    assert privacy.read_bytes()!=display.read_bytes(),'privacy tab did not change framebuffer'
    print('PASS AI Privacy settings tab navigation')
    hmp('sendkey 5');time.sleep(1);hmp('sendkey f');time.sleep(1)
    hmp('sendkey ctrl-g');time.sleep(1)
    for key in ('o','p','e','n','spc','f','i','l','e','s'):hmp('sendkey '+key)
    hmp('sendkey ret');time.sleep(1);hmp('sendkey ret');time.sleep(1)
    rejected=(ROOT/'build/uefi-gui-assistant-denied.ppm').resolve();hmp('screendump '+str(rejected))
    rw,rh,rp=ppm(rejected);assert (rw,rh)==(dw,dh) and rp[54*rw*3:]!=dp[54*dw*3:],'revoked Files scope still opened Files'
    hmp('sendkey esc');hmp('sendkey 5');hmp('sendkey 5');time.sleep(1);hmp('sendkey f');time.sleep(1)
    hmp('sendkey ctrl-g');time.sleep(1)
    for key in ('o','p','e','n','spc','f','i','l','e','s'):hmp('sendkey '+key)
    hmp('sendkey ret');time.sleep(1);hmp('sendkey ret');time.sleep(2)
    allowed=(ROOT/'build/uefi-gui-assistant-allowed.ppm').resolve();hmp('screendump '+str(allowed))
    rw,rh,rp=ppm(allowed);assert (rw,rh)==(dw,dh) and rp[54*rw*3:]==dp[54*dw*3:],'restored Files scope did not open Files'
    print('PASS assistant scope revoke and restore interaction')
    hmp('sendkey esc');time.sleep(1);hmp('sendkey ctrl-g');time.sleep(1)
    for char in 'normal wallpaper and open files':
     hmp('sendkey '+('spc' if char==' ' else char));time.sleep(.12)
    hmp('sendkey ret');time.sleep(1)
    workflow_preview=(ROOT/'build/uefi-gui-workflow-preview.ppm').resolve();hmp('screendump '+str(workflow_preview))
    hmp('sendkey ret');time.sleep(1)
    workflow_step=(ROOT/'build/uefi-gui-workflow-step1.ppm').resolve();hmp('screendump '+str(workflow_step))
    ww,wh,wp=ppm(workflow_step)
    assert (ww,wh)==(dw,dh) and wp[54*ww*3:]!=dp[54*dw*3:],'workflow skipped step confirmation'
    assert workflow_preview.read_bytes()!=workflow_step.read_bytes(),'workflow did not advance'
    hmp('sendkey ret');time.sleep(2)
    workflow_done=(ROOT/'build/uefi-gui-workflow-files.ppm').resolve();hmp('screendump '+str(workflow_done))
    ww,wh,wp=ppm(workflow_done);assert (ww,wh)==(dw,dh) and wp[54*ww*3:]==dp[54*dw*3:],'workflow failed to open Files'
    print('PASS native two-step workflow with separate confirmations')
    hmp('sendkey slash');time.sleep(1)
    for char in 'kernel':hmp('sendkey '+char);time.sleep(.15)
    kernel_filter=(ROOT/'build/uefi-gui-files-kernel-filter.ppm').resolve();hmp('screendump '+str(kernel_filter))
    hmp('sendkey esc');time.sleep(1);hmp('sendkey slash');time.sleep(1)
    for char in 'notpresent':hmp('sendkey '+char);time.sleep(.15)
    empty_filter=(ROOT/'build/uefi-gui-files-empty-filter.ppm').resolve();hmp('screendump '+str(empty_filter))
    kw,kh,kp=ppm(kernel_filter);ew,eh,ep=ppm(empty_filter)
    assert (kw,kh)==(ew,eh) and kh>270
    # Compare the result rows, excluding the query field and result count.
    assert kp[232*kw*3:266*kw*3]!=ep[232*ew*3:266*ew*3],'file search result row did not change'
    print('PASS boot catalog search interaction (result row change)')
   if empty:
    serial=log.read_text(errors='replace')
    assert 'No model: continuing to kernel' in serial and f'AI workers: {a.cores}' in serial,serial
    if a.cores>1:assert 'AI topology: ACPI MADT (QEMU)' in serial,serial
    print(f'PASS model-free offline UEFI USB boot with {a.cores} worker(s)'+(' and sparse APIC IDs' if a.sparse_apic else ''))
    sys.exit(0)
   # Default consumer boot denies remote HTTP before parsing any route.
   def denied():
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
    try:
     c.request('GET','/health');resp=c.getresponse();body=resp.read()
     assert resp.status==403 and b'disabled' in body,(resp.status,body)
    finally:c.close()
   denied()
   time.sleep(.5)
   proc.stdin.write(b'httpdev enable\r');proc.stdin.flush()
   deadline=time.monotonic()+15
   while 'Development HTTP enabled; unauthenticated' not in log.read_text(errors='replace'):
    if proc.poll() is not None or time.monotonic()>deadline:raise RuntimeError('console opt-in timeout')
    time.sleep(.2)
   h,_,_=request(port,'/health',timeout=20);assert h['selftests'] and h['chat_ready'] and h['workers']==a.cores,h
   if a.cores>1:assert 'AI topology: ACPI MADT (QEMU)' in log.read_text(errors='replace')
   m,_,_=request(port,'/system/memory');assert m['memory_source']=='uefi' and m['pmm_ready'] and m['vmm_ready'],m
   st,_,_=request(port,'/system/storage');assert st['driver']=='uefi-handoff' and st['model_from_disk'],st
   hw,_,_=request(port,'/system/hardware');assert hw['nic_ready'] and hw['dhcp'],hw;assert hw['acpi_madt'] and hw['acpi_enabled_cpus']==a.cores and not hw['acpi_madt_truncated'],hw;assert hw['usb_xhci_controllers']>=1,hw
   if a.sparse_apic:assert sorted(hw['acpi_cpu_apic_ids'])==[0,1,2,4,5,6],hw
   if a.dns:
    dns,_,_=request(port,'/system/dns?name=huggingface.co',timeout=20);assert dns.get('address'),dns
    print('PASS guest DHCP and external DNS:',dns['address'])
   profile,_,_=request(port,'/system/ai-profile');assert not profile['enabled'] and not profile['valid'],profile
   def profile_toggle(action):
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
    try:
     c.request('POST','/system/ai-profile/'+action,body=b'',headers={'Connection':'close'})
     r=c.getresponse();assert r.status==200 and json.loads(r.read())['ok']
    finally:c.close()
    time.sleep(.5)
   profile_toggle('enable')
   msg={'model':'aicore-gguf','messages':[{'role':'user','content':'AI là gì? 😀'}],'max_tokens':4}
   chat,_,_=request(port,'/v1/chat/completions',msg);assert chat['choices'][0]['message']['content']=='AAAA',chat
   profile,_,_=request(port,'/system/ai-profile');assert profile['enabled'] and profile['valid'] and profile['steps']>0 and all(profile[k]>0 for k in ('qkv_ticks','attention_ticks','output_ticks','ffn_ticks','logits_ticks','prefill_ticks')),profile
   profile_toggle('disable');profile,_,_=request(port,'/system/ai-profile');assert not profile['enabled'] and not profile['valid'] and profile['steps']==0,profile
   profile_toggle('enable')
   token_result,_,_=request(port,'/v1/token-completions',{'model':'aicore-gguf','tokens':[3,7],'max_tokens':2})
   profile,_,_=request(port,'/system/ai-profile');assert profile['valid'] and profile['steps']==3 and profile['decode_ticks']>0,(profile,token_result)
   profile_toggle('disable')
   print('PASS opt-in chat and token inference phase profile and reset')
   c=http.client.HTTPConnection('127.0.0.1',port,timeout=30)
   try:
    c.request('POST','/v1/chat/completions',json.dumps(dict(msg,stream=True)),{'Content-Type':'application/json'});r=c.getresponse();assert r.status==200 and r.chunked;data=r.read();assert b'data: [DONE]' in data,data
   finally:c.close()
   def lifecycle(action):
    # Close each connection and allow the tiny single-socket server to retire it.
    c=http.client.HTTPConnection('127.0.0.1',port,timeout=20)
    try:
     c.request('POST','/system/model/'+action,body=b'',headers={'Connection':'close'})
     r=c.getresponse();body=r.read();assert r.status==200 and json.loads(body)['ok'],(r.status,body)
    finally:c.close()
    time.sleep(.5)
   lifecycle('unload')
   model,_,_=request(port,'/system/model',timeout=20);assert model['format']=='none' and not model['chat_ready'],model
   time.sleep(.5);lifecycle('load')
   model,_,_=request(port,'/system/model',timeout=20);assert model['format']=='gguf' and model['chat_ready'],model
   time.sleep(.5)
   again,_,_=request(port,'/v1/chat/completions',msg,timeout=30);assert again['choices'][0]['message']['content']=='AAAA',again
   print('PASS unload, reload and repeat inference from the same UEFI model')
   proc.stdin.write(b'httpdev disable\r');proc.stdin.flush();time.sleep(1)
   denied()
   print('PASS UEFI inbound HTTP default deny, explicit console opt-in and revocation')
   print(f'PASS actual OVMF USB boot, {a.cores} worker(s), DHCP, UEFI PMM/VMM, GGUF text chat and SSE')
   if a.gui_screenshots:
    # The QEMU-only power control requires a second click to confirm.
    for _ in range(6): hmp('mouse_move 100 -63')
    hmp('mouse_button 1');hmp('mouse_button 0')
    hmp('mouse_button 1')
    proc.wait(timeout=10)
    assert proc.returncode==0, proc.returncode
    monitor.close()
    print('PASS QEMU power button with confirmation')

  finally:
   proc.terminate()
   try:proc.wait(timeout=5)
   except subprocess.TimeoutExpired:proc.kill();proc.wait()
   print(log.read_text(errors='replace'))
