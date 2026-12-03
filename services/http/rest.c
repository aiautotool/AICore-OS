#include "rest.h"
#include "webui_page.h"
#include "pmm.h"
#include "physical.h"
#include "uefi_boot.h"
#include "vmm.h"
#include "interrupt.h"
#include "discovery.h"
#include "rtl8139.h"
#include "tcp.h"
#include "config.h"
extern int model_from_disk(void);
extern unsigned storage_driver(void),storage_filesystem(void);
extern uint64_t storage_bytes(void),storage_cache_hits(void),storage_cache_misses(void);
#include <stdint.h>
#define UART 0x2f8
#define LIMIT 4096
static char req[LIMIT], *body;
int rest_allocate_buffers(Pmm *p){body=(char*)(uintptr_t)pmm_alloc(p,(6ULL*REST_CHAT_TEXT_CAP+1024+PMM_PAGE-1)/PMM_PAGE);return body!=0;}
char rest_chat_text[REST_CHAT_TEXT_CAP];
static unsigned used, header, needed;
#ifdef __aarch64__
#include "arm64/platform.h"
static inline int rx_ready(void){return arm_uart_ready();}
static inline unsigned char rx(void){return arm_uart_get();}
static inline void uart_tx(unsigned char c){arm_uart_put(c);}
#else
static inline void ob(unsigned short p,unsigned char v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline unsigned char ib(unsigned short p){unsigned char v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline int rx_ready(void){return ib(UART+5)&1;}
static inline unsigned char rx(void){return ib(UART);}
static inline void uart_tx(unsigned char c){while(!(ib(UART+5)&32))__asm__ volatile("pause");ob(UART,c);}
#endif
static void (*net_write)(unsigned char);
static int network_access;
int rest_network_enabled(void){return network_access;}
void rest_network_set_enabled(int enabled){network_access=enabled!=0;}
static void (*net_flush)(void);
static void tx(unsigned char c){if(net_write)net_write(c);else uart_tx(c);}
static unsigned len(const char*s){unsigned n=0;while(s[n])n++;return n;}
static int eqn(const char*a,const char*b,unsigned n){for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static int eq(const char*a,const char*b){return len(a)==len(b)&&eqn(a,b,len(a));}
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int ci(const char*a,const char*b,unsigned n){for(unsigned i=0;i<n;i++)if(lower(a[i])!=lower(b[i]))return 0;return 1;}
static void send(const char*s){while(*s)tx((unsigned char)*s++);}
static char* num(char*p,uint64_t v){char b[20];unsigned n=0;do{b[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)*p++=b[--n];*p=0;return p;}
static char* ipv4(char*p,const unsigned char ip[4]){for(unsigned j=0;j<4;j++){if(j)*p++='.';p=num(p,ip[j]);}return p;}
static char* add(char*p,const char*s){while(*s)*p++=*s++;*p=0;return p;}
static void reply(unsigned code,const char*msg){char n[12];send("HTTP/1.1 ");num(n,code);send(n);send(code==200?" OK":code==400?" Bad Request":code==403?" Forbidden":code==404?" Not Found":code==405?" Method Not Allowed":code==411?" Length Required":code==413?" Content Too Large":code==501?" Not Implemented": " Service Unavailable");send("\r\nContent-Type: application/json\r\nConnection: close\r\nCache-Control: no-store\r\nContent-Length: ");num(n,len(msg));send(n);send("\r\n\r\n");send(msg);}
/* UI bytes live in kernel rodata; no filesystem or host HTTP service. */
static void webui_reply(void){char n[12];send("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: ");send(webui_csp);send("\r\nContent-Length: ");num(n,sizeof webui_page-1);send(n);send("\r\n\r\n");send(webui_page);}
static void err(unsigned code,const char*s){char *p=add(body,"{\"error\":\"");p=add(p,s);add(p,"\"}");reply(code,body);}
static void ws(const char**p){while(**p==' '||**p=='\t'||**p=='\r'||**p=='\n')++*p;}
static int take(const char**p,char c){ws(p);if(**p!=c)return 0;++*p;return 1;}
static int hex(unsigned c){if(c>='0'&&c<='9')return c-'0';c=lower(c);return c>='a'&&c<='f'?(int)(c-'a'+10):-1;}
static int hex4(const char**p,unsigned*v){*v=0;for(unsigned i=0;i<4;i++){int x=hex((unsigned char)**p);if(x<0)return 0;(*p)++;*v=(*v<<4)|x;}return 1;}
static int str(const char**p,char*out,unsigned cap){unsigned n=0;if(!take(p,'"'))return 0;while(**p&&**p!='"'){unsigned c=(unsigned char)*(*p)++;if(c<32)return 0;if(c=='\\'){c=(unsigned char)**p;if(!c)return 0;++*p;if(c=='u'){if(!hex4(p,&c)||!c)return 0;if(c>=0xd800&&c<=0xdbff){if((*p)[0]!='\\'||(*p)[1]!='u')return 0;*p+=2;unsigned lo;if(!hex4(p,&lo)||lo<0xdc00||lo>0xdfff)return 0;c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}else if(c>=0xdc00&&c<=0xdfff)return 0;unsigned k=c<128?1:c<2048?2:c<65536?3:4;if(n+k>=cap)return 0;if(k==1)out[n++]=c;else{out[n++]=(char)((k==2?0xc0:k==3?0xe0:0xf0)|(c>>(6*(k-1))));while(--k)out[n++]=(char)(0x80|((c>>(6*(k-1)))&63));}continue;}if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';else if(c=='b')c=8;else if(c=='f')c=12;else if(c!='"'&&c!='\\'&&c!='/')return 0;}if(n+1>=cap)return 0;out[n++]=c;}if(!take(p,'"'))return 0;out[n]=0;return 1;}
static int integer(const char**p,unsigned*out){ws(p);unsigned n=0,d=0;while(**p>='0'&&**p<='9'){unsigned x=(unsigned)(*(*p)++-'0');if(n>(0xffffffffu-x)/10)return 0;n=n*10+x;d++;}if(!d)return 0;*out=n;return 1;}
typedef struct {char prompt[1024],model[48];unsigned ids[128],n,max,seen,stream;} Input;
static int messages(const char**p,Input*i){char k[32],role[16];unsigned seen=0;if(!take(p,'[')||!take(p,'{'))return 0;do{if(!str(p,k,sizeof k)||!take(p,':'))return 0;if(eq(k,"role")){if(seen&1||!str(p,role,sizeof role)||!eq(role,"user"))return 0;seen|=1;}else if(eq(k,"content")){if(seen&2||!str(p,i->prompt,sizeof i->prompt))return 0;seen|=2;}else return 0;}while(take(p,','));return seen==3&&take(p,'}')&&take(p,']');}
static char* json_text(char*p,const char*s){static const char h[]="0123456789abcdef";while(*s){unsigned c=(unsigned char)*s++;if(c=='"'||c=='\\'){*p++='\\';*p++=c;}else if(c<32){*p++='\\';*p++='u';*p++='0';*p++='0';*p++=h[c>>4];*p++=h[c&15];}else *p++=c;}*p=0;return p;}
/* The UART TCP transport cannot close the connection itself; chunked HTTP
   provides explicit response framing, even when the serial connection remains open. */
static int sse_started;
static void chunk(const char *s){static const char hexes[]="0123456789abcdef";char n[9];unsigned v=len(s),i=8;n[i]=0;do{n[--i]=hexes[v&15];v>>=4;}while(v);send(n+i);send("\r\n");send(s);send("\r\n");if(net_flush)net_flush();}
extern const char *rest_model_format(void);
static const char *chat_model_id(void){return eq(rest_model_format(),"gguf")?"aicore-gguf":"qwen3:0.6b";}
static char *event_begin(void){char*p=add(body,"data: {\"id\":\"chatcmpl-aicore\",\"object\":\"chat.completion.chunk\",\"created\":0,\"model\":\"");p=add(p,chat_model_id());return add(p,"\",\"choices\":[{\"index\":0,\"delta\":{");}
static void event_end(char *p,const char *tail){add(p,tail);chunk(body);}
static void sse_emit(const char *text){
 if(!text){sse_started=1;send("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\nCache-Control: no-cache\r\nX-Accel-Buffering: no\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n");event_end(event_begin(),"\"role\":\"assistant\"},\"finish_reason\":null}]}\n\n");return;}
 char *p=add(event_begin(),"\"content\":\"");p=json_text(p,text);event_end(p,"\"},\"finish_reason\":null}]}\n\n");
}
static void sse_chat(const char *prompt,unsigned max){unsigned input,output;int stop;sse_started=0;
 if(!rest_chat_stream(prompt,max,sse_emit,&input,&output,&stop)){
  if(!sse_started){err(400,"invalid chat prompt or context");return;}
  chunk("data: {\"error\":{\"message\":\"native inference or decode failed\"}}\n\n");
 }else event_end(event_begin(),stop?"},\"finish_reason\":\"stop\"}]}\n\n":"},\"finish_reason\":\"length\"}]}\n\n");
 chunk("data: [DONE]\n\n");send("0\r\n\r\n");
}
static int parse(const char*p,Input*i){char k[32];i->n=0;i->max=8;i->seen=0;i->stream=0;i->prompt[0]=i->model[0]=0;if(!take(&p,'{'))return 0;do{if(!str(&p,k,sizeof k)||!take(&p,':'))return 0;unsigned flag=0;if(eq(k,"prompt")){flag=1;if(!str(&p,i->prompt,sizeof i->prompt))return 0;}else if(eq(k,"max_tokens")){flag=2;if(!integer(&p,&i->max))return 0;}else if(eq(k,"model")){flag=4;if(!str(&p,i->model,sizeof i->model))return 0;}else if(eq(k,"stream")){flag=32;ws(&p);if(eqn(p,"true",4)){i->stream=1;p+=4;}else if(eqn(p,"false",5))p+=5;else return 0;}else if(eq(k,"temperature")){flag=64;unsigned v;if(!integer(&p,&v)||v)return 0;if(*p=='.'){p++;if(*p!='0')return 0;while(*p=='0')p++;}}else if(eq(k,"messages")){flag=16;if(!messages(&p,i))return 0;}else if(eq(k,"tokens")){flag=8;if(!take(&p,'['))return 0;do{if(i->n==128||!integer(&p,&i->ids[i->n]))return 0;i->n++;}while(take(&p,','));if(!take(&p,']'))return 0;}else return 0;if(i->seen&flag)return 0;i->seen|=flag;}while(take(&p,','));if(!take(&p,'}'))return 0;ws(&p);return !*p&&i->max&&i->max<=REST_CHAT_MAX_TOKENS;}
extern const char *rest_model_format(void), *rest_model_arch(void), *rest_model_name(void);
extern unsigned rest_model_vocab(void);
extern int rest_model_unload(void),rest_model_reload(void);
extern const char *rest_k_backend(void),*rest_tokenizer_kind(void);
extern int rest_template_present(void),rest_tokenize(const char*,unsigned*,unsigned);
static void dispatch(void){char *path=req;while(*path&&*path!=' ')path++;if(!*path){err(400,"bad request line");return;}*path++=0;char *end=path;while(*end&&*end!=' '&&*end!='\r')end++;if(*end!=' '){err(400,"bad request line");return;}*end++=0;if((unsigned)(end-req)+10>header||(!eqn(end,"HTTP/1.1\r\n",10)&&!eqn(end,"HTTP/1.0\r\n",10))){err(400,"HTTP/1.x required");return;}int get=eq(req,"GET"),post=eq(req,"POST");if(!get&&!post){err(405,"GET or POST required");return;}
if(eq(path,"/")||eq(path,"/index.html")){if(!get){err(405,"GET required");return;}webui_reply();return;}
if(len(path)>17&&eqn(path,"/system/dns?name=",17)){if(!get){err(405,"GET required");return;}unsigned char addr[4];if(!nic_ready()||!net_resolve(path+17,addr)){err(503,"DNS unavailable or no direct A record");return;}char*p=add(body,"{\"address\":\"");p=ipv4(p,addr);add(p,"\"}");reply(200,body);return;}
if(eq(path,"/system/ai-profile/enable")||eq(path,"/system/ai-profile/disable")){if(!post||needed!=header){err(400,"empty POST required");return;}rest_profile_control(eq(path,"/system/ai-profile/enable"));reply(200,"{\"ok\":true}");return;}
if(eq(path,"/system/ai-profile")){if(!get){err(405,"GET required");return;}QWProfile zero={0};const QWProfile *v=rest_profile_valid()?rest_profile():&zero;char*p=add(body,"{\"enabled\":");p=add(p,rest_profile_enabled()?"true":"false");p=add(p,",\"valid\":");p=add(p,rest_profile_valid()?"true":"false");p=add(p,",\"units\":\"raw_counter_ticks\",\"scope\":\"last_completed_request\",\"includes_worker_wait\":true,\"steps\":");p=num(p,v->steps);p=add(p,",\"qkv_ticks\":");p=num(p,v->qkv);p=add(p,",\"attention_ticks\":");p=num(p,v->attention);p=add(p,",\"output_ticks\":");p=num(p,v->output);p=add(p,",\"ffn_ticks\":");p=num(p,v->ffn);p=add(p,",\"logits_ticks\":");p=num(p,v->logits);p=add(p,",\"prefill_ticks\":");p=num(p,rest_profile_valid()?rest_prefill():0);p=add(p,",\"decode_ticks\":");p=num(p,rest_profile_valid()?rest_decode():0);add(p,"}");reply(200,body);return;}
if(eq(path,"/system/model/unload")||eq(path,"/system/model/load")){if(!post||needed!=header){err(400,"empty POST required");return;}if(!(eq(path,"/system/model/unload")?rest_model_unload():rest_model_reload())){err(503,"GGUF lifecycle action unavailable or failed");return;}reply(200,"{\"ok\":true}");return;}
if(eq(path,"/system/model")){if(!get){err(405,"GET required");return;}char*p=add(body,"{\"name\":\"");p=json_text(p,rest_model_name());p=add(p,"\",\"format\":\"");p=add(p,rest_model_format());p=add(p,"\",\"architecture\":\"");p=add(p,rest_model_arch());p=add(p,"\",\"vocab\":");p=num(p,rest_model_vocab());p=add(p,",\"k_quant_backend\":\"");p=add(p,rest_k_backend());p=add(p,"\",\"tokenizer\":\"");p=add(p,rest_tokenizer_kind());p=add(p,"\",\"template_present\":");p=add(p,rest_template_present()?"true":"false");p=add(p,",\"context\":");p=num(p,rest_qwen_context());p=add(p,",\"chat_ready\":");p=add(p,rest_chat_ready()?"true":"false");add(p,"}");reply(200,body);return;}
if(eq(path,"/system/storage")){if(!get){err(405,"GET required");return;}char*p=add(body,"{\"driver\":\"");p=add(p,storage_driver()==4?"uefi-handoff":storage_driver()==3?"nvme":storage_driver()==2?"virtio-blk":storage_driver()==1?"ata-pio":"none");p=add(p,"\",\"filesystem\":\"");p=add(p,storage_filesystem()==3?"uefi-fat":storage_filesystem()==2?"gpt-fat32":storage_filesystem()==1?"aicfs1":"none");p=add(p,"\",\"capacity_bytes\":");p=num(p,storage_bytes());p=add(p,",\"cache_hits\":");p=num(p,storage_cache_hits());p=add(p,",\"cache_misses\":");p=num(p,storage_cache_misses());p=add(p,",\"model_from_disk\":");p=add(p,model_from_disk()?"true":"false");add(p,"}");reply(200,body);return;}
if(eq(path,"/system/hardware")){if(!get){err(405,"GET required");return;}HardwareInfo h=hardware_info();char*p=add(body,"{\"interrupt_ready\":");p=add(p,interrupt_ready()?"true":"false");p=add(p,",\"breakpoints\":");p=num(p,interrupt_breakpoints());p=add(p,",\"timer_ticks\":");p=num(p,interrupt_timer_ticks());p=add(p,",\"pci_devices\":");p=num(p,h.pci_devices);p=add(p,",\"usb_xhci_controllers\":");p=num(p,h.usb_xhci_controllers);p=add(p,",\"acpi\":");p=add(p,h.acpi?"true":"false");p=add(p,",\"acpi_tables\":");p=num(p,h.acpi_tables);p=add(p,",\"acpi_madt\":");p=add(p,h.madt?"true":"false");p=add(p,",\"acpi_enabled_cpus\":");p=num(p,h.acpi_enabled_cpus);p=add(p,",\"acpi_online_capable_cpus\":");p=num(p,h.acpi_online_capable_cpus);p=add(p,",\"acpi_disabled_cpus\":");p=num(p,h.acpi_disabled_cpus);p=add(p,",\"acpi_x2apic_cpus\":");p=num(p,h.acpi_x2apic_cpus);p=add(p,",\"acpi_cpu_apic_ids\":[");AcpiMadt madt;if(hardware_acpi_madt(&madt))for(unsigned i=0;i<madt.stored;i++){if(i)*p++=',';p=num(p,madt.cpu[i].apic_id);}p=add(p,"]");p=add(p,",\"acpi_madt_truncated\":");p=add(p,h.acpi_madt_truncated?"true":"false");p=add(p,",\"acpi_lapic_address\":");p=num(p,h.acpi_lapic_address);p=add(p,",\"fdt\":");p=add(p,h.fdt?"true":"false");p=add(p,",\"fdt_nodes\":");p=num(p,h.fdt_nodes);p=add(p,",\"disk_model\":");p=add(p,model_from_disk()?"true":"false");p=add(p,",\"nic_ready\":");p=add(p,nic_ready()?"true":"false");p=add(p,",\"nic_rx\":");p=num(p,nic_rx());p=add(p,",\"nic_tx\":");p=num(p,nic_tx());p=add(p,",\"tcp_connections\":");p=num(p,tcp_connections());p=add(p,",\"tcp_retries\":");p=num(p,tcp_retries());p=add(p,",\"ip\":");if(nic_ready()){*p++='"';p=ipv4(p,net_ip);*p++='"';*p=0;}else p=add(p,"null");p=add(p,",\"dhcp\":");p=add(p,net_dhcp_ready()?"true":"false");p=add(p,",\"lease_seconds\":");p=num(p,net_lease_seconds());add(p,"}");reply(200,body);return;}
if(eq(path,"/system/memory")){if(!get){err(405,"GET required");return;}PmmStats m=rest_memory_stats();char*p=add(body,"{\"pmm_ready\":");p=add(p,rest_memory_ok()?"true":"false");p=add(p,",\"page_size\":4096,\"usable_bytes\":");p=num(p,m.usable);p=add(p,",\"reserved_bytes\":");p=num(p,m.reserved);p=add(p,",\"allocated_bytes\":");p=num(p,m.allocated);p=add(p,",\"free_bytes\":");p=num(p,m.free);p=add(p,",\"vmm_ready\":");p=add(p,kernel_heap_ready()?"true":"false");p=add(p,",\"heap_virtual_bytes\":");p=num(p,kernel_heap_stats().usable);p=add(p,",\"heap_allocated_bytes\":");p=num(p,kernel_heap_stats().allocated);p=add(p,",\"mapped_end\":");p=num(p,physical_mapped_end());p=add(p,",\"high_test_address\":");p=num(p,physical_high_test());p=add(p,",\"allocator_capacity\":");p=num(p,physical_capacity());p=add(p,",\"memory_source\":\"");p=add(p,physical_source()==1?"e820":physical_source()==2?"fdt":physical_source()==3?"launcher":physical_source()==4?"uefi":"unknown");add(p,"\"}");reply(200,body);return;}
if(eq(path,"/clock")){if(!get){err(405,"GET required");return;}char*p=add(body,"{\"tsc\":");p=num(p,rest_ticks());p=add(p,",\"workers\":");p=num(p,rest_workers());add(p,"}");reply(200,body);return;}
if(eq(path,"/health")||eq(path,"/v1/models")){if(!get){err(405,"GET required");return;}if(eq(path,"/health")){char*p=add(body,"{\"status\":\"ok\",\"os\":\"AICore 0.10-net\",\"qwen_loaded\":");p=add(p,rest_qwen_context()?"true":"false");p=add(p,",\"chat_ready\":");p=add(p,rest_chat_ready()?"true":"false");p=add(p,",\"context_window\":");p=num(p,rest_qwen_context());p=add(p,",\"max_output_tokens\":");p=num(p,rest_chat_ready()?REST_CHAT_MAX_TOKENS:0);
#ifdef __aarch64__
p=add(p,",\"arch\":\"arm64\"");
#else
p=add(p,",\"arch\":\"x86_64\"");
#endif
p=add(p,",\"backend\":\"");p=add(p,rest_backend());p=add(p,"\",\"selftests\":");p=add(p,rest_selftest_ok()?"true":"false");p=add(p,",\"workers\":");p=num(p,rest_workers());
p=add(p,",\"transport\":");p=add(p,net_write?"\"native-tcp\"":"\"serial\"");p=add(p,",\"streaming\":");p=add(p,rest_chat_ready()?"true":"false");add(p,"}");reply(200,body);}else if(eq(rest_model_format(),"gguf"))reply(200,"{\"object\":\"list\",\"data\":[{\"id\":\"aicore-tiny\",\"object\":\"model\"},{\"id\":\"aicore-gguf\",\"object\":\"model\"}]}");else if(rest_chat_ready())reply(200,"{\"object\":\"list\",\"data\":[{\"id\":\"aicore-tiny\",\"object\":\"model\"},{\"id\":\"aicore-aqw\",\"object\":\"model\"},{\"id\":\"qwen3:0.6b\",\"object\":\"model\"}]}");else reply(200,rest_qwen_context()?"{\"object\":\"list\",\"data\":[{\"id\":\"aicore-tiny\",\"object\":\"model\"},{\"id\":\"aicore-aqw\",\"object\":\"model\"}]}":"{\"object\":\"list\",\"data\":[{\"id\":\"aicore-tiny\",\"object\":\"model\"}]}");return;}
if(eq(path,"/v1/tokenize")){Input i;unsigned ids[128];if(!post||needed==header||!parse(req+header,&i)||i.seen!=1){err(400,"POST prompt required");return;}int n=rest_tokenize(i.prompt,ids,128);if(n<0){err(400,"tokenizer unavailable or prompt too long");return;}char*p=add(body,"{\"tokens\":[");for(int j=0;j<n;j++){if(j)*p++=',';p=num(p,ids[j]);}add(p,"]}");reply(200,body);return;}
int tiny=eq(path,"/v1/completions"),qw=eq(path,"/v1/token-completions"),chat=eq(path,"/v1/chat/completions");if(!tiny&&!qw&&!chat){err(404,"unknown endpoint");return;}if(!post){err(405,"POST required");return;}if(needed==header){err(411,"Content-Length body required");return;}Input i;if(!parse(req+header,&i)){err(400,"invalid JSON or unsupported fields");return;}if(chat){char *text=rest_chat_text;unsigned input,output;int stop;if(!(i.seen&16)||(i.seen&9)||(i.model[0]&&!eq(i.model,chat_model_id())&&(!eq(chat_model_id(),"qwen3:0.6b")||!eq(i.model,"aicore-aqw")))){err(400,"single user message required");return;}if(!rest_chat_ready()){err(503,"native tokenizer not loaded");return;}if(i.stream){if(!eqn(end,"HTTP/1.1",8)){err(400,"stream requires HTTP/1.1");return;}sse_chat(i.prompt,i.max);return;}if(!rest_chat(i.prompt,i.max,text,REST_CHAT_TEXT_CAP,&input,&output,&stop)){err(400,"invalid chat prompt or context");return;}char*p=add(body,"{\"id\":\"chatcmpl-aicore\",\"object\":\"chat.completion\",\"created\":0,\"model\":\"");p=add(p,chat_model_id());p=add(p,"\",\"choices\":[{\"index\":0,\"message\":{\"role\":\"assistant\",\"content\":\"");p=json_text(p,text);p=add(p,stop?"\"},\"finish_reason\":\"stop\"}],\"usage\":{\"prompt_tokens\":" : "\"},\"finish_reason\":\"length\"}],\"usage\":{\"prompt_tokens\":");p=num(p,input);p=add(p,",\"completion_tokens\":");p=num(p,output);p=add(p,",\"total_tokens\":");p=num(p,input+output);add(p,"}}");reply(200,body);return;}if(i.max>64){err(400,"legacy endpoints allow at most 64 output tokens");return;}if(i.seen&(16|32|64)){err(400,"chat fields only supported in chat");return;}if(tiny){char text[512];if(!(i.seen&1)||(i.seen&8)||(i.model[0]&&!eq(i.model,"aicore-tiny"))||!rest_tiny(i.prompt,i.max,text,sizeof text)){err(400,"invalid tiny prompt or context");return;}char*p=add(body,"{\"object\":\"text_completion\",\"model\":\"aicore-tiny\",\"choices\":[{\"index\":0,\"text\":\"");p=add(p,text);add(p,"\"}]}");reply(200,body);}else{unsigned out[64];const char*id=eq(rest_model_format(),"gguf")?"aicore-gguf":"aicore-aqw";if(!(i.seen&8)||(i.seen&1)||(i.model[0]&&!eq(i.model,id))){err(400,"tokens required");return;}if(!rest_qwen_context()){err(503,"load model first");return;}if(!rest_qwen(i.ids,i.n,i.max,out)){err(400,"invalid tokens or context");return;}char*p=add(body,"{\"model\":\"");p=add(p,id);p=add(p,"\",\"tokens\":[");for(unsigned j=0;j<i.max;j++){if(j)*p++=',';p=num(p,out[j]);}p=add(p,"],\"workers\":");p=num(p,rest_workers());p=add(p,",\"prefill_ticks\":");p=num(p,rest_prefill());p=add(p,",\"decode_ticks\":");p=num(p,rest_decode());add(p,"}");reply(200,body);}}
static int headers(void){unsigned pos=0,cl=0,seen=0;while(pos+1<header&&!(req[pos]=='\r'&&req[pos+1]=='\n'))pos++;pos+=2;while(pos+2<header){unsigned s=pos;while(pos+1<header&&!(req[pos]=='\r'&&req[pos+1]=='\n'))pos++;if(pos==s)break;unsigned n=pos-s;if(n>=18&&ci(req+s,"Transfer-Encoding:",18)){err(501,"chunked requests unsupported");return 0;}if(n>=7&&ci(req+s,"Expect:",7)){err(501,"Expect unsupported");return 0;}if(n>=15&&ci(req+s,"Content-Length:",15)){const char*p=req+s+15;if(seen++||!integer(&p,&cl)){err(400,"invalid Content-Length");return 0;}while(*p==' '||*p=='\t')p++;if(p!=req+pos){err(400,"invalid Content-Length");return 0;}}pos+=2;}if(cl>LIMIT-header-1){err(413,"request too large");return 0;}needed=header+cl;return 1;}
void rest_reset(void){used=header=needed=0;}
void rest_init(void){
#ifndef __aarch64__
network_access=!uefi_boot; /* legacy BIOS dev path; consumer UEFI denied by default */
if(!uefi_boot){ob(UART+1,0);ob(UART+3,0x80);ob(UART,1);ob(UART+1,0);ob(UART+3,3);ob(UART+2,0xc7);ob(UART+4,0x0b);}
#else
network_access=1; /* legacy ARM development path */
#endif
rest_reset();}
static void feed(char c){do{if(!c){err(400,"NUL byte");rest_reset();continue;}if(used>=LIMIT-1){err(413,"request too large");rest_reset();continue;}req[used++]=c;req[used]=0;if(!header&&used>=4&&eqn(req+used-4,"\r\n\r\n",4)){header=used;if(!headers()){rest_reset();continue;}}if(header&&used==needed){dispatch();rest_reset();}}while(0);}
void rest_poll(void){while(rx_ready())feed((char)rx());}
void rest_network_request(const unsigned char *data,size_t n,void(*write)(unsigned char),void(*flush)(void)){rest_reset();net_write=write;net_flush=flush;if(!network_access){err(403,"Network HTTP disabled by local policy");rest_reset();net_write=0;net_flush=0;return;}for(size_t i=0;i<n;i++){feed((char)data[i]);if(!used)break;}if(used)err(400,"incomplete HTTP request");rest_reset();net_write=0;net_flush=0;}
