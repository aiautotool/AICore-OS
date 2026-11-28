#include <stdio.h>
#include "model.h"
int main(void){if(!ai_selftest()){puts("FAIL: reference logits mismatch");return 1;}puts("PASS: native C logits agree with training reference within 0.003");const char *prompts[]={"ai","os","cpu","kernel","model"};for(unsigned i=0;i<5;i++){unsigned ids[T]={0,(unsigned)ai_token(prompts[i])},n=2;printf("%s => %s",prompts[i],prompts[i]);while(n<=T){unsigned id=ai_next(ids,n);if(id==1)break;printf(" %s",vocab[id]);if(n==T)break;ids[n++]=id;}puts("");}return 0;}
