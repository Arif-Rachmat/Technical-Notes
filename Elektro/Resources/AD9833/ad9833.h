#ifndef AD9833_H
#define AD9833_H
#include <stdint.h>
#include <stdbool.h>

/* One synchronous 16-bit frame, high byte first, including FSYNC. */
typedef bool (*dds_send)(uint16_t word);

static inline bool dds_frequency(dds_send send, unsigned bank,
                                 uint32_t hz, uint32_t mclk)
{
    if (!send || bank > 1 || !hz || !mclk || mclk > 25000000u ||
        2ULL * hz >= mclk) return false;
    uint32_t n = (uint32_t)((((uint64_t)hz << 28) + mclk / 2u) / mclk);
    uint16_t addr = bank ? 0x8000u : 0x4000u;
    /* Requires B28 = 1. Do not interleave other writes. */
    return send((uint16_t)(addr | (n & 0x3FFFu))) &&
           send((uint16_t)(addr | ((n >> 14) & 0x3FFFu)));
}

static inline bool dds_phase(dds_send send, unsigned bank, unsigned degrees)
{
    if (!send || bank > 1) return false;
    uint32_t p = ((degrees % 360u) * 4096UL + 180u) / 360u;
    return send((uint16_t)((bank ? 0xE000u : 0xC000u) | (p & 0xFFFu)));
}

static inline bool dds_start(dds_send send, uint32_t hz, uint32_t mclk)
{
    if (!send || !hz || !mclk || mclk > 25000000u || 2ULL * hz >= mclk)
        return false;
    return send(0x2100u) && dds_frequency(send, 0, hz, mclk) &&
           dds_phase(send, 0, 0) && send(0x2000u);
}
#endif
