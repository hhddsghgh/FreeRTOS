#include "../Inc/bsp_board.h"

void BSP_Board_Init(void)
{
    GPIO_InitTypeDef gpio_init = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();

    gpio_init.Pin = BOARD_LED_ALARM_PIN | BOARD_LED_HEART_PIN;
    gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull = GPIO_NOPULL;
    gpio_init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &gpio_init);

    gpio_init.Pin = BOARD_BUZZER_PIN;
    gpio_init.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull = GPIO_NOPULL;
    gpio_init.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(BOARD_BUZZER_PORT, &gpio_init);

    gpio_init.Pin = BOARD_EMERGENCY_PIN;
    gpio_init.Mode = GPIO_MODE_IT_FALLING;
    gpio_init.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BOARD_EMERGENCY_PORT, &gpio_init);

    HAL_NVIC_SetPriority(EXTI1_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI1_IRQn);

    BSP_Board_SetAlarmLed(false);
    BSP_Board_SetHeartbeatLed(false);
    BSP_Board_SetBuzzer(false);
}

void BSP_Board_SetHeartbeatLed(bool on)
{
    HAL_GPIO_WritePin(BOARD_LED_HEART_PORT, BOARD_LED_HEART_PIN, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

void BSP_Board_ToggleHeartbeatLed(void)
{
    HAL_GPIO_TogglePin(BOARD_LED_HEART_PORT, BOARD_LED_HEART_PIN);
}

void BSP_Board_SetAlarmLed(bool on)
{
    HAL_GPIO_WritePin(BOARD_LED_ALARM_PORT, BOARD_LED_ALARM_PIN, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

void BSP_Board_ToggleAlarmLed(void)
{
    HAL_GPIO_TogglePin(BOARD_LED_ALARM_PORT, BOARD_LED_ALARM_PIN);
}

void BSP_Board_SetBuzzer(bool on)
{
    HAL_GPIO_WritePin(BOARD_BUZZER_PORT, BOARD_BUZZER_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

bool BSP_Board_IsEmergencyButtonPressed(void)
{
    return HAL_GPIO_ReadPin(BOARD_EMERGENCY_PORT, BOARD_EMERGENCY_PIN) == GPIO_PIN_RESET;
}
