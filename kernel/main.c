#include "model.h"
#include "cpu.h"
#include "qwen.h"
#include "qw_fixture.h"
#include "rest.h"
#include "smp.h"
#include "pool.h"
#include "tokenizer.h"
#include "pmm.h"
#include "vmm.h"
#include "interrupt.h"
#include "discovery.h"
#include "vfs.h"
#include "rtl8139.h"
#include "tcp.h"
static Tok tokenizer;
static Dot32 active_dot;
static QWModel qw_test_model;
static QWState qw_test_state;
static unsigned char qw_work[16384] __attribute__((aligned(16)));
static int qw_test(void){float logits[32];unsigned tokens[]={3,7,12,5};if(!qw_open(&qw_test_model,qw_fixture,sizeof qw_fixture)||!qw_init(&qw_test_state,&qw_test_model,8,qw_work,sizeof qw_work,active_dot))return 0;for(unsigned t=0;t<4;t++){if(!qw_step(&qw_test_state,tokens[t],logits))return 0;for(unsigned i=0;i<32;i++){float d=logits[i]-qw_expected[t][i];if(d<0)d=-d;if(!(d<0.0001f))return 0;}}return 1;}
/* Matrix large enough to force pool dispatch, verified against serial. */
static Q8 smp_w[256*8],smp_x[8];
static float smp_out[256],smp_ref[256];
static int smp_test(void){for(unsigned i=0;i<256*8;i++){smp_w[i].scale=0x2500+i%400;for(unsigned j=0;j<32;j++)smp_w[i].v[j]=(int8_t)(i*71+j*13);}for(unsigned i=0;i<8;i++)smp_x[i]=smp_w[i];q8_matvec_local(smp_w,smp_x,smp_ref,256,256,active_dot);q8_matvec(smp_w,smp_x,smp_out,256,256,active_dot);for(unsigned i=0;i<256;i++)if(smp_out[i]!=smp_ref[i])return 0;return 1;}
#ifdef __aarch64__
#include "arm64/platform.h"
static void serial_init(void){arm_uart_init();}
static void raw(char c){if(!arm_api_mode()||arm_network_mode())arm_uart_put((unsigned char)c);}
static void put(char c){if(c=='\n')raw('\r');raw(c);}
static void print(const char *s){while(*s)put(*s++);}
static char get(void){while(!arm_uart_ready()){nic_poll();tcp_service();arm_yield();}return (char)arm_uart_get();}
#else
#define COM 0x3f8
static inline void outb(unsigned short p,unsigned char v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline unsigned char inb(unsigned short p){unsigned char v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static void serial_init(void){outb(COM+1,0);outb(COM+3,0x80);outb(COM,1);outb(COM+1,0);outb(COM+3,3);outb(COM+2,0xc7);outb(COM+4,0x0b);}
static void raw(char c){while(!(inb(COM+5)&0x20))__asm__ volatile("pause");outb(COM,(unsigned char)c);}
static void put(char c){if(c=='\n')raw('\r');raw(c);}
static void print(const char *s){while(*s)put(*s++);}
static char get(void){while(!(inb(COM+5)&1)){nic_poll();tcp_service();rest_poll();__asm__ volatile("pause");}return (char)inb(COM);}
#endif
/* Emergency output uses the architecture console. Unexpected exceptions halt. */
static void hex64(uint64_t v){const char*h="0123456789abcdef";for(int i=60;i>=0;i-=4)put(h[(v>>i)&15]);}
void exception_report(uint64_t vector,uint64_t error,uint64_t pc,uint64_t addr){
#ifdef __aarch64__
    if(arm_api_mode()){const char*s="FATAL CPU exception\n";while(*s)arm_uart_put(*s++);return;}
#endif
    print("FATAL CPU exception vector=");hex64(vector);print(" error=");hex64(error);print(" pc=");hex64(pc);print(" addr=");hex64(addr);put('\n');
}
static void line(char *s,unsigned cap){unsigned n=0;for(;;){char c=get();if(c=='\n'||c=='\r'){put('\n');s[n]=0;return;}if(c==8||c==127){if(n){--n;print("\b \b");}}else if((unsigned char)c>=32&&(unsigned char)c!=127&&n+1<cap){s[n++]=c;put(c);}}}
static char *word(char **p){while(**p==' ')++*p;if(!**p)return 0;char *s=*p;while(**p&&**p!=' ')++*p;if(**p)*(*p)++=0;return s;}
/* Experimental direct-RAM model handoff, no disk driver or guest copy. */
#ifdef __aarch64__
#define MODEL_BASE ((uintptr_t)ARM_MODEL_BASE)
#define MAP_END ((uintptr_t)ARM_RAM_END)
#else
#define MODEL_BASE ((uintptr_t)0x1000000)
#define MAP_END ((uintptr_t)0x40000000)
#endif
typedef struct __attribute__((packed)){uint64_t base,len;uint32_t type,attr;} E820;
static QWModel live_model;
static QWState live_state;
static void *live_work;
static size_t live_work_size;
static float *live_logits;
static unsigned live_cap;
static uint64_t live_pages;
static Pmm memory;
static int memory_ok;
PmmStats rest_memory_stats(void){return pmm_stats(&memory);}
int rest_memory_ok(void){return memory_ok;}
static int decimal(const char*s,unsigned*out){if(!s||!*s)return 0;unsigned v=0;while(*s){unsigned d=(unsigned)(*s++-'0');if(d>9||v>(0xffffffffu-d)/10)return 0;v=v*10+d;}*out=v;return 1;}
static void putnum(unsigned v){char b[10];unsigned n=0;do{b[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)put(b[--n]);}
#ifdef __aarch64__
static uintptr_t ram_end(uintptr_t base){return arm_config_ok()&&base>=MODEL_BASE&&base<MAP_END?MAP_END:0;}
#else
static uintptr_t ram_end(uintptr_t base){unsigned n=*(volatile uint16_t*)0x4ff0;const volatile E820 *map=(const volatile E820*)0x5000;if(n>64)return 0;uintptr_t end=0;for(unsigned i=0;i<n;i++){uint64_t b=map[i].base,len=map[i].len;if(map[i].type==1&&(map[i].attr&1)&&b<=base&&len>base-b){uint64_t e=b+len;if(e<b)continue;if(e>MAP_END)e=MAP_END;if(e>end)end=(uintptr_t)e;}}/* Reject any overlapping reserved region, even within an available span. */for(unsigned i=0;i<n;i++){uint64_t b=map[i].base,len=map[i].len,e=b+len;if((map[i].type!=1||!(map[i].attr&1))&&len&&e>=b&&b<end&&e>base){if(b<=base)return 0;end=(uintptr_t)b;}}return end;}
#endif
/* Limit allocations to RAM mapped by current boot code. Keep all bootstrap
   structures below MODEL_BASE reserved, including stacks and page tables. */
static int memory_init(void){
#ifdef __aarch64__
    PmmRegion r={0x40000000ULL,ARM_RAM_END-0x40000000ULL,1};
    if(!arm_config_ok()||!pmm_init(&memory,&r,1,0x40000000ULL,MAP_END))return 0;
#else
    unsigned n=*(volatile uint16_t*)0x4ff0;
    const volatile E820 *map=(const volatile E820*)0x5000;
    PmmRegion r[64];if(!n||n>64)return 0;
    for(unsigned i=0;i<n;i++)r[i]=(PmmRegion){map[i].base,map[i].len,map[i].type==1&&(map[i].attr&1)};
    if(!pmm_init(&memory,r,n,0x100000,MAP_END))return 0;
#endif
    return pmm_reserve(&memory,0,MODEL_BASE)&&pmm_selftest(&memory);
}
static void load_qwen(char *p){live_cap=0;tokenizer.h=0;if(live_pages){if(!pmm_free(&memory,(uintptr_t)live_work,live_pages)){memory_ok=0;return;}live_pages=0;}unsigned cap;if(!decimal(word(&p),&cap)||word(&p)||!cap||cap>32768){print("Usage: qload CONTEXT\n");return;}uintptr_t end=ram_end(MODEL_BASE);if(!memory_ok||end<MODEL_BASE+16){print("No configured RAM range for model.\n");return;}const uint64_t *h=(const uint64_t*)MODEL_BASE;uint64_t size=h[1];if(h[0]!=0x314d415257514341ull||size>end-MODEL_BASE-16||size<32){print("No valid RAM payload. Use QEMU loader.\n");return;}if(!qw_open(&live_model,(const void*)(MODEL_BASE+16),(size_t)size)){print("Invalid AQW model.\n");return;}uintptr_t tail=(MODEL_BASE+16+(uintptr_t)size+3)&~(uintptr_t)3;
if(tail<=end&&end-tail>=4&&*(const uint32_t*)tail==0x314b5441u){if(!tok_open(&tokenizer,(const void*)tail,end-tail)||tokenizer.h[2]>live_model.c.vocab){tokenizer.h=0;print("Invalid tokenizer payload.\n");return;}tail+=tokenizer.size;}
/* Pin the immutable RAM payload; workspace/KV/logits are PMM allocations. */
if(tail<MODEL_BASE||tail>end||!pmm_reserve(&memory,MODEL_BASE,tail-MODEL_BASE)){tokenizer.h=0;print("Cannot reserve model payload.\n");return;}
size_t need=qw_workspace(&live_model,cap),logit=(size_t)live_model.c.vocab*sizeof(float);if(!need||need>SIZE_MAX-3||((need+3)&~(size_t)3)>SIZE_MAX-logit){tokenizer.h=0;return;}size_t bytes=((need+3)&~(size_t)3)+logit;uint64_t pages=bytes/PMM_PAGE+(bytes%PMM_PAGE!=0),w=pmm_alloc(&memory,pages);if(!w){tokenizer.h=0;print("Insufficient mapped RAM for context.\n");return;}live_pages=pages;live_work=(void*)(uintptr_t)w;live_work_size=need;live_logits=(float*)(uintptr_t)(w+((need+3)&~(size_t)3));live_cap=cap;if(tokenizer.h)print("Native tokenizer: ready\n");print("AQW model ready; direct RAM, context ");putnum(cap);put('\n');}
static int disk_model;
int model_from_disk(void){return disk_model;}
/* On x86 only, optional second IDE disk. Never overwrite a RAM-loaded model. */
static int disk_load(void){if(!memory_ok||live_cap)return 0;uintptr_t end=ram_end(MODEL_BASE);if(end<MODEL_BASE+16||*(const uint64_t*)MODEL_BASE==0x314d415257514341ull)return 0;BlockDevice d;AicFs f;uint64_t h[2];if(!ata_open(&d)||!vfs_mount(&f,d)||f.bytes>end-MODEL_BASE||!vfs_read(&f,0,h,sizeof h)||h[0]!=0x314d415257514341ull||h[1]<32||h[1]>f.bytes-16)return 0;
    if(!pmm_reserve(&memory,MODEL_BASE,f.bytes))return 0;
    if(!vfs_read(&f,0,(void*)MODEL_BASE,(size_t)f.bytes)){*(volatile uint64_t*)MODEL_BASE=0;return 0;}
    char c[]="1024";load_qwen(c);if(!live_cap){*(volatile uint64_t*)MODEL_BASE=0;return 0;}disk_model=1;return 1;}
static void run_qwen(char *p){unsigned n,t,used=0;char*s;if(!live_cap){print("Run qload first.\n");return;}if(!decimal(word(&p),&n)||!n||n>=live_cap){print("Usage: qrun N TOKEN_ID...\n");return;}if(!qw_init(&live_state,&live_model,live_cap,live_work,live_work_size,active_dot)){print("Workspace error.\n");return;}while((s=word(&p))){if(!decimal(s,&t)||t>=live_model.c.vocab||used>=live_cap-n){print("Invalid token or context overflow.\n");return;}if(!qw_step(&live_state,t,live_logits)){print("Inference error.\n");return;}used++;}if(!used){print("Prompt token required.\n");return;}print("Tokens: ");for(unsigned i=0;i<n;i++){unsigned best=0;for(unsigned j=1;j<live_model.c.vocab;j++)if(live_logits[j]>live_logits[best])best=j;putnum(best);put(' ');if(i+1<n&&!qw_step(&live_state,best,live_logits)){print("Context error.\n");return;}}put('\n');}
static void generate(char *p){unsigned ids[T]={0},n=1;char *s;while((s=word(&p))){int id=ai_token(s);if(id<0){print("Unknown token: ");print(s);print("\nUse vocab.\n");return;}if(n>=T){print("Context full (7 prompt tokens max).\n");return;}ids[n++]=(unsigned)id;}
    print("AI: ");for(unsigned i=1;i<n;i++){print(vocab[ids[i]]);put(' ');}while(n<=T){unsigned id=ai_next(ids,n);if(id==1)break;print(vocab[id]);put(' ');if(n==T)break;ids[n++]=id;}put('\n');}
static int boot_ok;
int rest_selftest_ok(void){return boot_ok;}
const char *rest_backend(void){
#ifdef __aarch64__
return active_dot==dot_arm_dp?"ARM-DotProd":active_dot==dot_arm_neon?"ARM-NEON":"scalar";
#else
return active_dot==dot_vnni?"AVX-VNNI":active_dot==dot_avx2?"AVX2":"scalar";
#endif
}
#ifdef __aarch64__
#define ARCH_LABEL "ARM64"
#define ARCH_VERSION "0.7-arm-preview"
#define ARCH_REST "PL011 HTTP ready (host TCP serial transport)."
#define ARCH_HALT "wfe"
#else
#define ARCH_LABEL "x86-64"
#define ARCH_VERSION "0.5-chat"
#define ARCH_REST "COM2 HTTP ready (host TCP serial transport)."
#define ARCH_HALT "cli; hlt"
#endif
void kmain(void){serial_init();rest_init();int irq=interrupt_init();hardware_discover();active_dot=cpu_dot(1);unsigned cores=smp_start(active_dot);print("\nAICore OS " ARCH_VERSION " | native " ARCH_LABEL "\nNo host OS inside this VM.\nCPU inference: float32 + Q8 primitives\nModel: tiny original causal Transformer\nReference logits: ");int a=ai_selftest(),bq=q8_selftest(active_dot),q=qw_test();print(a?"PASS\n":"FAIL\n");print("Q8 backend: ");print(rest_backend());put('\n');print(bq?"Q8 selftest: PASS\n":"Q8 selftest: FAIL\n");print(q?"Qwen architecture fixture: PASS\n":"Qwen architecture fixture: FAIL\n");print("AI workers: ");putnum(cores);put('\n');int sm=smp_test();memory_ok=memory_init();boot_ok=a&&bq&&q&&sm&&memory_ok&&irq!=0;print(sm?"AI worker matrix selftest: PASS\n":"AI worker matrix selftest: FAIL\n");print(memory_ok?"PMM selftest: PASS\n":"PMM selftest: FAIL\n");if(memory_ok&&ram_end(MODEL_BASE)>=MODEL_BASE+16 && *(const uint64_t*)MODEL_BASE==0x314d415257514341ull){char c[]="1024";load_qwen(c);}int vm=memory_ok?kernel_heap_init(&memory):0;print(vm>0?"VMM selftest: PASS\n":vm<0?"VMM selftest: SKIP (host harness)\n":"VMM selftest: FAIL\n");if(!vm)boot_ok=0;print(irq>0?"Interrupt selftest: PASS\n":irq<0?"Interrupt selftest: SKIP (host harness)\n":"Interrupt selftest: FAIL\n");if(memory_ok&&!live_cap&&disk_load())print("Model loaded from AICFS disk\n");if(memory_ok)nic_init(&memory);if(nic_ready())print("Native TCP HTTP ready on guest port 8080\n");print("REST: " ARCH_REST "\nType help.\n");
#ifdef __aarch64__
if(!boot_ok){live_cap=0;tokenizer.h=0;}
if(arm_api_mode()){for(;;){nic_poll();tcp_service();if(!arm_network_mode())rest_poll();arm_yield();}}
#endif
char b[1024];for(;;){print("ai> ");line(b,sizeof b);char *p=b,*cmd=word(&p);if(!cmd)continue;if(eq(cmd,"help"))print("help | status | vocab | gen [tokens] | test | qtest | qwtest | qload CONTEXT | qrun N TOKEN_ID... | chat TEXT | mem | hardware | restreset | halt\n");else if(eq(cmd,"status")){print("64-bit long mode; AI workers: ");putnum(pool_count());put('\n');}else if(eq(cmd,"vocab")){for(unsigned i=2;i<V;i++){print(vocab[i]);put(' ');}put('\n');}else if(eq(cmd,"gen"))generate(p);else if(eq(cmd,"test"))print(ai_selftest()?"PASS\n":"FAIL\n");else if(eq(cmd,"qtest"))print(q8_selftest(active_dot)?"PASS\n":"FAIL\n");else if(eq(cmd,"qwtest"))print(qw_test()?"PASS\n":"FAIL\n");else if(eq(cmd,"qload"))load_qwen(p);else if(eq(cmd,"qrun"))run_qwen(p);else if(eq(cmd,"chat")){char *answer=rest_chat_text;unsigned input,output;int stop;if(rest_chat(p,REST_CHAT_MAX_TOKENS,answer,REST_CHAT_TEXT_CAP,&input,&output,&stop)){print("AI: ");print(answer);put('\n');}else print("Chat unavailable or prompt/context invalid.\n");}else if(eq(cmd,"mem")){PmmStats m=rest_memory_stats();print("Free KiB: ");putnum(m.free/1024);print(" Allocated KiB: ");putnum(m.allocated/1024);print(" Reserved KiB: ");putnum(m.reserved/1024);put('\n');}else if(eq(cmd,"hardware")){HardwareInfo h=hardware_info();print("PCI devices: ");putnum(h.pci_devices);print(" ACPI tables: ");putnum(h.acpi_tables);print(" FDT nodes: ");putnum(h.fdt_nodes);print(" NIC: ");putnum(nic_ready());put('\n');}else if(eq(cmd,"restreset")){rest_reset();print("REST parser reset.\n");}else if(eq(cmd,"halt")){print("Halted.\n");for(;;)__asm__ volatile(ARCH_HALT);}else print("Unknown command.\n");}}

static uint64_t ticks(void){
#ifdef __aarch64__
return arm_ticks();
#else
unsigned a,d;__asm__ volatile("lfence; rdtsc; lfence":"=a"(a),"=d"(d)::"memory");return ((uint64_t)d<<32)|a;
#endif
}
static uint64_t last_prefill,last_decode;
unsigned rest_workers(void){return pool_count();}
uint64_t rest_ticks(void){return ticks();}
uint64_t rest_prefill(void){return last_prefill;}
uint64_t rest_decode(void){return last_decode;}
unsigned rest_qwen_context(void){return live_cap;}
int rest_qwen(const unsigned *ids,unsigned n,unsigned max,unsigned *out){if(!live_cap||!n||!max||max>=live_cap||n>live_cap-max)return 0;for(unsigned i=0;i<n;i++)if(ids[i]>=live_model.c.vocab)return 0;if(!qw_init(&live_state,&live_model,live_cap,live_work,live_work_size,active_dot))return 0;uint64_t t=ticks();for(unsigned i=0;i<n;i++)if(!qw_step(&live_state,ids[i],i+1==n?live_logits:0))return 0;last_prefill=ticks()-t;t=ticks();for(unsigned i=0;i<max;i++){unsigned best=0;for(unsigned j=1;j<live_model.c.vocab;j++)if(live_logits[j]>live_logits[best])best=j;out[i]=best;if(i+1<max&&!qw_step(&live_state,best,live_logits))return 0;}last_decode=ticks()-t;return 1;}
int rest_tiny(const char *prompt,unsigned max,char *out,size_t cap){unsigned ids[T]={0},n=1,w=0;char token[32];while(*prompt){while(*prompt==' ')prompt++;if(!*prompt)break;unsigned k=0;while(*prompt&&*prompt!=' '){if(k+1>=sizeof token)return 0;token[k++]=*prompt++;}token[k]=0;int id=ai_token(token);if(id<0||n>=T)return 0;ids[n++]=(unsigned)id;}if(n==1)return 0;while(max--){unsigned id=ai_next(ids,n);if(id==1)break;const char *v=vocab[id];if(w){if(w+1>=cap)return 0;out[w++]=' ';}while(*v){if(w+1>=cap)return 0;out[w++]=*v++;}if(n==T)break;ids[n++]=id;}out[w]=0;return 1;}

int rest_chat_ready(void){return live_cap&&tokenizer.h!=0;}
static int chat_run(const char *prompt,unsigned max,char *out,size_t cap,RestChatEmit emit,unsigned *input,unsigned *output,int *stop){
 unsigned ids[128];TokDecoder decoder={{0},0};unsigned written=0;if(!rest_chat_ready()||!max||max>REST_CHAT_MAX_TOKENS||!cap)return 0;
 int n=tok_chat(&tokenizer,prompt,ids,128);if(n<=0||(unsigned)n+max>live_cap)return 0;
 if(!qw_init(&live_state,&live_model,live_cap,live_work,live_work_size,active_dot))return 0;
 if(emit)emit(0);
 uint64_t t=ticks();for(int i=0;i<n;i++)if(!qw_step(&live_state,ids[i],i+1==n?live_logits:0))return 0;
 last_prefill=ticks()-t;t=ticks();unsigned count=0;*stop=0;
 for(unsigned i=0;i<max;i++){
  unsigned best=0;for(unsigned j=1;j<live_model.c.vocab;j++)if(live_logits[j]>live_logits[best])best=j;
  count++;if(tok_stop(&tokenizer,best)){*stop=1;break;}
  char *dst=out+written;int k=tok_decode_part(&tokenizer,&decoder,best,0,dst,(unsigned)(cap-written));if(k<0)return 0;
  if(emit){if(k)emit(dst);}else written+=(unsigned)k;
  if(i+1<max&&!qw_step(&live_state,best,live_logits))return 0;
 }
 char *dst=out+written;int k=tok_decode_part(&tokenizer,&decoder,0,1,dst,(unsigned)(cap-written));if(k<0)return 0;
 if(emit&&k)emit(dst);
 last_decode=ticks()-t;*input=n;*output=count;return 1;
}
int rest_chat(const char *prompt,unsigned max,char *out,size_t cap,unsigned *input,unsigned *output,int *stop){return chat_run(prompt,max,out,cap,0,input,output,stop);}
int rest_chat_stream(const char *prompt,unsigned max,RestChatEmit emit,unsigned *input,unsigned *output,int *stop){return emit&&chat_run(prompt,max,rest_chat_text,REST_CHAT_TEXT_CAP,emit,input,output,stop);}
