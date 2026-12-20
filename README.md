# RT-Thread OLED Resource Monitor

RT-Thread OLED 资源监控模块，通过 SSD1306 屏幕显示 CPU 使用率、堆内存占用和各线程的栈高水位，支持动态线程识别及自动分页。

A compact OLED dashboard for RT-Thread CPU, heap and per-thread stack monitoring, with automatic pagination and I²C reconnection.

示例屏幕（使用参考板的自定义线程简称，数值为示例，实际数值由运行中的 RT-Thread 采集）：

```text
CPU 12.3% HEAP 32.9%
Used:5376 Free:10960B
THREAD   MAX% FREE(B)
OLED      35%    666
UART      69%     80
KEY       47%    136
TIMER     31%    704
IDLE      22%    399
```

## 1. 功能和适用环境

- CPU 和 Heap 使用率以 0.1% 为单位，Heap 同时显示已用和剩余字节数。
- 遍历当前存活的线程对象，显示线程名称、历史最大栈使用率和估算的剩余栈空间。
- 单屏显示五个线程。线程超出五个时自动轮页，屏幕顶部保留 CPU 和 Heap 信息。
- 使用独立的普通 RT-Thread 线程刷新 OLED，内容不变的明细行不重复传输。支持 I²C 地址探测和显示模块重新连接。

参考集成环境为 STM32F103ZET6、Cortex-M3 单核、RT-Thread 5.3.0、STM32Cube HAL/CMSIS、Keil MDK 5.42 和 ARM Compiler 5.06 update 7。屏幕使用 SSD1306 控制器、128×64 像素、I²C 模式。模块依赖目标工程提供的 RT-Thread 内核和 MCU 头文件。

## 2. 模块组织

| 文件 | 职责 |
| --- | --- |
| `Inc/rt_monitor.h`、`Src/rt_monitor.c` | 默认配置、监控线程、画面排版和分页 |
| `Inc/user_cpu_usage.h`、`Src/user_cpu_usage.c` | CPU 使用率采样 |
| `Inc/rt_monitor_heap.h`、`Src/rt_monitor_heap.c` | Heap 容量和使用率采集 |
| `Inc/user_stack_usage.h`、`Src/user_stack_usage.c` | 线程枚举和栈高水位估算 |
| `Inc/rt_monitor_port.h`、`Src/rt_monitor_port_stm32f1.c` | Cortex-M3 DWT 周期计数器移植接口和 STM32F1 实现 |
| `Inc/drv_bus.h`、`Inc/drv_ssd1306.h`、`Src/drv_ssd1306.c` | 总线回调和 SSD1306 显示驱动 |

独立仓库附带显示驱动。集成到已有 SSD1306 驱动的项目时，可保留原驱动文件，保证接口一致并且每个 `.c` 仅参与一次构建。

## 3. 硬件连接

以下为百问网 100ASK_STM32F103 V1.2 开发板的连接示例。其他开发板根据自身 I²C 引脚调整，连接前核对 OLED 模块的实际引脚顺序。

| OLED 模块引脚 | STM32F103ZET6 | 开发板 J21 |
| --- | --- | --- |
| VCC | 3.3 V | 51 |
| GND | GND | 49 或 50 |
| SCL | PB6 / I²C1 SCL | 39 |
| SDA | PB7 / I²C1 SDA | 40 |

参考 I²C 时钟为 100 kHz，开漏输出，SCL 和 SDA 上拉至 3.3 V。该开发板 I²C1 已带 2.2 kΩ 上拉。模块使用 **7 位地址** `0x3C`，无应答时尝试 `0x3D`。STM32 HAL 发送时由板级适配代码执行一次地址左移。

## 4. 工程配置和最小接入

1. 将模块的 `Inc/` 加入编译器包含路径，将 `Src/` 中的监控源码及适用的 MCU 移植文件加入编译单元。确认工程中已有或加入 SSD1306 驱动。
2. RT-Thread 的 `rtconfig.h` 启用 `RT_USING_HEAP`、`RT_USING_HOOK` 和 `RT_HOOK_USING_FUNC_PTR`，使用互斥保护共享 I²C 总线时启用 `RT_USING_MUTEX`。参考板使用 16 KiB 系统堆，监控直接读取实际堆容量，项目可自行配置堆大小。
3. 在目标工程提供 `open_i2c` 回调，完成板级 I²C 初始化并返回持久有效的 `drv_i2c_t` 适配器。
4. RT-Thread 完成内核、系统堆和板级初始化后，在应用初始化线程中调用 `rt_monitor_start()`。

下例使用参考板已有的 `board_i2c1_open()` 适配器。其他项目将它替换为自己的 I²C 打开回调即可。

```c
#include "rt_monitor.h"
#include "board_bus.h"

int thread_user_oled_start(void)
{
    rt_monitor_config_t cfg;

    rt_monitor_config_default(&cfg);
    cfg.open_i2c = board_i2c1_open;
    cfg.refresh_ms = 1000U;
    cfg.page_period_ms = 5000U;
    return rt_monitor_start(&cfg);
}
```

`rt_monitor_start()` 返回 `0` 表示监控线程已启动，返回 `-1` 表示参数或启动失败。实际 OLED 初始化由监控线程完成，屏幕未连接时会按周期重试。无须显示时，应用可省略该启动调用。

I²C 打开回调实现签名为 `drv_status_t (*open_i2c)(const drv_i2c_t **bus)`。适配器中的 `write` 回调必须发送单字节控制字 `reg` 及后续数据，SSD1306 使用控制字 `0x00` 发送命令、`0x40` 发送显存数据。例如 STM32 HAL 可以使用 `HAL_I2C_Mem_Write()` 的 8 位内存地址模式实现。`probe` 回调可选，用于检测地址响应。`lock` 与 `unlock` 必须成对提供或同时置空，其回调保护共享总线，读写函数内部不应再次获取同一把锁。无应答应返回 `DRV_NOT_FOUND`，使监控模块能够尝试备用地址或重新连接。回调采用线程上下文中的阻塞式 I²C 传输，超时应合理设置。

如果项目通过 CubeMX 提供已初始化的 `hi2c1`，且该 I²C 外设只由 OLED 监控线程使用，可以按以下方式实现最小适配器。共享 I²C 的项目需补充同一总线上的互斥回调。

```c
#include "rt_monitor.h"
#include "stm32f1xx_hal.h"
#include <stddef.h>

extern I2C_HandleTypeDef hi2c1;

static drv_status_t oled_i2c_write(void *context, uint8_t addr7,
                                  uint8_t reg, const uint8_t *data,
                                  uint16_t len)
{
    I2C_HandleTypeDef *hal = context;
    HAL_StatusTypeDef result = HAL_I2C_Mem_Write(
        hal, (uint16_t)addr7 << 1, reg, I2C_MEMADD_SIZE_8BIT,
        (uint8_t *)data, len, 20U);

    if (result == HAL_OK) return DRV_OK;
    if (result == HAL_BUSY) return DRV_BUSY;
    if (result == HAL_TIMEOUT) return DRV_TIMEOUT;
    if (HAL_I2C_GetError(hal) & HAL_I2C_ERROR_AF) return DRV_NOT_FOUND;
    if (HAL_I2C_GetError(hal) & HAL_I2C_ERROR_TIMEOUT) return DRV_TIMEOUT;
    return DRV_ERROR;
}

static drv_status_t monitor_open_i2c(const drv_i2c_t **bus)
{
    static const drv_i2c_t adapter = {
        &hi2c1, NULL, oled_i2c_write, NULL, NULL, NULL
    };

    if (bus == NULL) return DRV_INVALID;
    *bus = &adapter;
    return DRV_OK;
}

int app_monitor_init(void)
{
    rt_monitor_config_t cfg;

    rt_monitor_config_default(&cfg);
    cfg.open_i2c = monitor_open_i2c;
    return rt_monitor_start(&cfg);
}
```

### 可调整配置

`rt_monitor_config_default()` 填充下面的默认值，应用可以在启动前覆盖。

| 成员 | 默认值 | 用途 |
| --- | --- | --- |
| `open_i2c` | 需由应用提供 | 获取板级 I²C 适配器 |
| `thread_label` | `NULL` | 使用原线程名称，或传入回调映射为屏幕简称 |
| `thread_name` | `Thread_UserOLED` | 监控线程名称 |
| `refresh_ms` | 1000 | 采样和显示刷新周期，单位 ms |
| `page_period_ms` | 2000 | 多页时切换周期，单位 ms |
| `stack_size` | 1024 | 监控线程栈大小，单位字节 |
| `priority` | 15 | 监控线程优先级 |
| `time_slice` | 10 | 同优先级调度时间片，单位 tick |

参考板示例把翻页周期覆盖为 5000 ms，模块默认值仍为 2000 ms。如果翻页周期并非刷新周期的整数倍，实际切换按成功刷新次数向上取整。应根据业务线程的截止时间选取监控线程优先级，RT-Thread 中数字越小优先级越高。监控线程使用阻塞式 I²C 传输，100 kHz 下全屏更新约需 100 ms。

## 5. 显示信息的含义

| 字段 | 统计口径 |
| --- | --- |
| `CPU` | 自上次采样以来，非空闲执行周期占总周期的比例，包含通过 RT-Thread 中断钩子记录的中断执行时间。I²C 刷新和监控任务本身也占用 CPU。 |
| `HEAP` | `rt_memory_info()` 返回的实际已用堆容量占实际堆总量的比例，包含分配块相关开销。 |
| `Used` / `Free` | 已用堆容量和堆总余量，单位字节。满堆时显示 100% 和 0 B 余量。 |
| `THREAD` | 原始 RT-Thread 线程名或显示简称。屏幕简称最多八个字符。 |
| `MAX%` | 根据栈高水位估算的历史最大栈使用率。 |
| `FREE(B)` | 根据栈高水位估算的未写入栈空间，单位字节。 |

CPU 初始采样尚未完成或统计不可用时显示 `---.-%`。线程创建并启动后自动出现在列表，已退出或未完成初始化的线程会跳过。

独立采样接口也可以用于其他监控界面，例如 `user_cpu_usage_init()` 成功后用单一调用线程周期读取 `user_cpu_usage_sample(&usage)`，将 0–1000 的 CPU 千分比写入 `usage`。`rt_monitor_heap_snapshot(&usage)` 获取系统堆数据。`user_stack_usage_snapshot(first, entries, capacity, &total)` 获取指定页的线程栈数据，返回实际拷贝数量，失败返回 `-1`。

## 6. 移植注意事项

- **板级 I²C**：更换芯片或开发板时，实现新的 `drv_i2c_t` 总线适配器并提供 `open_i2c` 回调，处理 7 位地址、超时及共享总线互斥。
- **CPU 周期计数器**：移植到其他 Cortex-M 平台时使用适用的 CMSIS 头文件并实现 `rt_monitor_port_cycle_start()` 和 `rt_monitor_port_cycle_now()`。该统计方法要求可运行的周期计数器，并假定采样中的计数速率能代表系统执行时间。
- **RT-Thread 内核**：当前线程扫描使用 RT-Thread 5.3.0 的线程对象列表、线程状态及栈填充规则。移植到其他内核版本时核对这些接口。当前实现针对单核，短暂锁定任务调度以安全拷贝统计值，中断仍可执行。
- **调度及中断钩子**：CPU 监控需要调度、中断进入和退出钩子。如果项目已经安装这些全局钩子，需要在应用中协调已有钩子的调用。各受统计的中断应按 RT-Thread 约定调用 `rt_interrupt_enter()` / `rt_interrupt_leave()`。
- **显示方式**：当前为 6×8 像素 ASCII 字符，每行最多 21 个字符。更换显示控制器时，需要替换显示驱动并核对行布局。

## 7. 验证方式和当前状态

| 验证项目 | 当前状态 |
| --- | --- |
| 主机模拟 | 模块拆分后 GCC 模拟测试通过，覆盖 CPU 周期计数回绕与嵌套中断、Heap 数值边界、线程栈扫描和动态枚举，以及配置校验、显示格式、2 秒及 5 秒分页、I²C 超时和断线重连。 |
| ARM Cortex-M3 交叉编译 | 模块源文件和上面的独立 HAL I²C 适配示例均使用 ARM Compiler 5.06 update 7 编译通过。STM32F103ZET6 的 Dev 和 CAN-Bench 两个 Keil Target 均为 0 错误（分别有 5 和 2 个来自既有应用或内核代码的警告）。 |
| 实物验证 | 待验证实际 OLED、系统负载数值以及对应用实时性的影响。 |

建议实物验证时，先接上 OLED 确认初始画面和 CPU 数据更新，然后创建并启动多个线程检查名称、栈数据和滚动分页。分配及释放堆内存，确认 `Used`、`Free` 随系统堆占用变化。断开并重新接入 OLED，确认已有应用线程能够继续运行且屏幕恢复刷新。

