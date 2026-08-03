#include "../Inc/app_system.h"

#include "../../Core/Inc/gpio.h"
#include "../../Core/Inc/i2c.h"
#include "../../Core/Inc/usart.h"
#include "../Inc/bsp_board.h"
#include "../Inc/bsp_dht11.h"
#include "../Inc/bsp_oled_debug.h"
#include "../Inc/bsp_smoke.h"
#include "../Inc/dwt.h"
#include "FreeRTOS.h"
#include "event_groups.h"
#include "portmacro.h"
#include "queue.h"
#include "semphr.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_uart.h"
#include "task.h"
#include "timers.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_EVENT_SENSORS_READY      (1U << 0)
#define APP_EVENT_FLASH_SELF_TEST_OK (1U << 1)
#define APP_STARTUP_READY_MASK       (APP_EVENT_SENSORS_READY | APP_EVENT_FLASH_SELF_TEST_OK)

#define APP_UART_RX_BUFFER_SIZE       64U
#define APP_HEARTBEAT_PERIOD_MS       250U
#define APP_BUTTON_DEBOUNCE_MS        50U
#define APP_DEFAULT_SMOKE_THRESHOLD   2400U
#define APP_INVALID_TEMPERATURE_VALUE 0xFFFFU

typedef struct
{
    /* 保存系统最近一次采样结果，供显示、通信和告警逻辑共享。 */
    app_sensor_frame_t latest_frame;
    /* 烟雾告警阈值支持运行时通过串口命令调整。 */
    uint16_t smoke_threshold_raw;
    uint32_t command_counter;
    /* 告警采用锁存策略，避免阈值边界抖动导致反复开关。 */
    uint8_t alarm_latched;
    UBaseType_t emergency_stack_min;
    UBaseType_t monitor_stack_min;
    UBaseType_t data_stack_min;
    UBaseType_t comm_stack_min;
    UBaseType_t ui_stack_min;
} app_runtime_state_t;

typedef struct
{
    UBaseType_t threshold;
    uint8_t warning_flag;
} app_stack_warning_t;

static app_stack_warning_t g_emergency_stack_warning = {20U, 0U};
static app_stack_warning_t g_monitor_stack_warning = {20U, 0U};
static app_stack_warning_t g_data_stack_warning = {24U, 0U};
static app_stack_warning_t g_comm_stack_warning = {32U, 0U};
static app_stack_warning_t g_ui_stack_warning = {24U, 0U};

/* 任务间协作用到的内核对象集中放在这里，方便整体查看系统拓扑。 */
static EventGroupHandle_t g_app_events;
static QueueHandle_t g_ui_queue;
static QueueHandle_t g_comm_queue;
static SemaphoreHandle_t g_uart_rx_semaphore;
static SemaphoreHandle_t g_uart_tx_mutex;
static SemaphoreHandle_t g_emergency_semaphore;
static SemaphoreHandle_t g_i2c_mutex;
static TimerHandle_t g_heartbeat_timer;
static TimerHandle_t g_button_debounce_timer;

/* 记录任务句柄，供监控任务读取栈余量。 */
static TaskHandle_t g_emergency_task_handle;
static TaskHandle_t g_monitor_task_handle;
static TaskHandle_t g_data_task_handle;
static TaskHandle_t g_comm_task_handle;
static TaskHandle_t g_ui_task_handle;

static app_runtime_state_t g_app_state;
static IWDG_HandleTypeDef g_iwdg;
static uint8_t g_smoke_available;
static uint8_t g_oled_available;
static uint8_t g_uart_dma_buffer[APP_UART_RX_BUFFER_SIZE];
static char g_uart_command_buffer[APP_UART_RX_BUFFER_SIZE];
static volatile uint16_t g_uart_command_length;

static void App_EmergencyTask(void *argument);
static void App_SystemMonitorTask(void *argument);
static void App_DataAcqTask(void *argument);
static void App_CommTask(void *argument);
static void App_UIDisplayTask(void *argument);
static void App_HeartbeatTimerCallback(TimerHandle_t timer);
static void App_ButtonDebounceCallback(TimerHandle_t timer);
static void App_StartUartReception(void);
static void App_SendReply(const char *format, ...);
static void App_CheckStackWarning(UBaseType_t stack_min, const char *name, app_stack_warning_t *state);
static uint8_t App_FlashSelfTest(void);
static void App_DrainCommQueue(void);
static uint8_t App_ClearAlarmIfSafe(void);
static void App_WatchdogInit(void);
static void App_WatchdogRefresh(void);

void App_SystemInit(void)
{
    /* 先完成所有裸机外设初始化，再创建 RTOS 对象。 */
    memset(&g_app_state, 0, sizeof(g_app_state));
    g_app_state.smoke_threshold_raw = APP_DEFAULT_SMOKE_THRESHOLD;

    MX_GPIO_Init();
    BSP_Board_Init();
    MX_USART1_UART_Init();
    App_SendReply("BOOT,UART=USART1,BAUD=115200\r\n");
    DWT_Init();
    MX_I2C1_Init();
    DHT11_GPIO_Config();

    g_smoke_available = (uint8_t)(BSP_Smoke_Init() == HAL_OK);
    if (!g_smoke_available)
    {
        App_SendReply("WARNING,SMOKE=INIT_FAILED\r\n");
    }

    g_oled_available = (uint8_t)(OLED_CheckDevice(OLED_SLAVER_ADDR) == SUCCESS);
    if (g_oled_available)
    {
        OLED_Init();
    }
    else
    {
        App_SendReply("WARNING,OLED=NOT_FOUND\r\n");
    }

    /* UI/Comm 只关心“最新值”，所以队列长度设计为 1 并用覆盖写入。 */
    g_app_events = xEventGroupCreate();
    g_ui_queue = xQueueCreate(1, sizeof(app_sensor_frame_t));
    g_comm_queue = xQueueCreate(1, sizeof(app_sensor_frame_t));
    g_uart_rx_semaphore = xSemaphoreCreateBinary();
    g_uart_tx_mutex = xSemaphoreCreateMutex();
    g_emergency_semaphore = xSemaphoreCreateBinary();
    g_i2c_mutex = xSemaphoreCreateMutex();
    g_heartbeat_timer = xTimerCreate("heart", pdMS_TO_TICKS(APP_HEARTBEAT_PERIOD_MS), pdTRUE, NULL, App_HeartbeatTimerCallback);
    g_button_debounce_timer = xTimerCreate("button", pdMS_TO_TICKS(APP_BUTTON_DEBOUNCE_MS), pdFALSE, NULL, App_ButtonDebounceCallback);

    if ((g_app_events == NULL) || (g_ui_queue == NULL) || (g_comm_queue == NULL) ||
        (g_uart_rx_semaphore == NULL) || (g_uart_tx_mutex == NULL) ||
        (g_emergency_semaphore == NULL) ||
        (g_i2c_mutex == NULL) || (g_heartbeat_timer == NULL) || (g_button_debounce_timer == NULL))
    {
        App_SendReply("ERROR,RTOS_OBJECT_CREATE,HEAP_FREE=%u\r\n", (unsigned)xPortGetFreeHeapSize());
        Error_Handler();
    }

    App_SendReply("RTOS,OBJECTS=OK,HEAP_FREE=%u\r\n", (unsigned)xPortGetFreeHeapSize());

    App_StartUartReception();
    xTimerStart(g_heartbeat_timer, 0U);

    /* 通过事件组统一控制各任务的启动时机。 */
    xEventGroupSetBits(g_app_events, APP_EVENT_SENSORS_READY);
    if (App_FlashSelfTest())
    {
        xEventGroupSetBits(g_app_events, APP_EVENT_FLASH_SELF_TEST_OK);
    }
    else
    {
        App_SendReply("ERROR,FLASH_SELF_TEST\r\n");
        Error_Handler();
    }
}

void App_CreateTasks(void)
{
    /* 任务优先级按文档要求从“安全响应”到“界面刷新”依次降低。 */
    if ((xTaskCreate(App_EmergencyTask, "emergency", 256U, NULL, 5U, &g_emergency_task_handle) != pdPASS) ||
        (xTaskCreate(App_SystemMonitorTask, "monitor", 256U, NULL, 4U, &g_monitor_task_handle) != pdPASS) ||
        (xTaskCreate(App_DataAcqTask, "data_acq", 320U, NULL, 3U, &g_data_task_handle) != pdPASS) ||
        (xTaskCreate(App_CommTask, "comm", 384U, NULL, 2U, &g_comm_task_handle) != pdPASS) ||
        (xTaskCreate(App_UIDisplayTask, "display", 384U, NULL, 1U, &g_ui_task_handle) != pdPASS))
    {
        App_SendReply("ERROR,TASK_CREATE,HEAP_FREE=%u\r\n", (unsigned)xPortGetFreeHeapSize());
        Error_Handler();
    }

    App_SendReply("RTOS,TASKS=OK,HEAP_FREE=%u\r\n", (unsigned)xPortGetFreeHeapSize());
}

void App_StartScheduler(void)
{
    vTaskStartScheduler();
    App_SendReply("ERROR,SCHEDULER_START,HEAP_FREE=%u\r\n", (unsigned)xPortGetFreeHeapSize());
    Error_Handler();
}

static void App_EmergencyTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        /* 所有紧急源统一汇聚到一个信号量，便于集中处理告警动作。 */
        if (xSemaphoreTake(g_emergency_semaphore, portMAX_DELAY) == pdPASS)
        {
            g_app_state.alarm_latched = 1U;
            g_app_state.latest_frame.alarm_active = 1U;
            BSP_Board_SetAlarmLed(true);
            BSP_Board_SetHeartbeatLed(false);
            BSP_Board_SetBuzzer(true);
            App_SendReply("ALARM,SMOKE=%u,BTN=%u\r\n",
                          g_app_state.latest_frame.smoke_raw,
                          BSP_Board_IsEmergencyButtonPressed() ? 1U : 0U);
        }
    }
}
static void App_CheckStackWarning(UBaseType_t stack_min, const char *name, app_stack_warning_t *state)
{
    if ((stack_min <= state->threshold) && (state->warning_flag == 0U))
    {
        state->warning_flag = 1U;
        App_SendReply("WARNING,STACK=%s,FREE=%u\r\n", name, (unsigned)stack_min);
    }
}

static void App_SystemMonitorTask(void *argument)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    (void)argument;

    App_WatchdogInit();

    for (;;)
    {
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(500U));
        /* 用高水位线监控任务栈余量，便于后续调栈。 */
        g_app_state.emergency_stack_min = uxTaskGetStackHighWaterMark(g_emergency_task_handle);
        App_CheckStackWarning(g_app_state.emergency_stack_min, "emergency_stack", &g_emergency_stack_warning);

        g_app_state.monitor_stack_min = uxTaskGetStackHighWaterMark(g_monitor_task_handle);
        App_CheckStackWarning(g_app_state.monitor_stack_min, "monitor_stack", &g_monitor_stack_warning);

        g_app_state.data_stack_min = uxTaskGetStackHighWaterMark(g_data_task_handle);
        App_CheckStackWarning(g_app_state.data_stack_min, "data_stack", &g_data_stack_warning);

        g_app_state.comm_stack_min = uxTaskGetStackHighWaterMark(g_comm_task_handle);
        App_CheckStackWarning(g_app_state.comm_stack_min, "comm_stack", &g_comm_stack_warning);

        g_app_state.ui_stack_min = uxTaskGetStackHighWaterMark(g_ui_task_handle);
        App_CheckStackWarning(g_app_state.ui_stack_min, "ui_stack", &g_ui_stack_warning);

        App_WatchdogRefresh();
    }
}

static void App_DataAcqTask(void *argument)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    app_sensor_frame_t frame = {0};
    DHT11_DATA_TYPEDEF dht_data = {0};
    uint16_t smoke_raw = 0U;
    (void)argument;

    xEventGroupWaitBits(g_app_events, APP_STARTUP_READY_MASK, pdFALSE, pdTRUE, portMAX_DELAY);

    for (;;)
    {
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(2000U));

        /* 采样任务负责把不同传感器结果整理成统一数据帧。 */
        frame.timestamp_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
        frame.dht_valid = (uint8_t)(DHT11_ReadData(&dht_data) == HAL_OK);
        if (frame.dht_valid)
        {
            frame.temperature_tenths = (uint16_t)(dht_data.temp_int * 10U + dht_data.temp_deci);
            frame.humidity_tenths = (uint16_t)(dht_data.humi_int * 10U + dht_data.humi_deci);
        }
        else
        {
            frame.temperature_tenths = APP_INVALID_TEMPERATURE_VALUE;
            frame.humidity_tenths = APP_INVALID_TEMPERATURE_VALUE;
        }

        if (g_smoke_available && (BSP_Smoke_ReadRaw(&smoke_raw) == HAL_OK))
        {
            frame.smoke_raw = smoke_raw;
            frame.smoke_percent = BSP_Smoke_RawToPercent(smoke_raw);
        }
        else
        {
            frame.smoke_raw = 0U;
            frame.smoke_percent = 0U;
        }

        frame.alarm_active = g_app_state.alarm_latched;
        g_app_state.latest_frame = frame;

        /* UI 和通信各自消费最新快照，互不阻塞。 */
        xQueueOverwrite(g_ui_queue, &frame);
        xQueueOverwrite(g_comm_queue, &frame);

        if ((frame.smoke_raw >= g_app_state.smoke_threshold_raw) || BSP_Board_IsEmergencyButtonPressed())
        {
            xSemaphoreGive(g_emergency_semaphore);
        }
    }
}

static void App_CommTask(void *argument)
{
    app_sensor_frame_t frame = {0};
    char line[160];
    char temp_text[16];
    char humi_text[16];
    (void)argument;

    xEventGroupWaitBits(g_app_events, APP_STARTUP_READY_MASK, pdFALSE, pdTRUE, portMAX_DELAY);
    App_SendReply("READY,UART=USART1,BAUD=115200,THR=%u,SMOKE=%u,OLED=%u\r\n",
                  g_app_state.smoke_threshold_raw,
                  g_smoke_available,
                  g_oled_available);

    for (;;)
    {
        /* 通信任务只保留最新一帧，避免串口处理拖慢采样链路。 */
        App_DrainCommQueue();

        if (xSemaphoreTake(g_uart_rx_semaphore, pdMS_TO_TICKS(100U)) != pdPASS)
        {
            continue;
        }

        g_app_state.command_counter++;
        App_DrainCommQueue();
        frame = g_app_state.latest_frame;

        if (strcmp(g_uart_command_buffer, "PING") == 0)
        {
            App_SendReply("PONG\r\n");
        }
        else if (strcmp(g_uart_command_buffer, "GET") == 0)
        {
            if (frame.dht_valid)
            {
                snprintf(temp_text, sizeof(temp_text), "%u.%u", frame.temperature_tenths / 10U, frame.temperature_tenths % 10U);
                snprintf(humi_text, sizeof(humi_text), "%u.%u", frame.humidity_tenths / 10U, frame.humidity_tenths % 10U);
            }
            else
            {
                snprintf(temp_text, sizeof(temp_text), "ERR");
                snprintf(humi_text, sizeof(humi_text), "ERR");
            }

            snprintf(line, sizeof(line),
                     "STATUS,T=%s,H=%s,SMOKE=%u,%u%%,ALARM=%u,THR=%u,DEV=%u/%u/%u,STACK=%u/%u/%u/%u/%u\r\n",
                     temp_text, humi_text,
                     frame.smoke_raw, frame.smoke_percent,
                     g_app_state.alarm_latched,
                     g_app_state.smoke_threshold_raw,
                     frame.dht_valid,
                     g_smoke_available,
                     g_oled_available,
                     (unsigned)g_app_state.emergency_stack_min,
                     (unsigned)g_app_state.monitor_stack_min,
                     (unsigned)g_app_state.data_stack_min,
                     (unsigned)g_app_state.comm_stack_min,
                     (unsigned)g_app_state.ui_stack_min);
            App_SendReply("%s", line);
        }
        else if (strcmp(g_uart_command_buffer, "HELP") == 0)
        {
            App_SendReply("CMD: PING | GET | HELP | CLEAR | THR=0..4095\r\n");
        }
        else if (strcmp(g_uart_command_buffer, "CLEAR") == 0)
        {
            App_SendReply(App_ClearAlarmIfSafe() ? "ALARM,CLEARED\r\n" : "ALARM,BUSY\r\n");
        }
        else if (strncmp(g_uart_command_buffer, "THR=", 4U) == 0)
        {
            unsigned long threshold = strtoul(&g_uart_command_buffer[4], NULL, 10);
            if (threshold <= 4095UL)
            {
                g_app_state.smoke_threshold_raw = (uint16_t)threshold;
                App_SendReply("THR,OK,%u\r\n", g_app_state.smoke_threshold_raw);
            }
            else
            {
                App_SendReply("THR,ERR\r\n");
            }
        }
        else
        {
            App_SendReply("CMD,UNKNOWN\r\n");
        }
    }
}

static void App_UIDisplayTask(void *argument)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    app_sensor_frame_t frame = {0};
    char line[20];
    (void)argument;

    xEventGroupWaitBits(g_app_events, APP_STARTUP_READY_MASK, pdFALSE, pdTRUE, portMAX_DELAY);

    for (;;)
    {
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(100U));

        if (!g_oled_available)
        {
            continue;
        }

        /* 如果本周期没有新数据，就继续显示上一帧，保证界面稳定。 */
        if (xQueueReceive(g_ui_queue, &frame, 0U) != pdPASS)
        {
            frame = g_app_state.latest_frame;
        }

        /* OLED 和其他 I2C 设备共享总线，显示任务进入前先拿互斥量。 */
        if (xSemaphoreTake(g_i2c_mutex, pdMS_TO_TICKS(20U)) != pdPASS)
        {
            continue;
        }

        OLED_CLS();
        if (frame.dht_valid)
        {
            snprintf(line, sizeof(line), "Temp:%2u.%1uC", frame.temperature_tenths / 10U, frame.temperature_tenths % 10U);
        }
        else
        {
            snprintf(line, sizeof(line), "Temp:ERR");
        }
        OLED_ShowString_F8X16(0U, 0U, (uint8_t *)line);

        if (frame.dht_valid)
        {
            snprintf(line, sizeof(line), "Humi:%2u.%1u%%", frame.humidity_tenths / 10U, frame.humidity_tenths % 10U);
        }
        else
        {
            snprintf(line, sizeof(line), "Humi:ERR");
        }
        OLED_ShowString_F8X16(1U, 0U, (uint8_t *)line);

        snprintf(line, sizeof(line), "Smoke:%3u%%", frame.smoke_percent);
        OLED_ShowString_F8X16(2U, 0U, (uint8_t *)line);

        snprintf(line, sizeof(line), "Alarm:%s", g_app_state.alarm_latched ? "ON" : "OFF");
        OLED_ShowString_F8X16(3U, 0U, (uint8_t *)line);

        xSemaphoreGive(g_i2c_mutex);
    }
}

static void App_HeartbeatTimerCallback(TimerHandle_t timer)
{
    (void)timer;

    /* 心跳灯和告警灯复用一个定时器，根据系统状态切换显示语义。 */
    if (g_app_state.alarm_latched)
    {
        BSP_Board_ToggleAlarmLed();
        BSP_Board_SetHeartbeatLed(false);
    }
    else
    {
        BSP_Board_SetAlarmLed(false);
        BSP_Board_ToggleHeartbeatLed();
    }
}

static void App_ButtonDebounceCallback(TimerHandle_t timer)
{
    (void)timer;

    /* 按键中断只负责启动消抖定时器，真正判定放到这里完成。 */
    if (BSP_Board_IsEmergencyButtonPressed())
    {
        xSemaphoreGive(g_emergency_semaphore);
    }
}

static void App_StartUartReception(void)
{
    /* 每次重新启动 DMA 接收前都清空缓冲区，避免旧命令残留。 */
    memset(g_uart_dma_buffer, 0, sizeof(g_uart_dma_buffer));
    memset(g_uart_command_buffer, 0, sizeof(g_uart_command_buffer));
    g_uart_command_length = 0U;
    MX_USART1_UART_StartReceiveToIdleDMA(g_uart_dma_buffer, (uint16_t)sizeof(g_uart_dma_buffer));
}

static void App_SendReply(const char *format, ...)
{
    char buffer[160];
    uint16_t length;
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    length = (uint16_t)strlen(buffer);

    /* Early boot diagnostics run before FreeRTOS mutexes are created. */
    if ((g_uart_tx_mutex == NULL) || (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED))
    {
        HAL_UART_Transmit(&huart1, (uint8_t *)buffer, length, HAL_MAX_DELAY);
        return;
    }

    if (xSemaphoreTake(g_uart_tx_mutex, pdMS_TO_TICKS(100U)) == pdPASS)
    {
        HAL_UART_Transmit(&huart1, (uint8_t *)buffer, length, HAL_MAX_DELAY);
        xSemaphoreGive(g_uart_tx_mutex);
    }
}

static uint8_t App_FlashSelfTest(void)
{
    const uint32_t *vector_table = (const uint32_t *)0x08000000U;
    return (uint8_t)(((vector_table[0] & 0x2FFE0000U) == 0x20000000U) ? 1U : 0U);
}

static void App_DrainCommQueue(void)
{
    app_sensor_frame_t frame = {0};

    /* 队列长度为 1，但这里用 drain 写法可以兼容后续扩容。 */
    while (xQueueReceive(g_comm_queue, &frame, 0U) == pdPASS)
    {
        g_app_state.latest_frame = frame;
    }
}

static uint8_t App_ClearAlarmIfSafe(void)
{
    /* 只有硬件状态恢复安全后才允许远程清除锁存告警。 */
    if ((g_app_state.latest_frame.smoke_raw >= g_app_state.smoke_threshold_raw) ||
        BSP_Board_IsEmergencyButtonPressed())
    {
        return 0U;
    }

    g_app_state.alarm_latched = 0U;
    g_app_state.latest_frame.alarm_active = 0U;
    BSP_Board_SetAlarmLed(false);
    BSP_Board_SetBuzzer(false);
    return 1U;
}

static void App_WatchdogInit(void)
{
    /* 看门狗由监控任务定期喂狗，监控主循环是否还在健康运行。 */
    g_iwdg.Instance = IWDG;
    g_iwdg.Init.Prescaler = IWDG_PRESCALER_64;
    g_iwdg.Init.Reload = 1250U;
    if (HAL_IWDG_Init(&g_iwdg) != HAL_OK)
    {
        Error_Handler();
    }
}

static void App_WatchdogRefresh(void)
{
    if (HAL_IWDG_Refresh(&g_iwdg) != HAL_OK)
    {
        Error_Handler();
    }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    /* ISR 只做轻量搬运和唤醒，具体协议解析放到 Comm_Task。 */
    if (huart->Instance != USART1)
    {
        return;
    }

    if (size >= APP_UART_RX_BUFFER_SIZE)
    {
        size = APP_UART_RX_BUFFER_SIZE - 1U;
    }

    memcpy(g_uart_command_buffer, g_uart_dma_buffer, size);
    while ((size > 0U) &&
           ((g_uart_command_buffer[size - 1U] == '\r') || (g_uart_command_buffer[size - 1U] == '\n')))
    {
        size--;
    }
    g_uart_command_buffer[size] = '\0';
    g_uart_command_length = size;
    memset(g_uart_dma_buffer, 0, sizeof(g_uart_dma_buffer));
    MX_USART1_UART_StartReceiveToIdleDMA(g_uart_dma_buffer, (uint16_t)sizeof(g_uart_dma_buffer));
    xSemaphoreGiveFromISR(g_uart_rx_semaphore, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
}

void HAL_GPIO_EXTI_Callback(uint16_t gpio_pin)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    /* 外部中断中不直接处理按键，统一转交软件定时器做消抖。 */
    if (gpio_pin != BOARD_EMERGENCY_PIN)
    {
        return;
    }

    xTimerStartFromISR(g_button_debounce_timer, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
}

void vApplicationStackOverflowHook( TaskHandle_t xTask,char * pcTaskName )
{
    (void)xTask;
    taskDISABLE_INTERRUPTS();

    const char*name=(pcTaskName!=NULL)?pcTaskName:"unknow";
    const char*prefix="Stack overflowed";
    const char*buffer="\r\n";

    HAL_UART_Transmit(&huart1,(uint8_t *)prefix,(uint16_t)strlen(prefix),HAL_MAX_DELAY);
    HAL_UART_Transmit(&huart1,(uint8_t *)name,(uint16_t)strlen(name),HAL_MAX_DELAY);
    HAL_UART_Transmit(&huart1,(uint8_t *)buffer,(uint16_t)strlen(buffer),HAL_MAX_DELAY);

    while(1)
    {
    }
}
