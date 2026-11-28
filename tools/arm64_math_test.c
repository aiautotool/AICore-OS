#include <math.h>
#include <stdio.h>
#include "arm64/math.h"
int main(void){double max=0;for(int i=-32768;i<=32768;i++){double a=i*0.9999876543,c,s;arm_sincos(a,&c,&s);double e=fmax(fabs(c-cos(a)),fabs(s-sin(a)));if(e>max)max=e;}printf("RoPE sin/cos max abs error: %.12g\n",max);return max>1e-10;}
