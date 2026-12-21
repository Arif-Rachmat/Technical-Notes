#ifndef ADC_MATH_H
#define ADC_MATH_H
#include <stdint.h>
#include <math.h>
static inline uint32_t adc_mv(uint16_t raw, uint32_t vdda_mv)
{
    return ((uint32_t)raw * vdda_mv + 2047U) / 4095U;
}
static inline void unpack_fast(uint32_t w, uint16_t out[2])
{
    out[0] = (w >> 16) & 0xFFFU;  /* ADC2 lebih dahulu */
    out[1] = w & 0xFFFU;
}
typedef struct { double re, im; } iq_t;
/* Satu bin koheren, 0 < k < n/2, offset konstan. */
static inline iq_t adc_bin(const uint16_t *x, unsigned n, unsigned k)
{
    iq_t z = {0, 0};
    for (unsigned i = 0; i < n; ++i) {
        double a = 6.283185307179586 * k * i / n;
        z.re += x[i] * cos(a);
        z.im -= x[i] * sin(a);
    }
    z.re *= 2.0/n;
    z.im *= 2.0/n;
    return z;
}
#endif
