#ifndef AICORE_Q8_H
#define AICORE_Q8_H
#include <stdint.h>
#include <stddef.h>
/* Native layout, compatible with GGML Q8_0 block layout, little endian.
 * Quantizer emits [-127,127]; dot kernels support the full signed byte range. */
typedef struct __attribute__((packed)) { uint16_t scale; int8_t v[32]; } Q8;
_Static_assert(sizeof(Q8)==34,"Q8 layout");
typedef int32_t (*Dot32)(const int8_t *,const int8_t *);
float half_float(uint16_t h);
int32_t dot_scalar(const int8_t *a,const int8_t *b);
int32_t dot_arm_neon(const int8_t*,const int8_t*);
int32_t dot_arm_dp(const int8_t*,const int8_t*);
int32_t dot_avx2(const int8_t *a,const int8_t *b);
int32_t dot_vnni(const int8_t *a,const int8_t *b);
void q8_quantize(const float *x,Q8 *out,size_t n);
float q8_row(const Q8 *w,const Q8 *x,size_t blocks,Dot32 dot);
typedef void (*Matvec)(const Q8*,const Q8*,float*,size_t,size_t,Dot32);
void q8_set_matvec(Matvec fn);
void q8_matvec_local(const Q8*,const Q8*,float*,size_t,size_t,Dot32);
void q8_matvec(const Q8 *w,const Q8 *x,float *out,size_t rows,size_t cols,Dot32 dot);
int q8_selftest(Dot32 dot);
#endif
