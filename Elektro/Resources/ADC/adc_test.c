#include "adc_math.h"
#include <assert.h>
int main(void)
{
    uint16_t a[2], x[100];
    unpack_fast(0x01230ABCU, a);
    assert(a[0] == 0x123 && a[1] == 0xABC);
    assert(adc_mv(2048,3300) == 1650 && adc_mv(4095,3300) == 3300);
    const uint16_t wave[4] = {2348,1648,1748,2448};
    for (unsigned i=0;i<100;i++) x[i]=wave[i%4];
    iq_t z=adc_bin(x,100,25);
    assert(fabs(z.re-300)<1e-6 && fabs(z.im-400)<1e-6);
    return 0;
}
