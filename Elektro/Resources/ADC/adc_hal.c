/* STM32CubeF1: pilih SATU skenario CubeMX sesuai TN6. */
#include "stm32f1xx_hal.h"
extern ADC_HandleTypeDef hadc1, hadc2;
extern TIM_HandleTypeDef htim3;

HAL_StatusTypeDef dc_hal(uint16_t *out)
{
    if (!out) return HAL_ERROR;
    HAL_StatusTypeDef rc = HAL_ADC_Start(&hadc1);
    if (rc != HAL_OK) return rc;
    rc = HAL_ADC_PollForConversion(&hadc1, 10);
    if (rc == HAL_OK) *out = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_StatusTypeDef stop = HAL_ADC_Stop(&hadc1);
    return rc == HAL_OK ? stop : rc;
}

/* Satu rank, software trigger. Panggil lagi dari main setelah selesai. */
volatile uint16_t last_code;
volatile uint32_t irq_count, adc_fault;
HAL_StatusTypeDef one_irq_hal(void)
{
    return HAL_ADC_Start_IT(&hadc1);
}

/* DMA circular, satu kanal. Buffer halfword, 256 sampel per setengah. */
uint16_t samples[512] __attribute__((aligned(4)));
volatile uint32_t halves, blocks;
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *h)
{
    if (h == &hadc1) ++halves;
}
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *h)
{
    if (h != &hadc1) return;
    if ((ADC1->CR2 & ADC_CR2_DMA) != 0U) ++blocks;
    else {
        last_code = (uint16_t)HAL_ADC_GetValue(h);
        ++irq_count;
    }
}
void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *h)
{
    if (h == &hadc1) adc_fault = HAL_ADC_GetError(h);
}

/* TIM3 TRGO update, ADC1 external trigger, CONT=0. */
HAL_StatusTypeDef periodic_hal(void)
{
    HAL_StatusTypeDef rc = HAL_ADC_Start_DMA(&hadc1, (uint32_t *)samples, 512);
    if (rc != HAL_OK) return rc;
    rc = HAL_TIM_Base_Start(&htim3);
    if (rc != HAL_OK) HAL_ADC_Stop_DMA(&hadc1);
    return rc;
}
HAL_StatusTypeDef stop_periodic_hal(void)
{
    HAL_StatusTypeDef a = HAL_TIM_Base_Stop(&htim3);
    HAL_StatusTypeDef b = HAL_ADC_Stop_DMA(&hadc1);
    return a == HAL_OK ? b : a;
}

/* Dual regular simultaneous, DMA word, ADC2 software start. */
uint32_t pairs[256];
HAL_StatusTypeDef simultaneous_hal(void)
{
    ADC_MultiModeTypeDef cfg = { .Mode = ADC_DUALMODE_REGSIMULT };
    if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK ||
        HAL_ADCEx_Calibration_Start(&hadc2) != HAL_OK ||
        HAL_ADCEx_MultiModeConfigChannel(&hadc1, &cfg) != HAL_OK)
        return HAL_ERROR;
    HAL_StatusTypeDef rc = HAL_ADCEx_MultiModeStart_DMA(&hadc1, pairs, 256);
    if (rc != HAL_OK) return rc;
    rc = HAL_TIM_Base_Start(&htim3);
    if (rc != HAL_OK) HAL_ADCEx_MultiModeStop_DMA(&hadc1);
    return rc;
}
