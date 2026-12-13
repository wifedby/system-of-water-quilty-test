# Application 四层目录

本目录存放项目自定义代码。`Core`、`FATFS`、`LWIP`、`Drivers` 和
`Middlewares` 继续保存 CubeMX 生成代码及第三方组件，避免重新生成工程时
把业务代码混回去。

```text
Application/
├─ App/                         # 创建对象、初始化依赖、启动系统
│  ├─ app.c/.h                  # 调用功能模块，组织业务系统初始化
│  ├─ app_freertos.c/.h         # 任务属性、任务创建和网络启动顺序
│  └─ app_uart_callbacks.c      # 多路传感器 UART 中断统一分发
├─ Handler/                     # 所有 FreeRTOS 任务与业务流程
├─ Instance/                    # 具体设备、协议数据和设备状态
└─ Driver/                      # 对 HAL 和底层接口的封装
```

四层内部不再建立功能子目录，通过文件名前缀区分模块，例如
`hcsr_handler`、`hcsr_sensor`、`hcsr_port` 分别属于同一功能在
Handler、Instance、Driver 三层中的实现。

AHT21 同样遵循此规则：`aht21_handler` 运行周期采集任务，
`aht21_sensor` 实现命令、CRC8、温湿度换算和快照，`aht21_port`
通过硬件 `I2C1/PB6-PB7` 调用 HAL。LCD、ETH 和 4G 均读取同一份
AHT21 快照。

依赖方向保持为：`App -> Handler -> Instance -> Driver`。例如显示初始化链路为
`App_Init -> DisplayHandler_Init -> LCD_DeviceInit -> LCD_Init`。公共的 HAL、LwIP、
FatFs 和 FreeRTOS 类型可由相应模块直接引用，但底层模块不应反向调用上层模块。

HCSR 使用 `UART4/PC10-PC11`，`U3_EN/PD3` 为低时发送、高时接收，
`CTRL_24V/PA11` 高电平开启传感器 24V 电源。`HcsrCollect` 任务每秒读取一次
压力寄存器，并生成压力（kPa）与水位（cm）快照；ETH 与 4G 发送模块读取同一快照。

## CubeMX 边界

- `Core/Src/main.c` 只在 `USER CODE` 区调用 `App_Init()`。
- `Core/Src/freertos.c` 只作为 CubeMX 桥接层，调用 `AppRtos_CreateTasks()` 和
  `AppRtos_DefaultTask()`。
- CubeMX 重新生成代码后，应检查以上两处调用是否仍保留；业务实现不要再写回
  `main.c` 或 `freertos.c`。

## 开源项目参考与已采纳实践

本次整理参考了以下 GitHub 项目，采用的是设计思路，不直接复制与硬件绑定的业务代码：

- [STMicroelectronics/STM32CubeF4 UART ReceptionToIdle_CircularDMA](https://github.com/STMicroelectronics/STM32CubeF4/tree/master/Projects/STM32446E-Nucleo/Examples/UART/UART_ReceptionToIdle_CircularDMA)：强调明确的接收边界、半传输/满传输/IDLE 事件和错误回调。本工程当前 UART 仍使用定长中断接收，因此先将“帧校验失败不可入库”落地；后续若传感器协议改为变长帧，可沿用该 DMA/IDLE 方案。
- [E2119A/STM32-Environmental-Sensor-Station](https://github.com/E2119A/STM32-Environmental-Sensor-Station)：传感器、显示、存储和通信按 producer/consumer 解耦，并用状态和计数器观察运行情况。本工程继续使用快照接口，并让无效样本明确阻止 SD 记录。
- [stm32-hotspot/STM32H7-LwIP-Examples](https://github.com/stm32-hotspot/STM32H7-LwIP-Examples)：给出了 FreeRTOS + LwIP 工程的 TCP MSS、发送缓冲和窗口参数调优方向；对应参数已写入 `LWIP/Target/lwipopts.h`。
- [saadafsy/stm32-sensor-pcb](https://github.com/saadafsy/stm32-sensor-pcb)：展示了传感器数据快照、CRC 帧和总线/通信错误恢复的组合方式。本工程沿用 CRC 校验和诊断状态的思路，但保留现有 HAL/Keil 结构。

已落地的具体改进包括：SEC Modbus 响应增加 CRC-16 校验并显示/上报 `CRC_ERR`；TCP 客户端增加发送超时、Keepalive 和 1–30 秒指数退避；LwIP TCP 参数按以太网遥测场景调优。

## 水位联动继电器

继电器板的 `K_CONTROL_1` 接 `PE3`，`K_CONTROL_2` 接 `PE4`；按当前原理图，GPIO 低电平吸合、高电平释放。默认映射为 K1 排水、K2 补水。`HCSRHandler` 读取有效水位后执行带回差的控制：水位达到 `80 cm` 吸合排水继电器，降到 `20 cm` 吸合补水继电器，中间区间保持状态；传感器数据无效时两路关闭。

阈值位于 `Application/Handler/hcsr_handler.h`，需要按水箱实际高度、压力传感器安装位置和现场安全要求校准。继电器触点只作为泵/电磁阀的控制回路，不能替代电机保护、保险丝、急停、缺水保护和交流负载的灭弧措施。
