#ifndef BSP_BOARD_H
#define BSP_BOARD_H

#include "main.h"
#include <stdbool.h>

#define BOARD_LED_ALARM_PORT GPIOA
#define BOARD_LED_ALARM_PIN  GPIO_PIN_1
#define BOARD_LED_HEART_PORT GPIOA
#define BOARD_LED_HEART_PIN  GPIO_PIN_2
#define BOARD_BUZZER_PORT    GPIOB
#define BOARD_BUZZER_PIN     GPIO_PIN_0
#define BOARD_EMERGENCY_PORT GPIOB
#define BOARD_EMERGENCY_PIN  GPIO_PIN_1

void BSP_Board_Init(void);
void BSP_Board_SetHeartbeatLed(bool on);
void BSP_Board_ToggleHeartbeatLed(void);
void BSP_Board_SetAlarmLed(bool on);
void BSP_Board_ToggleAlarmLed(void);
void BSP_Board_SetBuzzer(bool on);
bool BSP_Board_IsEmergencyButtonPressed(void);

#endif
