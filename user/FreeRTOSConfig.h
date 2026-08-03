/*
 * FreeRTOS Kernel V11.1.0
 * Copyright (C) 2021 Amazon.com, Inc. or its affiliates. All Rights Reserved.
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * https://www.FreeRTOS.org
 * https://github.com/FreeRTOS
 *
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* Route exception vectors directly to the naked Cortex-M3 port handlers. */
#define vPortSVCHandler       SVC_Handler
#define xPortPendSVHandler    PendSV_Handler

/******************************************************************************/
/* Hardware description related definitions. **********************************/
/******************************************************************************/

#define configCPU_CLOCK_HZ    ( ( unsigned long ) 72000000 ) /* MCU 内核时钟频率，这里是 STM32F103 配置后的 72MHz。 */

/******************************************************************************/
/* Scheduling behaviour related definitions. **********************************/
/******************************************************************************/

#define configTICK_RATE_HZ                         ( 100U )                   /* 系统节拍频率 100Hz，即 10ms 进入一次 Tick 中断。 */
#define configUSE_PREEMPTION                       1                          /* 1 表示开启抢占式调度，高优先级任务可抢占低优先级任务。 */
#define configUSE_TIME_SLICING                     1                          /* 同优先级多个就绪任务之间启用时间片轮转。 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION    0                          /* 是否启用端口层优化的任务选择算法，0 为使用通用实现。 */
#define configUSE_TICKLESS_IDLE                    1                          /* 使能 Tickless Idle，空闲时可减少 Tick 中断以降低功耗。 */
#define configMAX_PRIORITIES                       7U                         /* 可用任务优先级数量，范围是 0 到 configMAX_PRIORITIES-1。 */
#define configMINIMAL_STACK_SIZE                   128U                       /* 空闲任务等最小栈大小，单位通常为 StackType_t 个数。 */
#define configMAX_TASK_NAME_LEN                    16U                        /* 任务名最大长度，包含结尾 \\0。 */
#define configTICK_TYPE_WIDTH_IN_BITS              TICK_TYPE_WIDTH_32_BITS    /* TickType_t 位宽，Cortex-M3 端口通常使用 32 位。 */
#define configIDLE_SHOULD_YIELD                    1                          /* 空闲任务在同优先级下是否主动让出 CPU。 */
#define configTASK_NOTIFICATION_ARRAY_ENTRIES      1U                         /* 每个任务拥有的通知槽数量，1 表示只有一个通知值。 */
#define configQUEUE_REGISTRY_SIZE                  0U                         /* 队列注册表大小，调试时可增大；0 表示关闭该功能。 */
#define configENABLE_BACKWARD_COMPATIBILITY        1                          /* 启用旧版 FreeRTOS API/宏兼容层。 */
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS    0                          /* 每个任务可挂接的线程局部存储指针个数。 */
#define configSTACK_DEPTH_TYPE                     size_t                     /* 栈深度参数使用的数据类型。 */
#define configMESSAGE_BUFFER_LENGTH_TYPE           size_t                     /* MessageBuffer/StreamBuffer 长度字段使用的数据类型。 */
#define configUSE_NEWLIB_REENTRANT                 0                          /* 是否为 newlib 提供线程重入支持，0 可减少 RAM 开销。 */

/******************************************************************************/
/* Software timer related definitions. ****************************************/
/******************************************************************************/

#define configUSE_TIMERS                1                                    /* 使能软件定时器功能。 */
#define configTIMER_TASK_PRIORITY       ( configMAX_PRIORITIES - 1U )        /* 定时器服务任务优先级，通常设为较高。 */
#define configTIMER_TASK_STACK_DEPTH    configMINIMAL_STACK_SIZE             /* 定时器服务任务栈大小。 */
#define configTIMER_QUEUE_LENGTH        10U                                  /* 定时器命令队列长度，可容纳的命令数量。 */

/******************************************************************************/
/* Memory allocation related definitions. *************************************/
/******************************************************************************/

#define configSUPPORT_STATIC_ALLOCATION              1                        /* 允许使用静态创建任务/队列等 API。 */
#define configSUPPORT_DYNAMIC_ALLOCATION             1                        /* 允许使用动态内存分配 API，如 xTaskCreate。 */
#define configTOTAL_HEAP_SIZE                        12288U                   /* FreeRTOS 堆总大小，单位字节，供 heap_4.c 等堆实现使用。 */
#define configAPPLICATION_ALLOCATED_HEAP             0                        /* 0 表示堆数组由 FreeRTOS 自己定义，1 表示用户自行提供 ucHeap。 */
#define configSTACK_ALLOCATION_FROM_SEPARATE_HEAP    0                        /* 是否从独立堆中分配任务栈，0 表示与普通内存分配共用同一堆。 */
#define configUSE_MINI_LIST_ITEM                     0                        /* 是否使用精简版列表项结构，通常保持 0。 */

/******************************************************************************/
/* Interrupt nesting behaviour configuration. *********************************/
/******************************************************************************/

#define configPRIO_BITS                           4U                         /* NVIC 优先级位数，STM32F103 一般为 4。 */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY   15U                        /* 库层面可设置的最低中断优先级数值。 */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5U                      /* 可调用 FreeRTOS API 的最高中断优先级阈值。 */
#define configKERNEL_INTERRUPT_PRIORITY \
    ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8U - configPRIO_BITS ) ) /* FreeRTOS 内核使用的最低中断优先级。 */
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8U - configPRIO_BITS ) ) /* 允许调用 FreeRTOS 中断安全 API 的最高优先级屏蔽值。 */
#define configMAX_API_CALL_INTERRUPT_PRIORITY    configMAX_SYSCALL_INTERRUPT_PRIORITY /* 兼容旧名字，含义同上。 */

/******************************************************************************/
/* Hook and callback function related definitions. ****************************/
/******************************************************************************/

#define configUSE_IDLE_HOOK                   0                              /* 是否启用空闲任务钩子函数 vApplicationIdleHook。 */
#define configUSE_TICK_HOOK                   0                              /* 是否启用 Tick 钩子函数 vApplicationTickHook。 */
#define configUSE_MALLOC_FAILED_HOOK          0                              /* 内存分配失败时是否回调 vApplicationMallocFailedHook。 */
#define configUSE_DAEMON_TASK_STARTUP_HOOK    0                              /* 定时器服务任务启动时是否回调启动钩子。 */
#define configCHECK_FOR_STACK_OVERFLOW        2                              /* 栈溢出检测级别，0 表示关闭。 */

/******************************************************************************/
/* Run time and task stats gathering related definitions. *********************/
/******************************************************************************/

#define configGENERATE_RUN_TIME_STATS           0                            /* 是否生成运行时间统计信息。 */
#define configUSE_TRACE_FACILITY                0                            /* 是否启用任务运行跟踪功能。 */
#define configUSE_STATS_FORMATTING_FUNCTIONS    0                            /* 是否启用状态格式化输出函数，如 vTaskList。 */
#define configKERNEL_PROVIDED_STATIC_MEMORY     1                            /* 静态分配对象所需内存是否由内核默认提供。 */

/******************************************************************************/
/* Definitions that include or exclude functionality. *************************/
/******************************************************************************/

#define configUSE_TASK_NOTIFICATIONS           1                            /* 启用任务通知机制，轻量级替代部分信号量/事件用途。 */
#define configUSE_MUTEXES                      1                            /* 启用互斥量。 */
#define configUSE_RECURSIVE_MUTEXES            1                            /* 启用递归互斥量。 */
#define configUSE_COUNTING_SEMAPHORES          1                            /* 启用计数信号量。 */
#define configUSE_QUEUE_SETS                   1                            /* 启用队列集。 */
#define configUSE_APPLICATION_TASK_TAG         1                            /* 允许给任务绑定用户标签。 */
#define INCLUDE_vTaskPrioritySet               1                            /* 使能 vTaskPrioritySet 接口。 */
#define INCLUDE_uxTaskPriorityGet              1                            /* 使能 uxTaskPriorityGet 接口。 */
#define INCLUDE_vTaskDelete                    1                            /* 使能 vTaskDelete 接口。 */
#define INCLUDE_vTaskSuspend                   1                            /* 使能 vTaskSuspend 接口。 */
#define INCLUDE_xResumeFromISR                 1                            /* 兼容旧宏名，是否包含从中断中恢复任务的接口。 */
#define INCLUDE_vTaskDelayUntil                1                            /* 使能 vTaskDelayUntil，适合周期任务。 */
#define INCLUDE_vTaskDelay                     1                            /* 使能 vTaskDelay 延时接口。 */
#define INCLUDE_xTaskGetSchedulerState         1                            /* 使能查询调度器状态接口。 */
#define INCLUDE_xTaskGetCurrentTaskHandle      1                            /* 使能获取当前任务句柄接口。 */
#define INCLUDE_uxTaskGetStackHighWaterMark    1                            /* 使能查询任务栈历史最小剩余量接口。 */
#define INCLUDE_xTaskGetIdleTaskHandle         1                            /* 使能获取空闲任务句柄接口。 */
#define INCLUDE_eTaskGetState                  1                            /* 使能查询任务状态接口。 */
#define INCLUDE_xEventGroupSetBitFromISR       1                            /* 允许在中断中设置事件组位。 */
#define INCLUDE_xTimerPendFunctionCall         1                            /* 允许通过定时器服务任务延后执行函数。 */
#define INCLUDE_xTaskAbortDelay                1                            /* 使能中止任务阻塞等待的接口。 */
#define INCLUDE_xTaskGetHandle                 1                            /* 使能按任务名获取句柄接口。 */
#define INCLUDE_xTaskResumeFromISR             1                            /* 使能在中断中恢复挂起任务接口。 */

#endif /* FREERTOS_CONFIG_H */
