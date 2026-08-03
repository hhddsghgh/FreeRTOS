# STM32 FreeRTOS 传感器监控系统

基于 STM32F103C8T6 和 FreeRTOS 的环境监控示例工程。系统周期采集 DHT11 温湿度和模拟烟雾信号，通过 USART1 提供命令接口，并可选使用 SSD1306 OLED 显示数据。

## 硬件连接

| 模块 | 模块引脚 | STM32 引脚 | 说明 |
| --- | --- | --- | --- |
| DHT11 | DATA | PB12 | 裸传感器需使用 4.7kΩ 至 10kΩ 电阻上拉到 3.3V |
| 烟雾传感器 | AO | PA0 / ADC1_IN0 | 输入电压不得超过 3.3V |
| SSD1306 OLED | SCL | PB6 / I2C1_SCL | 可选，I2C 地址 0x3C |
| SSD1306 OLED | SDA | PB7 / I2C1_SDA | 可选 |
| 告警 LED | - | PA1 | 低电平点亮 |
| 心跳 LED | - | PA2 | 低电平点亮 |
| 蜂鸣器 | - | PB0 | 高电平有效 |
| 紧急按钮 | - | PB1 | 按下接地，下降沿中断 |
| 串口模块 RX | TX | PA9 / USART1_TX | 115200-8-N-1 |
| 串口模块 TX | RX | PA10 / USART1_RX | 115200-8-N-1 |

所有外设必须与开发板共地。DHT11 裸传感器的 NC 引脚保持悬空。

## 软件结构

- `Core/`：STM32 启动、时钟、GPIO、I2C 和 USART 配置。
- `user/`：板级驱动和应用任务。
- `RTOS/`：FreeRTOS Kernel 及 Cortex-M3 移植层。
- `Drivers/`：STM32 HAL 和 CMSIS。
- `sensor.ioc`：STM32CubeMX 工程配置。

应用包含紧急处理、系统监控、数据采集、串口通信和 OLED 显示五个任务。监控任务在调度器启动后启用独立看门狗，避免初始化失败造成无诊断的复位循环。

## 串口协议

串口参数为 `115200-8-N-1`。命令可带 `CR`、`LF` 或 `CRLF` 结尾。

| 命令 | 功能 |
| --- | --- |
| `PING` | 连通性检查，回复 `PONG` |
| `GET` | 返回温湿度、烟雾、告警、设备和任务栈状态 |
| `HELP` | 显示命令列表 |
| `CLEAR` | 硬件状态安全时清除锁存告警 |
| `THR=0..4095` | 设置烟雾 ADC 告警阈值 |

DHT11 每 2 秒采样一次，上电后至少等待 2 秒再使用 `GET` 检查数据。

## 构建

需要 CMake、Ninja 和 Arm GNU Toolchain：

```powershell
cmake --preset Debug
cmake --build --preset Debug
```

构建结果位于：

```text
build/Debug/sensor.elf
build/Debug/sensor.hex
```

当前 Debug 配置的 RAM 使用约 16.9 KB / 20 KB，Flash 使用约 46.8 KB / 64 KB。

## 注意事项

- FreeRTOS 的 `SVC_Handler` 和 `PendSV_Handler` 必须直接映射到 Cortex-M3 移植层的 naked handler，不能使用普通 C 函数包装。
- USART1 Receive-to-Idle 使用普通 DMA 模式；接收事件完成后由回调重新启动 DMA。
- OLED 未连接时启动日志中的 `WARNING,OLED=NOT_FOUND` 是正常提示，不影响串口和传感器任务。
- 若 5V 烟雾模块的 AO 可能超过 3.3V，必须使用分压或电平调理后再连接 PA0。
