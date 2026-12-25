#include "agent.h"
typedef struct {const char *phrase;AdeAgentAction action;} Alias;
static const Alias aliases[]={
 {"open files",ADE_AGENT_FILES},{"show files",ADE_AGENT_FILES},{"mo tep",ADE_AGENT_FILES},{"mo thu muc",ADE_AGENT_FILES},
 {"open settings",ADE_AGENT_SETTINGS},{"mo cai dat",ADE_AGENT_SETTINGS},
 {"check network",ADE_AGENT_NETWORK},{"check internet",ADE_AGENT_NETWORK},{"kiem tra mang",ADE_AGENT_NETWORK},
 {"show memory",ADE_AGENT_MEMORY},{"check ram",ADE_AGENT_MEMORY},{"kiem tra ram",ADE_AGENT_MEMORY},
 {"open models",ADE_AGENT_MODELS},{"mo model",ADE_AGENT_MODELS},
 {"dim wallpaper",ADE_AGENT_DIM},{"lam toi hinh nen",ADE_AGENT_DIM},
 {"normal wallpaper",ADE_AGENT_STANDARD},{"khoi phuc hinh nen",ADE_AGENT_STANDARD},
 {"ask ai",ADE_AGENT_CHAT},{"hoi ai",ADE_AGENT_CHAT}
};
static int equal(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int prefix(const char *a,const char *b){while(*b&&*a==*b){a++;b++;}return !*b;}
/* Strict UTF-8 decoding: reject overlong sequences, surrogates and truncation. */
static unsigned decode(const unsigned char **p){
 const unsigned char *s=*p;unsigned c=*s++,n,min;
 if(c<128){*p=s;return c;}
 if(c>=0xc2&&c<=0xdf){n=1;min=0x80;c&=31;}
 else if(c>=0xe0&&c<=0xef){n=2;min=0x800;c&=15;}
 else if(c>=0xf0&&c<=0xf4){n=3;min=0x10000;c&=7;}
 else return 0xffffffffu;
 while(n--){unsigned b=*s;if((b&0xc0)!=0x80)return 0xffffffffu;s++;c=(c<<6)|(b&63);}
 if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return 0xffffffffu;
 *p=s;return c;
}
static unsigned fold(unsigned c){
 switch(c){
 case 0xe0:case 0xe1:case 0x1ea3:case 0xe3:case 0x1ea1:case 0x103:case 0x1eb1:case 0x1eaf:case 0x1eb3:case 0x1eb5:case 0x1eb7:case 0xe2:case 0x1ea7:case 0x1ea5:case 0x1ea9:case 0x1eab:case 0x1ead:case 0xc0:case 0xc1:case 0x1ea2:case 0xc3:case 0x1ea0:case 0x102:case 0x1eb0:case 0x1eae:case 0x1eb2:case 0x1eb4:case 0x1eb6:case 0xc2:case 0x1ea6:case 0x1ea4:case 0x1ea8:case 0x1eaa:case 0x1eac:return 'a';
 case 0xe8:case 0xe9:case 0x1ebb:case 0x1ebd:case 0x1eb9:case 0xea:case 0x1ec1:case 0x1ebf:case 0x1ec3:case 0x1ec5:case 0x1ec7:case 0xc8:case 0xc9:case 0x1eba:case 0x1ebc:case 0x1eb8:case 0xca:case 0x1ec0:case 0x1ebe:case 0x1ec2:case 0x1ec4:case 0x1ec6:return 'e';
 case 0xec:case 0xed:case 0x1ec9:case 0x129:case 0x1ecb:case 0xcc:case 0xcd:case 0x1ec8:case 0x128:case 0x1eca:return 'i';
 case 0xf2:case 0xf3:case 0x1ecf:case 0xf5:case 0x1ecd:case 0xf4:case 0x1ed3:case 0x1ed1:case 0x1ed5:case 0x1ed7:case 0x1ed9:case 0x1a1:case 0x1edd:case 0x1edb:case 0x1edf:case 0x1ee1:case 0x1ee3:case 0xd2:case 0xd3:case 0x1ece:case 0xd5:case 0x1ecc:case 0xd4:case 0x1ed2:case 0x1ed0:case 0x1ed4:case 0x1ed6:case 0x1ed8:case 0x1a0:case 0x1edc:case 0x1eda:case 0x1ede:case 0x1ee0:case 0x1ee2:return 'o';
 case 0xf9:case 0xfa:case 0x1ee7:case 0x169:case 0x1ee5:case 0x1b0:case 0x1eeb:case 0x1ee9:case 0x1eed:case 0x1eef:case 0x1ef1:case 0xd9:case 0xda:case 0x1ee6:case 0x168:case 0x1ee4:case 0x1af:case 0x1eea:case 0x1ee8:case 0x1eec:case 0x1eee:case 0x1ef0:return 'u';
 case 0x1ef3:case 0xfd:case 0x1ef7:case 0x1ef9:case 0x1ef5:case 0x1ef2:case 0xdd:case 0x1ef6:case 0x1ef8:case 0x1ef4:return 'y';
 case 0x111:case 0x110:return 'd';
 default:return c;
 }
}
static int normalize(const char *s,char out[ADE_AGENT_INPUT_CAP]){
 unsigned n=0,space=0;
 if(!s)return 0;
 const unsigned char *p=(const unsigned char *)s;
 while(*p){
  unsigned ch=fold(decode(&p));
  if(ch==' '||ch=='\t'){if(n)space=1;continue;}
  if(ch<32||ch>126)return 0;
  if(space){if(n+1>=ADE_AGENT_INPUT_CAP)return 0;out[n++]=' ';space=0;}
  if(n+1>=ADE_AGENT_INPUT_CAP)return 0;
  out[n++]=(char)(ch>='A'&&ch<='Z'?ch+32:ch);
 }
 out[n]=0;return n!=0;
}
void ade_agent_reset(AdeAgent *a){if(a){for(unsigned i=0;i<ADE_AGENT_INPUT_CAP;i++)a->input[i]=0;a->length=0;a->pending=ADE_AGENT_NONE;}}
int ade_agent_edit(AdeAgent *a,int key){
 if(!a)return 0;
 if(key==8){
  if(!a->length||a->length>=ADE_AGENT_INPUT_CAP)return 0;
  unsigned end=a->length,start=end-1;
  while(start&&((unsigned char)a->input[start]&0xc0)==0x80)start--;
  for(unsigned i=start;i<end;i++)a->input[i]=0;
  a->length=start;
 }
 else if(key>=32&&key<=126&&a->length+1<ADE_AGENT_INPUT_CAP){a->input[a->length++]=(char)key;a->input[a->length]=0;}
 else return 0;
 a->pending=ADE_AGENT_NONE;return 1;
}
/* Validate the entire insertion before touching input or authorization.
   This is a text-event boundary, not a raw keyboard byte stream. */
int ade_agent_insert_utf8(AdeAgent *a,const char *text){
 if(!a||!text||!*text||a->length>=ADE_AGENT_INPUT_CAP)return 0;
 const unsigned char *start=(const unsigned char *)text,*p=start;
 while(*p){
  unsigned c=decode(&p);
  if(c==0xffffffffu||c<32||(c>=0x7f&&c<=0x9f)||
     c==0x2028||c==0x2029||(c>=0x202a&&c<=0x202e)||
     (c>=0x2066&&c<=0x2069))return 0;
  if((unsigned)(p-start)>=ADE_AGENT_INPUT_CAP-a->length)return 0;
 }
 unsigned n=(unsigned)(p-start);
 for(unsigned i=0;i<n;i++)a->input[a->length+i]=(char)start[i];
 a->length+=n;a->input[a->length]=0;a->pending=ADE_AGENT_NONE;return 1;
}

/* Explicit Telex mode: bounded, current-word composition. No automatic execution. */
static const unsigned short vn_vowels[24][6]={
 {0x61,0xe1,0xe0,0x1ea3,0xe3,0x1ea1},
 {0x103,0x1eaf,0x1eb1,0x1eb3,0x1eb5,0x1eb7},
 {0xe2,0x1ea5,0x1ea7,0x1ea9,0x1eab,0x1ead},
 {0x65,0xe9,0xe8,0x1ebb,0x1ebd,0x1eb9},
 {0xea,0x1ebf,0x1ec1,0x1ec3,0x1ec5,0x1ec7},
 {0x69,0xed,0xec,0x1ec9,0x129,0x1ecb},
 {0x6f,0xf3,0xf2,0x1ecf,0xf5,0x1ecd},
 {0xf4,0x1ed1,0x1ed3,0x1ed5,0x1ed7,0x1ed9},
 {0x1a1,0x1edb,0x1edd,0x1edf,0x1ee1,0x1ee3},
 {0x75,0xfa,0xf9,0x1ee7,0x169,0x1ee5},
 {0x1b0,0x1ee9,0x1eeb,0x1eed,0x1eef,0x1ef1},
 {0x79,0xfd,0x1ef3,0x1ef7,0x1ef9,0x1ef5},
 {0x41,0xc1,0xc0,0x1ea2,0xc3,0x1ea0},
 {0x102,0x1eae,0x1eb0,0x1eb2,0x1eb4,0x1eb6},
 {0xc2,0x1ea4,0x1ea6,0x1ea8,0x1eaa,0x1eac},
 {0x45,0xc9,0xc8,0x1eba,0x1ebc,0x1eb8},
 {0xca,0x1ebe,0x1ec0,0x1ec2,0x1ec4,0x1ec6},
 {0x49,0xcd,0xcc,0x1ec8,0x128,0x1eca},
 {0x4f,0xd3,0xd2,0x1ece,0xd5,0x1ecc},
 {0xd4,0x1ed0,0x1ed2,0x1ed4,0x1ed6,0x1ed8},
 {0x1a0,0x1eda,0x1edc,0x1ede,0x1ee0,0x1ee2},
 {0x55,0xda,0xd9,0x1ee6,0x168,0x1ee4},
 {0x1af,0x1ee8,0x1eea,0x1eec,0x1eee,0x1ef0},
 {0x59,0xdd,0x1ef2,0x1ef6,0x1ef8,0x1ef4}
};
static int vowel_index(unsigned c,unsigned *row,unsigned *tone){
 for(unsigned i=0;i<24;i++)for(unsigned j=0;j<6;j++)if(vn_vowels[i][j]==c){*row=i;*tone=j;return 1;}
 return 0;
}
static unsigned encode_vn(unsigned c,char out[4]){
 if(c<128){out[0]=(char)c;return 1;}
 if(c<2048){out[0]=(char)(0xc0|(c>>6));out[1]=(char)(0x80|(c&63));return 2;}
 out[0]=(char)(0xe0|(c>>12));out[1]=(char)(0x80|((c>>6)&63));out[2]=(char)(0x80|(c&63));return 3;
}
static int replace_letter(AdeAgent *a,unsigned start,unsigned end,unsigned c){
 char bytes[4];unsigned n=encode_vn(c,bytes),tail=a->length-end;
 if(start+n+tail>=ADE_AGENT_INPUT_CAP)return 0;
 if(n>end-start){for(unsigned i=tail;i>0;i--)a->input[start+n+i-1]=a->input[end+i-1];}
 else {for(unsigned i=0;i<tail;i++)a->input[start+n+i]=a->input[end+i];}
 for(unsigned i=0;i<n;i++)a->input[start+i]=bytes[i];
 unsigned old=a->length;a->length=start+n+tail;
 for(unsigned i=a->length;i<=old;i++)a->input[i]=0;
 a->input[a->length]=0;a->pending=ADE_AGENT_NONE;return 1;
}
int ade_agent_telex_edit(AdeAgent *a,int key){
 if(!a||a->length>=ADE_AGENT_INPUT_CAP)return 0;
 if(key<32||key>126||!a->length)return ade_agent_edit(a,key);
 unsigned k=(unsigned)key;if(k>='A'&&k<='Z')k+=32;
 unsigned tone=k=='s'?1:k=='f'?2:k=='r'?3:k=='x'?4:k=='j'?5:0;
 unsigned start=0,end=0,row=0,oldtone=0,last=0,laststart=0,lastend=0;
 int found=0,priority=0;
 const unsigned char *base=(const unsigned char *)a->input,*p=base;
 while(*p){
  unsigned off=(unsigned)(p-base),c=decode(&p),r,t;
  if(c==0xffffffffu)return 0;
  unsigned f=fold(c);if(f>='A'&&f<='Z')f+=32;
  if(f<'a'||f>'z'){found=0;priority=0;}
  else if(vowel_index(c,&r,&t)){
   unsigned v=r%12;int shaped=v==1||v==2||v==4||v==7||v==8||v==10;
   /* Common falling diphthongs (ai, oi, au, ay...) keep tone on the first vowel. */
   int trailing_glide=found&&end==off&&!shaped&&(v==5||v==9||v==11);
   if(!trailing_glide&&(!found||shaped||!priority)){start=off;end=(unsigned)(p-base);row=r;oldtone=t;found=1;priority=shaped;}
  }
  last=c;laststart=off;lastend=(unsigned)(p-base);
 }
 if(tone&&found&&oldtone!=tone)return replace_letter(a,start,end,vn_vowels[row][tone]);
 if(k=='d'&&(last=='d'||last=='D'))return replace_letter(a,laststart,lastend,last=='D'?0x110:0x111);
 if(found){
  unsigned v=row%12,upper=row-v,next=v;
  if(k=='a'&&v==0&&end==a->length)next=2;
  else if(k=='e'&&v==3&&end==a->length)next=4;
  else if(k=='o'&&v==6&&end==a->length)next=7;
  else if(k=='w'){if(v==0)next=1;else if(v==6)next=8;else if(v==9)next=10;}
  if(next!=v)return replace_letter(a,start,end,vn_vowels[upper+next][oldtone]);
 }
 return ade_agent_edit(a,key);
}
AdeAgentAction ade_agent_parse(const char *input){
 char norm[ADE_AGENT_INPUT_CAP];
 if(!normalize(input,norm))return ADE_AGENT_NONE;
 for(unsigned i=0;i<sizeof aliases/sizeof aliases[0];i++)if(equal(norm,aliases[i].phrase))return aliases[i].action;
 /* No substring routing, shell commands, paths, arbitrary execution or implicit model actions.
    Only explicit question prefixes may route to chat. Everything else is unsupported. */
 if(prefix(norm,"ask ai ")||prefix(norm,"hoi ai ")||prefix(norm,"what ")||prefix(norm,"how ")||prefix(norm,"why ")||prefix(norm,"tai sao ")||prefix(norm,"la gi "))return ADE_AGENT_CHAT;
 return ADE_AGENT_UNSUPPORTED;
}
int ade_agent_plan(const char *input,AdeAgentAction steps[2]){
 char norm[ADE_AGENT_INPUT_CAP];if(!steps||!normalize(input,norm))return 0;
 if(equal(norm,"dim wallpaper and open files")||equal(norm,"lam toi hinh nen va mo tep")){
  steps[0]=ADE_AGENT_DIM;steps[1]=ADE_AGENT_FILES;return 1;
 }
 if(equal(norm,"normal wallpaper and open settings")||equal(norm,"khoi phuc hinh nen va mo cai dat")){
  steps[0]=ADE_AGENT_STANDARD;steps[1]=ADE_AGENT_SETTINGS;return 1;
 }
 if(equal(norm,"normal wallpaper and open files")||equal(norm,"khoi phuc hinh nen va mo tep")){
  steps[0]=ADE_AGENT_STANDARD;steps[1]=ADE_AGENT_FILES;return 1;
 }
 return 0;
}
AdeAgentAction ade_agent_preview(AdeAgent *a){if(!a)return ADE_AGENT_NONE;a->pending=ade_agent_parse(a->input);return a->pending;}
AdeAgentAction ade_agent_confirm(AdeAgent *a){
 if(!a)return ADE_AGENT_NONE;
 AdeAgentAction action=a->pending;a->pending=ADE_AGENT_NONE;
 return action>ADE_AGENT_NONE&&action<ADE_AGENT_UNSUPPORTED&&ade_agent_parse(a->input)==action?action:ADE_AGENT_NONE;
}
void ade_agent_record(AdeAgent *a,AdeAgentAction action){
 if(!a||action<=ADE_AGENT_NONE||action>=ADE_AGENT_UNSUPPORTED)return;
 if(a->history_count<ADE_AGENT_HISTORY_CAP)a->history_count++;
 for(unsigned i=a->history_count-1;i>0;i--)a->history[i]=a->history[i-1];
 a->history[0]=action;
}
const char *ade_agent_label(AdeAgentAction action){
 switch(action){
 case ADE_AGENT_FILES:return "Open Files";
 case ADE_AGENT_SETTINGS:return "Open Settings";
 case ADE_AGENT_NETWORK:return "Open Network diagnostics";
 case ADE_AGENT_MEMORY:return "Show system memory";
 case ADE_AGENT_MODELS:return "Open Model Manager";
 case ADE_AGENT_DIM:return "Set dim wallpaper";
 case ADE_AGENT_STANDARD:return "Set standard wallpaper";
 case ADE_AGENT_CHAT:return "Open local AI Chat";
 case ADE_AGENT_UNSUPPORTED:return "No supported action";
 default:return "No action";
 }
}
