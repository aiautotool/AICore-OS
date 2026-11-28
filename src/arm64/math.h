#ifndef AICORE_ARM_MATH_H
#define AICORE_ARM_MATH_H
/* Range-reduced double-precision polynomial. RoPE input is bounded by context. */
static inline void arm_sincos(double a,double *c,double *s){
    double z=a*0.63661977236758134308;
    long q=(long)(z+(z>=0?0.5:-0.5));
    double x=(a-q*1.570796326794896558)-q*6.123233995736766e-17;
    double t=x*x;
    double sv=x+x*t*(-1.0/6+t*(1.0/120+t*(-1.0/5040+t*(1.0/362880+t*(-1.0/39916800+t*(1.0/6227020800.0))))));
    double cv=1+t*(-1.0/2+t*(1.0/24+t*(-1.0/720+t*(1.0/40320+t*(-1.0/3628800+t*(1.0/479001600.0))))));
    switch((unsigned)q&3){case 0:*c=cv;*s=sv;break;case 1:*c=-sv;*s=cv;break;case 2:*c=-cv;*s=-sv;break;default:*c=sv;*s=-cv;break;}
}
#endif
