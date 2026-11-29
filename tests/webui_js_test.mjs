// Exercise the actual inline script using a minimal DOM test double and actual guest HTTP.
import vm from 'node:vm';
import {strict as assert} from 'node:assert';
const base=process.argv[2];
const page=await (await fetch(base+'/')).text();
const script=page.match(/<script>([\s\S]*?)<\/script>/)[1];
class Element {
  constructor(){this.children=[];this.textContent='';this.style={};this.disabled=false;this.value='';this.hidden=false;this.dataset={};this.events={};this.classList={toggle(){}};}
  append(...c){for(const e of c){this.children.push(e);if(typeof e==='string')this.textContent+=e;}}
  replaceChildren(){this.children=[];this.textContent='';}
  addEventListener(k,f){this.events[k]=f;}
  setAttribute(k,v){this[k]=v;}
}
const elements=new Map();for(const [,id] of page.matchAll(/\bid="([^"]+)"/g))elements.set(id,new Element());
const el=id=>{assert(elements.has(id),id);return elements.get(id);};
el('memoryBar').children=[new Element(),new Element(),new Element()];
el('mode').value='stream';el('maxTokens').value='64';
const buttons=['overview','modelsPage','chat','hardware'].map(id=>{const b=new Element();b.dataset.tab=id;return b;});
let inFlight=0,maxInFlight=0,transportOverride=null,failHealth=false;
const ctx=vm.createContext({document:{getElementById:el,createElement:()=>new Element(),createTextNode:t=>t,querySelectorAll:()=>buttons},fetch:async (path,opts)=>{inFlight++;maxInFlight=Math.max(maxInFlight,inFlight);try{if(path==='/health'&&failHealth)throw Error('offline test');const response=await fetch(base+path,opts);if(path==='/health'&&transportOverride!==null){const data=await response.json();data.transport=transportOverride;return new Response(JSON.stringify(data),{status:response.status});}return response;}finally{inFlight--;}},TextDecoder,TextEncoder,performance,console});
vm.runInContext(script,ctx);
const wait=async pred=>{const until=Date.now()+15000;while(!pred()){assert(Date.now()<until,'Timed out: '+el('error').textContent+' '+el('chatState').textContent);await new Promise(r=>setTimeout(r,20));}};
await wait(()=>!el('refresh').disabled);assert.equal(el('error').textContent,'');assert.equal(el('connection').textContent,'Connected');assert.equal(el('arch').textContent,'x86_64');assert.equal(el('ready').textContent,'Ready');assert(el('free').textContent.includes('MiB'));assert(el('models').children.some(e=>e.textContent==='qwen3:0.6b'));assert(el('runtimeRows').children.some(e=>e.children[1].textContent==='serial'));
assert(el('transportNotice').textContent.includes('Legacy serial HTTP diagnostic mode'));assert(el('transportNotice').textContent.includes('Authentication and TLS are not available'));
transportOverride='native-tcp';await el('refresh').events.click();assert(el('transportNotice').textContent.includes('Native TCP/IP is active'));assert(!el('transportNotice').textContent.includes('Legacy serial'));
transportOverride='unknown';await el('refresh').events.click();assert(el('transportNotice').textContent.includes('HTTP transport is not verified'));
failHealth=true;await el('refresh').events.click();assert(el('connection').textContent==='Disconnected');assert(el('transportNotice').textContent.includes('HTTP transport is not verified'));
failHealth=false;transportOverride=null;await el('refresh').events.click();assert(el('connection').textContent==='Connected');assert(el('transportNotice').textContent.includes('Legacy serial HTTP diagnostic mode'));
console.log('PASS transport notice: actual serial, simulated native TCP, unknown and disconnected states');
buttons[2].events.click();assert(!el('chat').hidden&&el('overview').hidden);
el('prompt').value='AI là gì?';await el('chatForm').events.submit({preventDefault(){}});assert.equal(el('error').textContent,'');assert.equal(el('answer').textContent,'A'.repeat(64));assert(el('chatState').textContent.includes('First text'));
el('mode').value='json';await el('chatForm').events.submit({preventDefault(){}});assert.equal(el('answer').textContent,'A'.repeat(64));assert(el('chatState').textContent.includes('64 output tokens'));assert.equal(maxInFlight,1);
console.log('PASS actual WebUI JS + guest HTTP: dashboard, tabs, SSE/JSON, sequential requests (DOM test double)');
