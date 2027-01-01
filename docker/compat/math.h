/* Minimal math.h for building FFmpeg's H.264 decoder with the car toolchain,
 * whose header set has none. Only declarations; the functions are in the car's libm. */
#ifndef MMI_MATH_H
#define MMI_MATH_H
#define HUGE_VAL  __builtin_huge_val()
#define HUGE_VALF __builtin_huge_valf()
#define INFINITY  __builtin_inff()
#define NAN       __builtin_nanf("")
#define isnan(x)    __builtin_isnan(x)
#define isinf(x)    __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x)  __builtin_signbit(x)
#define M_E        2.7182818284590452354
#define M_LN2      0.69314718055994530942
#define M_LN10     2.30258509299404568402
#define M_LOG2_10  3.32192809488736234787
#define M_PI       3.14159265358979323846
#define M_PI_2     1.57079632679489661923
#define M_PI_4     0.78539816339744830962
#define M_SQRT2    1.41421356237309504880
#define M_SQRT1_2  0.70710678118654752440
double sin(double),cos(double),tan(double),asin(double),acos(double),atan(double),atan2(double,double);
double sinh(double),cosh(double),tanh(double),exp(double),log(double),log10(double),pow(double,double);
double sqrt(double),fabs(double),floor(double),ceil(double),fmod(double,double),ldexp(double,int),frexp(double,int*),modf(double,double*),hypot(double,double);
float sinf(float),cosf(float),expf(float),logf(float),powf(float,float),sqrtf(float),fabsf(float),floorf(float),ceilf(float);
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
#define fpclassify(x) __builtin_fpclassify(FP_NAN,FP_INFINITE,FP_NORMAL,FP_SUBNORMAL,FP_ZERO,x)
#define scalbn(x,n) ldexp(x,n)
#endif
