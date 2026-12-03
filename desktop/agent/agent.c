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
static int normalize(const char *s,char out[ADE_AGENT_INPUT_CAP]){
 unsigned n=0,space=0;
 if(!s)return 0;
 for(;*s;s++){
  unsigned ch=(unsigned char)*s;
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
 if(key==8){if(!a->length)return 0;a->input[--a->length]=0;}
 else if(key>=32&&key<=126&&a->length+1<ADE_AGENT_INPUT_CAP){a->input[a->length++]=(char)key;a->input[a->length]=0;}
 else return 0;
 a->pending=ADE_AGENT_NONE;return 1;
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
