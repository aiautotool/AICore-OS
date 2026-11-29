'use strict';
const $=id=>document.getElementById(id), buttons=[...document.querySelectorAll('[data-action]')];
let publicApi={};
let token='',busy=true,initialized=false,connected=false,posting=false,refreshing=false;
function controls(){buttons.forEach(b=>b.disabled=busy||posting||!connected);['cores','ram','port','accel','autoPublish','model','refreshModels'].forEach(id=>$(id).disabled=busy||posting||!connected);$('copyPublic').disabled=!publicApi.active||!connected;$('copyKey').disabled=!publicApi.active||!connected;}
function log(id,value){const el=$(id),atEnd=el.scrollHeight-el.scrollTop-el.clientHeight<24;if(el.textContent!==value){el.textContent=value||'Chưa có log.';if(atEnd)el.scrollTop=el.scrollHeight;}}
function guest(){const p=Number($('port').value);if(Number.isInteger(p)&&p>=1&&p<=65535){$('guest').href='http://127.0.0.1:'+p+'/';}}
async function refresh(){if(refreshing||posting)return;refreshing=true;try{const r=await fetch('/api/state',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const s=await r.json();if(posting)return;token=s.token;connected=true;busy=!!s.job?.running;
if(!initialized){if(s.instance){$('cores').value=String(s.instance.cores);$('ram').value=String(s.instance.ram_gib||1);$('port').value=s.instance.port;$('accel').value=s.instance.accel;}initialized=true;guest();}
$('source').textContent='Source: '+(s.source?.branch||'—')+' @ '+(s.source?.commit||'—')+' · dev-latest đã fetch: '+(s.source?.fetched||'—');
publicApi=s.public_api||{};$('publicState').textContent=publicApi.active?'Online · Bearer key required':publicApi.starting?'Starting…':'Offline';$('publicUrl').textContent=publicApi.base_url||'';
$('activeModel').textContent='VM disk selection: '+(s.instance?.model||'—')+' (Health để kiểm tra model thực sự đã load)';
const j=s.job;$('jobstate').textContent=j?(j.running?j.action+' · Running…':j.action+(j.exit_code===0?' · OK':' · Failed ('+j.exit_code+')')):'Ready';
$('instance').textContent=s.instance?'VM metadata: PID '+s.instance.pid+' · '+s.instance.cores+' cores · '+(s.instance.ram_gib||1)+' GiB · '+s.instance.accel+' · :'+s.instance.port+' (chưa xác minh QMP)':'Không có VM metadata.';
if(s.instance&&Number.isInteger(s.instance.port)&&s.instance.port>=1&&s.instance.port<=65535)$('guest').href='http://127.0.0.1:'+s.instance.port+'/';else guest();
log('actionlog',s.action_log);log('qemulog',s.qemu_log);
}catch(e){connected=false;$('jobstate').textContent='Disconnected';}finally{refreshing=false;controls();}}
async function run(action){if(busy||posting||!connected)return;const data={action};if(['start','restart','rebuild','update-rebuild'].includes(action)){data.cores=Number($('cores').value);data.ram_gib=Number($('ram').value);data.port=Number($('port').value);data.accel=$('accel').value;data.publish=$('autoPublish').checked;if($('model').value)data.model=$('model').value;if(!Number.isInteger(data.port)||data.port<1||data.port>65535){$('error').textContent='Port không hợp lệ.';return;}}
if((action==='publish'||data.publish)&&!confirm('Mở AI API qua Internet bằng ngrok và API key? Không sử dụng chat local đồng thời.'))return;
if(['stop','restart','rebuild','update-rebuild','setup','load-model','unload-model'].includes(action)&&!confirm(action==='setup'?'Cài Homebrew packages và Python dependencies?':action==='update-rebuild'?'Lấy source mới từ origin/dev-latest và rebuild? Hãy dừng chat trước.':'Tiếp tục '+action+'? Hãy dừng chat trước.'))return;
posting=true;busy=true;controls();$('error').textContent='';try{const r=await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json','X-AICore-Token':token},body:JSON.stringify(data)});const s=await r.json();if(!r.ok)throw Error(s.error||'HTTP '+r.status);}catch(e){$('error').textContent=e.message;}finally{posting=false;await refresh();}}
async function scanModels(){try{const r=await fetch('/api/models',{cache:'no-store'});if(!r.ok)throw Error('Model scan failed');const data=await r.json(),select=$('model'),previous=select.value;while(select.options.length>2)select.remove(2);for(const m of data.models){const option=document.createElement('option');option.value=m.id;option.textContent=m.id+' · '+(m.bytes/1073741824).toFixed(2)+' GiB';select.append(option);}if([...select.options].some(o=>o.value===previous))select.value=previous;}catch(e){$('error').textContent=e.message;}}
$('refreshModels').addEventListener('click',scanModels);scanModels();
$('copyPublic').addEventListener('click',()=>navigator.clipboard.writeText(publicApi.base_url).catch(e=>$('error').textContent=e.message));$('copyKey').addEventListener('click',()=>navigator.clipboard.writeText(publicApi.api_key).catch(e=>$('error').textContent=e.message));
buttons.forEach(b=>b.addEventListener('click',()=>run(b.dataset.action)));$('refresh').addEventListener('click',refresh);$('port').addEventListener('change',guest);controls();
(async function loop(){await refresh();setTimeout(loop,1200);})();
