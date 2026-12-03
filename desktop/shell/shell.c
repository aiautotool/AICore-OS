#include "shell.h"
const AdeApp ade_apps[ADE_APP_COUNT]={
 {"AI Chat","conversation inference",1,1,0},
 {"Models","model manager gguf load unload",2,2,0},
 {"Files","storage volumes browser read only",9,8,0},
 {"Terminal","shell command line cli",5,5,0},
 {"Network","ethernet dhcp dns",3,3,0},
 {"Settings","appearance configuration",4,4,0},
 {"AI API","rest http endpoints server",6,7,0},
 {"About","version hardware information",7,6,0},
 {"Home","desktop workspace",0,0,0},
 {"System Monitor","memory ram cpu status",7,0,1},
 {"Active Model","runtime model status",2,0,2},
 {"AI Assistant","welcome model information",1,0,3}
};
int ade_shell_contains(AdeShellRect r,int x,int y){
 return r.w>0&&r.h>0&&x>=r.x&&y>=r.y&&(long long)x-r.x<r.w&&(long long)y-r.y<r.h;
}
AdeShellLayout ade_shell_layout(int width,int height){
 AdeShellLayout l={0};if(width<650||height<500)return l;
 int sx=width>=1200?550:344,end=width>=900?width-218:width-16;
 if(width>=1200){l.apps=(AdeShellRect){365,8,72,36};l.system=(AdeShellRect){445,8,94,36};}
 else {l.apps=(AdeShellRect){180,8,70,36};l.system=(AdeShellRect){258,8,78,36};}
 if(end>sx+90)l.search=(AdeShellRect){sx,8,end-sx,36};
 int ow=width<720?width-32:688;
 l.overlay=(AdeShellRect){(width-ow)/2,64,ow,400};l.columns=3;
 return l;
}
AdeShellRect ade_shell_card(AdeShellLayout l,unsigned index){
 if(l.columns!=3||index>=ADE_APP_COUNT)return (AdeShellRect){0};
 int cw=(l.overlay.w-48)/3;
 return (AdeShellRect){l.overlay.x+16+(int)(index%3)*(cw+8),l.overlay.y+94+(int)(index/3)*68,cw,60};
}
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int contains(const char *s,const char *q,unsigned n){
 if(!n)return 1;
 for(;*s;s++){unsigned i=0;while(i<n&&s[i]&&lower((unsigned char)s[i])==lower((unsigned char)q[i]))i++;if(i==n)return 1;}return 0;
}
void ade_search_reset(AdeSearch *s){if(s)*s=(AdeSearch){0};}
unsigned ade_search_results(const AdeSearch *s,unsigned out[ADE_APP_COUNT]){
 if(!s||!out)return 0;
 unsigned n=0;for(unsigned i=0;i<ADE_APP_COUNT;i++)if(contains(ade_apps[i].name,s->query,s->length)||contains(ade_apps[i].keywords,s->query,s->length))out[n++]=i;return n;
}
int ade_search_edit(AdeSearch *s,int key){
 if(!s)return 0;
 if(key==8){if(!s->length)return 0;s->query[--s->length]=0;}
 else if(key>=32&&key<=126&&s->length+1<ADE_QUERY_CAP){s->query[s->length++]=(char)key;s->query[s->length]=0;}
 else return 0;
 s->selected=0;return 1;
}
void ade_search_move(AdeSearch *s,int direction){
 unsigned out[ADE_APP_COUNT],n=ade_search_results(s,out);if(!n)return;
 s->selected=(s->selected+n+(direction<0?n-1:1))%n;
}
