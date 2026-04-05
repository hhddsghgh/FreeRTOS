#ifndef BSP_SMOKE_H
#define BSP_SMOKE_H

#include "main.h"

#define BSP_SMOKE_ADC_CHANNEL ADC_CHANNEL_0

HAL_StatusTypeDef BSP_Smoke_Init(void);
HAL_StatusTypeDef BSP_Smoke_ReadRaw(uint16_t *raw_value);
uint8_t BSP_Smoke_RawToPercent(uint16_t raw_value);

#endif
