/* STM32F103, 72 MHz HCLK, 12 MHz ADC. GPIO dan clock sudah disiapkan. */
#include "stm32f1xx_ll_adc.h"
#include "stm32f1xx_ll_dma.h"
#include "stm32f1xx_ll_tim.h"
#include <stdbool.h>

static bool wait_clear(volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t n = 100000U; n; --n)
        if (!(*reg & mask)) return true;
    return false;
}
static void settle(void)
{
    for (volatile unsigned i = 0; i < 720U; ++i) __NOP();
}
bool calibrate_ll(ADC_TypeDef *a)
{
    LL_ADC_Disable(a);
    settle();
    LL_ADC_Enable(a);
    settle();
    SET_BIT(a->CR2, ADC_CR2_RSTCAL);
    if (!wait_clear(&a->CR2, ADC_CR2_RSTCAL)) return false;
    LL_ADC_StartCalibration(a);
    return wait_clear(&a->CR2, ADC_CR2_CAL);
}

/* ADC1 independent, satu rank, rata kanan. */
bool dc_ll(uint16_t *out)
{
    if (!out || !LL_ADC_IsEnabled(ADC1)) return false;
    LL_ADC_ClearFlag_EOS(ADC1);
    LL_ADC_REG_StartConversionSWStart(ADC1);
    for (uint32_t n = 100000U; n; --n) {
        if (LL_ADC_IsActiveFlag_EOS(ADC1)) {
            *out = LL_ADC_REG_ReadConversionData12(ADC1);
            return true;
        }
    }
    return false;
}

uint16_t ll_buffer[512];
volatile uint32_t ll_half, ll_full, ll_fault;
/* MX_DMA_Init: DMA1 ch1, circular, P->M, MINC, halfword, NVIC aktif.
   ADC1 dan TIM3 telah dikonfigurasi. Timer masih berhenti. */
void periodic_ll(void)
{
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_ClearFlag_GI1(DMA1);
    LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
        LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),
        (uint32_t)ll_buffer, LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, 512);
    LL_DMA_EnableIT_HT(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_EnableIT_TE(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
    LL_ADC_REG_StartConversionExtTrig(ADC1, LL_ADC_REG_TRIG_EXT_RISING);
    LL_TIM_EnableCounter(TIM3);
}
void stop_periodic_ll(void)
{
    LL_TIM_DisableCounter(TIM3);
    LL_ADC_REG_StopConversionExtTrig(ADC1);
    LL_ADC_Disable(ADC1);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_NONE);
    LL_DMA_ClearFlag_GI1(DMA1);
}
/* Panggil dari DMA1_Channel1_IRQHandler pada proyek LL. */
void dma_irq_ll(void)
{
    if (LL_DMA_IsActiveFlag_TE1(DMA1)) {
        stop_periodic_ll();
        ++ll_fault;
        return;
    }
    if (LL_DMA_IsActiveFlag_HT1(DMA1)) {
        LL_DMA_ClearFlag_HT1(DMA1);
        ++ll_half;
    }
    if (LL_DMA_IsActiveFlag_TC1(DMA1)) {
        LL_DMA_ClearFlag_TC1(DMA1);
        ++ll_full;
    }
}

/* Kedua ADC sudah dikonfigurasi CubeMX dan dikalibrasi, lalu dinonaktifkan.
   DMA1 ch1: word ke word, MINC, normal, IRQ DMA nonaktif untuk polling TC. */
uint32_t ll_pairs[512];
void fast_ll(void)
{
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_DMA_ClearFlag_GI1(DMA1);
    LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
        (uint32_t)&ADC1->DR, (uint32_t)ll_pairs,
        LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, 512);
    LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
    LL_ADC_Enable(ADC2);
    LL_ADC_Enable(ADC1);
    settle();
    LL_ADC_REG_StartConversionExtTrig(ADC2, LL_ADC_REG_TRIG_EXT_RISING);
    LL_ADC_REG_StartConversionSWStart(ADC1);
}
bool finish_fast_ll(void)
{
    uint32_t n = 1000000U;
    while (!LL_DMA_IsActiveFlag_TC1(DMA1) &&
           !LL_DMA_IsActiveFlag_TE1(DMA1) && n) --n;
    bool ok = LL_DMA_IsActiveFlag_TC1(DMA1) &&
              !LL_DMA_IsActiveFlag_TE1(DMA1);
    LL_ADC_Disable(ADC1);
    LL_ADC_Disable(ADC2);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_NONE);
    LL_DMA_ClearFlag_GI1(DMA1);
    return ok;
}
