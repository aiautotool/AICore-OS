"""Optional Chromium end-to-end test against the hosted compiled kernel.
Requires `pip install playwright`, Chromium, `make chat-test` first.
No mocked HTTP responses. The guest uses synthetic weights and simulated UART.
"""
import os, subprocess, time
from pathlib import Path
from playwright.sync_api import sync_playwright
from webui_http import check_webui
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
syms=dict((a[2],a[0]) for l in subprocess.check_output(['nm','build/kernel.elf'],text=True).splitlines() if len(a:=l.split())==3)
env=dict(os.environ,AICORE_TEST_PAYLOAD='build/chat-fixture.ram',AICORE_TEST_COMMAND='')
p=subprocess.Popen(['build/native_rest_test',syms['kmain'],syms['__bss_start']],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,bufsize=1,env=env)
try:
    port=int(p.stdout.readline().split('=')[1]);
    while True:
        line=p.stdout.readline();assert line,'guest exited'
        if 'REST: COM2 HTTP ready' in line:break
    check_webui(port)
    with sync_playwright() as pw:
        b=pw.chromium.launch(executable_path=os.getenv('CHROMIUM','/usr/bin/chromium'),args=['--no-sandbox','--disable-dev-shm-usage'])
        try:
            page=b.new_page(viewport={'width':1280,'height':900},device_scale_factor=1)
            errors=[]; page.on('pageerror',lambda e:errors.append(str(e)));page.on('console',lambda m:errors.append(m.text) if m.type=='error' else None)
            page.goto(f'http://127.0.0.1:{port}/',wait_until='domcontentloaded');page.wait_for_function("document.querySelector('#refresh').disabled === false && document.querySelector('#connection').textContent === 'Connected'",timeout=20000)
            assert page.locator('#arch').inner_text()=='x86_64';assert page.locator('#ready').inner_text()=='Ready';assert page.locator('#memoryRows').inner_text().find('MiB')>=0;assert page.locator('#error').inner_text()==''
            page.screenshot(path='build/webui-overview.png',full_page=True)
            page.get_by_role('button',name='Models',exact=True).click();assert 'qwen3:0.6b' in page.locator('#models').inner_text()
            page.get_by_role('button',name='Hardware',exact=True).click();assert 'Legacy serial HTTP diagnostic mode' in page.locator('#transportNotice').inner_text();assert 'serial' in page.locator('#runtimeRows').inner_text()
            page.get_by_role('button',name='Chat',exact=True).click();page.locator('#prompt').fill('AI là gì?');page.locator('#maxTokens').select_option('64');page.locator('#send').click();page.wait_for_function("document.querySelector('#chatState').textContent.startsWith('Finished:')",timeout=20000);assert page.locator('#answer').inner_text()=='A'*64
            assert 'First text' in page.locator('#chatState').inner_text();page.screenshot(path='build/webui-chat.png',full_page=True)
            page.locator('#mode').select_option('json');page.locator('#send').click();page.wait_for_function("document.querySelector('#chatState').textContent.includes('64 output tokens')",timeout=20000);assert page.locator('#answer').inner_text()=='A'*64
            page.set_viewport_size({'width':390,'height':844});page.get_by_role('button',name='Overview',exact=True).click();assert page.evaluate('document.documentElement.scrollWidth <= innerWidth');page.screenshot(path='build/webui-mobile.png',full_page=True)
            assert not errors,errors
            print('PASS Chromium dashboard, tabs, live API, SSE, JSON chat and mobile overflow; synthetic model and simulated UART')
        finally:b.close()
finally:p.terminate();p.wait(timeout=5)
