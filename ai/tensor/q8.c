#include "q8.h"
#ifdef __aarch64__
#include <arm_neon.h>
#else
#include <immintrin.h>
#endif
float half_float(uint16_t h){
    uint32_t s=(uint32_t)(h&0x8000)<<16, m=h&1023, e=(h>>10)&31;
    union {uint32_t u; float f;} v;
    if(!e){ if(!m){v.u=s;return v.f;} int exp=-14;while(!(m&1024)){m<<=1;--exp;} v.u=s|((uint32_t)(exp+127)<<23)|((m&1023)<<13); }
    else v.u=s|((e==31?255:e+112)<<23)|(m<<13);
    return v.f;
}
static uint16_t float_half(float f){
    union {uint32_t u;float f;} v={.f=f};uint32_t s=(v.u>>16)&0x8000, m=v.u&0x7fffff;int e=(int)((v.u>>23)&255)-127+15;
    if(e>=31)return (uint16_t)(s|0x7c00);
    if(e<=0){if(e< -10)return (uint16_t)s;m|=0x800000;unsigned shift=(unsigned)(14-e);uint32_t z=m>>shift,r=m&((1u<<shift)-1),mid=1u<<(shift-1);return (uint16_t)(s+z+(r>mid||(r==mid&&(z&1))));}
    uint32_t z=m>>13,r=m&8191;return (uint16_t)(s+((uint32_t)e<<10)+z+(r>4096||(r==4096&&(z&1))));
}
int32_t dot_scalar(const int8_t*a,const int8_t*b){int32_t s=0;for(unsigned i=0;i<32;i++)s+=(int32_t)a[i]*b[i];return s;}
#ifdef __aarch64__
int32_t dot_arm_neon(const int8_t*a,const int8_t*b){int8x16_t x=vld1q_s8(a),y=vld1q_s8(b),u=vld1q_s8(a+16),v=vld1q_s8(b+16);int32x4_t z=vpaddlq_s16(vmull_s8(vget_low_s8(x),vget_low_s8(y)));z=vpadalq_s16(z,vmull_high_s8(x,y));z=vpadalq_s16(z,vmull_s8(vget_low_s8(u),vget_low_s8(v)));z=vpadalq_s16(z,vmull_high_s8(u,v));return vaddvq_s32(z);}
__attribute__((target("dotprod"))) int32_t dot_arm_dp(const int8_t*a,const int8_t*b){int32x4_t z=vdupq_n_s32(0);z=vdotq_s32(z,vld1q_s8(a),vld1q_s8(b));z=vdotq_s32(z,vld1q_s8(a+16),vld1q_s8(b+16));return vaddvq_s32(z);}
#else
__attribute__((target("avx2"))) int32_t dot_avx2(const int8_t*a,const int8_t*b){
    __m256i x=_mm256_loadu_si256((const __m256i*)a),y=_mm256_loadu_si256((const __m256i*)b);
    /* Exact even for -128: widen to i16 instead of saturating maddubs. */
    __m256i l=_mm256_madd_epi16(_mm256_cvtepi8_epi16(_mm256_castsi256_si128(x)),_mm256_cvtepi8_epi16(_mm256_castsi256_si128(y)));
    __m256i h=_mm256_madd_epi16(_mm256_cvtepi8_epi16(_mm256_extracti128_si256(x,1)),_mm256_cvtepi8_epi16(_mm256_extracti128_si256(y,1)));
    __m256i z=_mm256_add_epi32(l,h);__m128i t=_mm_add_epi32(_mm256_castsi256_si128(z),_mm256_extracti128_si256(z,1));t=_mm_hadd_epi32(t,t);t=_mm_hadd_epi32(t,t);return _mm_cvtsi128_si32(t);
}
__attribute__((target("avx2,avxvnni"))) int32_t dot_vnni(const int8_t*a,const int8_t*b){
    __m256i x=_mm256_loadu_si256((const __m256i*)a),y=_mm256_loadu_si256((const __m256i*)b),bias=_mm256_set1_epi8((char)0x80),zero=_mm256_setzero_si256();
    __m256i z=_mm256_sub_epi32(_mm256_dpbusd_avx_epi32(zero,_mm256_xor_si256(x,bias),y),_mm256_dpbusd_avx_epi32(zero,bias,y));
    __m128i t=_mm_add_epi32(_mm256_castsi256_si128(z),_mm256_extracti128_si256(z,1));t=_mm_hadd_epi32(t,t);t=_mm_hadd_epi32(t,t);return _mm_cvtsi128_si32(t);
}
#endif
void q8_quantize(const float*x,Q8*out,size_t n){for(size_t b=0;b<n/32;b++){float m=0;for(int i=0;i<32;i++){float a=x[b*32+i];if(a<0)a=-a;if(a>m)m=a;}out[b].scale=float_half(m/127);float d=half_float(out[b].scale);for(int i=0;i<32;i++){float a=d>0?x[b*32+i]/d:0;if(a>127)a=127;if(a< -127)a=-127;out[b].v[i]=(int8_t)(a+(a>=0?0.5f:-0.5f));}}}
int q8k_quantize(const float*x,Q8K*out,size_t n){
 if(!x||!out||!n||n%256)return 0;
 /* Reject NaN and infinity before any float-to-integer conversion. */
 for(size_t i=0;i<n;i++){union{float f;uint32_t u;}v={.f=x[i]};if((v.u&0x7f800000u)==0x7f800000u)return 0;}
 for(size_t b=0;b<n/256;b++){
  float max=0;for(unsigned i=0;i<256;i++){float a=x[b*256+i];if(a<0)a=-a;if(a>max)max=a;}
  float d=max/127.0f;out[b].scale=d;
  for(unsigned g=0;g<16;g++){int sum=0;for(unsigned i=0;i<16;i++){
   float a=d>0?x[b*256+g*16+i]/d:0;if(a>127)a=127;if(a< -127)a=-127;
   int v=(int)(a+(a>=0?0.5f:-0.5f));out[b].v[g*16+i]=(int8_t)v;sum+=v;
  }out[b].sums[g]=(int16_t)sum;}
 }
 return 1;
}
float q8_row(const Q8*w,const Q8*x,size_t n,Dot32 dot){float sum=0;for(size_t i=0;i<n;i++)sum+=(float)dot(w[i].v,x[i].v)*(half_float(w[i].scale)*half_float(x[i].scale));return sum;}
/* Precompute activation scales and VNNI bias correction once per slice.
 * Bounded scratch (8 KiB) fits BSP and AP stacks. Preserve FP accumulation order. */
#define MAX_BLOCKS 1024
#define ROWS(NAME,ATTR,DOT) ATTR static void NAME(const Q8*w,const Q8*x,float*out,size_t rows,size_t n){float scales[MAX_BLOCKS];for(size_t i=0;i<n;i++)scales[i]=half_float(x[i].scale);for(size_t r=0;r<rows;r++){float s=0;for(size_t i=0;i<n;i++){const Q8 *a=w+r*n+i;s+=(float)DOT(a->v,x[i].v)*(half_float(a->scale)*scales[i]);}out[r]=s;}}
ROWS(rows_scalar,,dot_scalar)
#ifdef __aarch64__
ROWS(rows_neon,,dot_arm_neon)
ROWS(rows_dp,__attribute__((target("dotprod"))),dot_arm_dp)
#else
ROWS(rows_avx2,__attribute__((target("avx2"))),dot_avx2)
__attribute__((target("avx2,avxvnni"))) static void rows_vnni(const Q8*w,const Q8*x,float*out,size_t rows,size_t n){
    float scales[MAX_BLOCKS];int32_t correction[MAX_BLOCKS];
    const __m256i bias=_mm256_set1_epi8((char)0x80),zero=_mm256_setzero_si256();
    for(size_t i=0;i<n;i++){scales[i]=half_float(x[i].scale);int32_t sum=0;for(unsigned j=0;j<32;j++)sum+=x[i].v[j];correction[i]=128*sum;}
    for(size_t r=0;r<rows;r++){float s=0;for(size_t i=0;i<n;i++){
        const Q8 *a=w+r*n+i;
        __m256i u=_mm256_loadu_si256((const __m256i*)a->v),v=_mm256_loadu_si256((const __m256i*)x[i].v);
        __m256i z=_mm256_dpbusd_avx_epi32(zero,_mm256_xor_si256(u,bias),v);
        __m128i t=_mm_add_epi32(_mm256_castsi256_si128(z),_mm256_extracti128_si256(z,1));t=_mm_hadd_epi32(t,t);t=_mm_hadd_epi32(t,t);
        int32_t dot=_mm_cvtsi128_si32(t)-correction[i];
        s+=(float)dot*(half_float(a->scale)*scales[i]);
    }out[r]=s;}
}
#endif
void q8_matvec_local(const Q8*w,const Q8*x,float*out,size_t rows,size_t cols,Dot32 dot){size_t n=cols/32;if(n<=MAX_BLOCKS&&rows>1){
#ifdef __aarch64__
if(dot==dot_arm_dp){rows_dp(w,x,out,rows,n);return;}if(dot==dot_arm_neon){rows_neon(w,x,out,rows,n);return;}
#else
if(dot==dot_vnni){rows_vnni(w,x,out,rows,n);return;}if(dot==dot_avx2){rows_avx2(w,x,out,rows,n);return;}
#endif
if(dot==dot_scalar){rows_scalar(w,x,out,rows,n);return;}}for(size_t r=0;r<rows;r++)out[r]=q8_row(w+r*n,x,n,dot);}
int q8_selftest(Dot32 dot){uint32_t r=1234567;int8_t a[32],b[32];for(unsigned t=0;t<10000;t++){for(unsigned i=0;i<32;i++){r=r*1664525u+1013904223u;a[i]=(int8_t)(r>>24);r=r*1664525u+1013904223u;b[i]=(int8_t)(r>>24);}if(dot(a,b)!=dot_scalar(a,b))return 0;}for(unsigned i=0;i<32;i++){a[i]=-128;b[i]=-128;}if(dot(a,b)!=524288)return 0;float x[32];Q8 q;for(unsigned i=0;i<32;i++)x[i]=(float)((int)i-16)/16;q8_quantize(x,&q,32);float d=half_float(q.scale);for(unsigned i=0;i<32;i++){float e=q.v[i]*d-x[i];if(e<0)e=-e;if(e>0.005f)return 0;}return half_float(0x3c00)==1.0f&&half_float(1)>0;}

static Matvec parallel;
void q8_set_matvec(Matvec fn){parallel=fn;}
void q8_matvec(const Q8*w,const Q8*x,float*out,size_t r,size_t c,Dot32 dot){if(parallel)parallel(w,x,out,r,c,dot);else q8_matvec_local(w,x,out,r,c,dot);}
