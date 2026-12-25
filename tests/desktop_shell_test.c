#include "shell.h"
#include <assert.h>
#include <stdio.h>
static void type(AdeSearch *s,const char *p){while(*p)assert(ade_search_edit(s,*p++));}
int main(void){
 AdeSearch s;unsigned out[ADE_APP_COUNT];ade_search_reset(&s);
 assert(ade_search_results(&s,out)==12);type(&s,"FiLeS");
 assert(ade_search_results(&s,out)==1&&ade_apps[out[0]].page==8);
 assert(ade_search_edit(&s,8));assert(ade_search_results(&s,out)==1);
 ade_search_reset(&s);type(&s,"GGUF");assert(ade_search_results(&s,out)==1&&ade_apps[out[0]].page==2);
 ade_search_reset(&s);type(&s,"zzzz");assert(!ade_search_results(&s,out));ade_search_move(&s,1);assert(!s.selected);
 ade_search_reset(&s);ade_search_move(&s,-1);assert(s.selected==11);ade_search_move(&s,1);assert(!s.selected);
 for(unsigned i=0;i<ADE_QUERY_CAP-1;i++)assert(ade_search_edit(&s,'a'));
 assert(!ade_search_edit(&s,'b')&&s.query[ADE_QUERY_CAP-1]==0);
 int sizes[][2]={{650,500},{800,600},{1024,768},{1366,768},{1920,1080},{2560,1440}};
 for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++){
  AdeShellLayout l=ade_shell_layout(sizes[i][0],sizes[i][1]);assert(l.columns==3);
  assert(l.overlay.x>=0&&l.overlay.x+l.overlay.w<=sizes[i][0]);
  assert(l.overlay.y+l.overlay.h<=sizes[i][1]);assert(l.apps.x+l.apps.w<=l.system.x);
  if(l.search.w)assert(l.system.x+l.system.w<=l.search.x);
  for(unsigned j=0;j<ADE_APP_COUNT;j++){AdeShellRect r=ade_shell_card(l,j);assert(ade_shell_contains(l.overlay,r.x,r.y));assert(ade_shell_contains(l.overlay,r.x+r.w-1,r.y+r.h-1));assert(!ade_shell_contains(r,r.x+r.w,r.y));}
 }
 assert(!ade_shell_layout(320,200).overlay.w);
 puts("PASS app registry, search, selection, query bounds and responsive shell layout");
}
