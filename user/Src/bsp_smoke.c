#include "../Inc/bsp_smoke.h"

static ADC_HandleTypeDef g_smoke_adc;

HAL_StatusTypeDef BSP_Smoke_Init(void)
{
    ADC_ChannelConfTypeDef channel_config = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    g_smoke_adc.Instance = ADC1;
    g_smoke_adc.Init.ScanConvMode = ADC_SCAN_DISABLE;
    g_smoke_adc.Init.ContinuousConvMode = DISABLE;
    g_smoke_adc.Init.DiscontinuousConvMode = DISABLE;
    g_smoke_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    g_smoke_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    g_smoke_adc.Init.NbrOfConversion = 1;
    if (HAL_ADC_Init(&g_smoke_adc) != HAL_OK)
    {
        return HAL_ERROR;
    }

    channel_config.Channel = BSP_SMOKE_ADC_CHANNEL;
    channel_config.Rank = ADC_REGULAR_RANK_1;
    channel_config.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    if (HAL_ADC_ConfigChannel(&g_smoke_adc, &channel_config) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (HAL_ADCEx_Calibration_Start(&g_smoke_adc) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

HAL_StatusTypeDef BSP_Smoke_ReadRaw(uint16_t *raw_value)
{
    if (raw_value == NULL)
    {
        return HAL_ERROR;
    }

    if (HAL_ADC_Start(&g_smoke_adc) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (HAL_ADC_PollForConversion(&g_smoke_adc, 20U) != HAL_OK)
    {
        HAL_ADC_Stop(&g_smoke_adc);
        return HAL_ERROR;
    }

    *raw_value = (uint16_t)HAL_ADC_GetValue(&g_smoke_adc);
    HAL_ADC_Stop(&g_smoke_adc);
    return HAL_OK;
}

uint8_t BSP_Smoke_RawToPercent(uint16_t raw_value)
{
    if (raw_value >= 4095U)
    {
        return 100U;
    }

    return (uint8_t)((raw_value * 100U) / 4095U);
}
