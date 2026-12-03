#ifndef ADE_FILES_TEXT_EDIT_H
#define ADE_FILES_TEXT_EDIT_H
#include "../agent/agent.h"
/* Work on one word preceding the insertion cursor, preserving the entire
 * suffix. Bounds and scalar boundaries are checked before changing the text. */
static inline unsigned ade_edit_len(const char*s,unsigned cap){unsigned n=0;while(n<cap&&s[n])n++;return n;}
static inline int ade_edit_cont(unsigned char c){return (c&0xc0)==0x80;}
static inline int ade_edit_word(unsigned char c){return c>=128||(c>='A'&&c<='Z')||(c>='a'&&c<='z');}
static inline int ade_text_edit(char*s,unsigned cap,unsigned*cursor,int key,int telex,int multiline){
 if(!s||!cursor||!cap)return 0;
 unsigned n=ade_edit_len(s,cap),pos=*cursor;
 if(n==cap||pos>n||(pos<n&&ade_edit_cont((unsigned char)s[pos])))return 0;
 if(key==3){if(pos){do{pos--;}while(pos&&ade_edit_cont((unsigned char)s[pos]));*cursor=pos;return 1;}return 0;}
 if(key==4){if(pos<n){do{pos++;}while(pos<n&&ade_edit_cont((unsigned char)s[pos]));*cursor=pos;return 1;}return 0;}
 if(key==8){
  if(!pos)return 0;
  unsigned start=pos;do{start--;}while(start&&ade_edit_cont((unsigned char)s[start]));
  unsigned i=start,j=pos;while(j<=n)s[i++]=s[j++];
  while(i<=n)s[i++]=0;
  *cursor=start;return 1;
 }
 if(!((key>=32&&key<=126)||(multiline&&key==10)))return 0;
 unsigned start=pos;
 if(telex&&ade_edit_word((unsigned char)key)){
  while(start&&ade_edit_word((unsigned char)s[start-1]))start--;
  if(pos-start<ADE_AGENT_INPUT_CAP){
   AdeAgent word={0};for(unsigned i=start;i<pos;i++)word.input[word.length++]=s[i];
   word.input[word.length]=0;
   if(!ade_agent_telex_edit(&word,key))return 0;
   unsigned old=pos-start,len=word.length;
   if(n-old+len>=cap)return 0;
   if(len>old){for(unsigned i=n+1;i>pos;i--)s[i-1+len-old]=s[i-1];}
   else{for(unsigned i=pos;i<=n;i++)s[i-old+len]=s[i];}
   for(unsigned i=0;i<len;i++)s[start+i]=word.input[i];
   if(len<old)for(unsigned i=n-old+len+1;i<=n;i++)s[i]=0;
   *cursor=start+len;return 1;
  }
 }
 if(n+1>=cap)return 0;
 for(unsigned i=n+1;i>pos;i--)s[i]=s[i-1];
 s[pos]=(char)key;*cursor=pos+1;return 1;
}
#endif
