#ifndef APP_SYSTEM_H
#define APP_SYSTEM_H

#include "main.h"

typedef struct
{
    uint16_t temperature_tenths;
    uint16_t humidity_tenths;
    uint16_t smoke_raw;
    uint8_t smoke_percent;
    uint8_t dht_valid;
    uint8_t alarm_active;
    uint32_t timestamp_ms;
} app_sensor_frame_t;

void App_SystemInit(void);
void App_CreateTasks(void);
void App_StartScheduler(void);

#endif
