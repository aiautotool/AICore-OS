#include "agent.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void type(AdeAgent*a,const char*s){while(*s)assert(ade_agent_edit(a,*s++));}
static void telex(AdeAgent*a,const char*s){while(*s)assert(ade_agent_telex_edit(a,*s++));}
int main(void){
 AdeAgent a={0};assert(ade_agent_confirm(&a)==ADE_AGENT_NONE);
 assert(ade_agent_parse("  OPEN  Files  ")==ADE_AGENT_FILES);
 assert(ade_agent_parse("Mở tệp")==ADE_AGENT_FILES);
 assert(ade_agent_parse("MỞ CÀI ĐẶT")==ADE_AGENT_SETTINGS);
 assert(ade_agent_parse("Kiểm tra mạng")==ADE_AGENT_NETWORK);
 assert(ade_agent_parse("Kiểm tra RAM")==ADE_AGENT_MEMORY);
 assert(ade_agent_parse("Hỏi AI")==ADE_AGENT_CHAT);
 assert(ade_agent_parse("Mở tệp; rm -rf /")==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_parse("mo tep\xc0\xaf")==ADE_AGENT_NONE);
 assert(ade_agent_parse("mo tep\xe1")==ADE_AGENT_NONE);
 assert(ade_agent_parse("mo tep\xed\xa0\x80")==ADE_AGENT_NONE);
 assert(ade_agent_parse("mo cai dat")==ADE_AGENT_SETTINGS);
 assert(ade_agent_parse("kiem tra ram")==ADE_AGENT_MEMORY);
 assert(ade_agent_parse("open files and delete files")==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_parse("open files; rm -rf /")==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_parse("do not open files")==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_parse("shutdown")==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_parse("ask ai what is a file")==ADE_AGENT_CHAT);
 assert(ade_agent_parse("how do I open files")==ADE_AGENT_CHAT);
 type(&a,"open files");assert(ade_agent_preview(&a)==ADE_AGENT_FILES);
 assert(ade_agent_edit(&a,'x'));assert(ade_agent_confirm(&a)==ADE_AGENT_NONE);
 assert(ade_agent_edit(&a,8));assert(ade_agent_preview(&a)==ADE_AGENT_FILES);
 assert(ade_agent_confirm(&a)==ADE_AGENT_FILES&&ade_agent_confirm(&a)==ADE_AGENT_NONE);
 ade_agent_record(&a,ADE_AGENT_FILES);ade_agent_reset(&a);assert(a.history_count==1);
 for(unsigned i=0;i<ADE_AGENT_INPUT_CAP;i++)assert(a.input[i]==0);
 type(&a,"open files");assert(ade_agent_preview(&a)==ADE_AGENT_FILES);a.input[0]='x';assert(ade_agent_confirm(&a)==ADE_AGENT_NONE);ade_agent_reset(&a);
 for(unsigned i=0;i<9;i++)ade_agent_record(&a,ADE_AGENT_MEMORY);
 assert(a.history_count==4&&a.history[0]==ADE_AGENT_MEMORY);
 type(&a,"shutdown");assert(ade_agent_preview(&a)==ADE_AGENT_UNSUPPORTED);
 assert(ade_agent_confirm(&a)==ADE_AGENT_NONE);
 ade_agent_reset(&a);for(unsigned i=0;i<ADE_AGENT_INPUT_CAP-1;i++)assert(ade_agent_edit(&a,'a'));
 assert(!ade_agent_edit(&a,'b')&&a.input[ADE_AGENT_INPUT_CAP-1]==0);
 ade_agent_reset(&a);
 assert(ade_agent_insert_utf8(&a,"Mở tệp")&&a.length==sizeof("Mở tệp")-1);
 assert(ade_agent_preview(&a)==ADE_AGENT_FILES);
 assert(!ade_agent_insert_utf8(&a,"\xe1")&&a.length==sizeof("Mở tệp")-1&&a.pending==ADE_AGENT_FILES);
 assert(!ade_agent_insert_utf8(&a,"\xc0\xaf")&&a.pending==ADE_AGENT_FILES);
 assert(!ade_agent_insert_utf8(&a,"\xe2\x80\xae")&&a.pending==ADE_AGENT_FILES);
 assert(ade_agent_edit(&a,8)&&a.length==sizeof("Mở tệ")-1&&a.pending==ADE_AGENT_NONE);
 assert(ade_agent_edit(&a,8)&&a.length==sizeof("Mở t")-1&&a.input[6]==0&&a.input[7]==0&&a.input[8]==0);
 assert(ade_agent_insert_utf8(&a,"ệp")&&ade_agent_preview(&a)==ADE_AGENT_FILES);
 assert(ade_agent_confirm(&a)==ADE_AGENT_FILES);
 ade_agent_reset(&a);
 assert(ade_agent_insert_utf8(&a,"😀")&&a.length==4);
 assert(ade_agent_edit(&a,8)&&a.length==0&&a.input[0]==0);
 for(unsigned i=0;i<ADE_AGENT_INPUT_CAP-3;i++)assert(ade_agent_edit(&a,'a'));
 assert(!ade_agent_insert_utf8(&a,"ệ")&&a.length==ADE_AGENT_INPUT_CAP-3);
 assert(ade_agent_insert_utf8(&a,"é")&&a.length==ADE_AGENT_INPUT_CAP-1);
 assert(!ade_agent_insert_utf8(&a,"x")&&a.input[ADE_AGENT_INPUT_CAP-1]==0);
 ade_agent_reset(&a);telex(&a,"Mowr teepj");
 assert(!strcmp(a.input,"Mở tệp")&&ade_agent_preview(&a)==ADE_AGENT_FILES);
 assert(ade_agent_telex_edit(&a,' ')&&ade_agent_confirm(&a)==ADE_AGENT_NONE);
 ade_agent_reset(&a);telex(&a,"Mowr caif ddawtj");
 assert(!strcmp(a.input,"Mở cài đặt")&&ade_agent_preview(&a)==ADE_AGENT_SETTINGS);
 ade_agent_reset(&a);telex(&a,"HOIR AI");
 assert(!strcmp(a.input,"HỎI AI")&&ade_agent_preview(&a)==ADE_AGENT_CHAT);
 ade_agent_reset(&a);telex(&a,"Mowr teepj; shutdown");
 assert(ade_agent_preview(&a)==ADE_AGENT_UNSUPPORTED);
 ade_agent_reset(&a);for(unsigned i=0;i<ADE_AGENT_INPUT_CAP-2;i++)assert(ade_agent_edit(&a,'b'));
 assert(ade_agent_edit(&a,'a'));assert(!ade_agent_telex_edit(&a,'s'));
 assert(a.length==ADE_AGENT_INPUT_CAP-1&&a.input[a.length]==0);
 puts("PASS bounded agent input, safe intent allowlist, preview, confirmation, cancellation and history");
}
