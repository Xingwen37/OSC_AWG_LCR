# FPGA AD/DA SPI 寄存器读写与 UI 绑定说明

本文档面向 MCU 侧应用层和后续 UI 控件绑定，说明如何通过 SPI2/SPI3/SPI4/SPI5 访问 FPGA AD/DA IQ 外设寄存器窗口，以及各类控件应绑定到哪些寄存器、访问函数和状态检查。

## 1. 适用范围

- MCU 工程：`D:\project\stm32n6\OSC_AWG_LCR`
- FPGA 工程：`D:\project\FPGA_Agent\xc7a100t\system_design\projects\c7a100t_reference`
- FPGA 外设目标：`ac7100b_ad_da`
- 寄存器头文件：`Appli/Core/Inc/ac7100b_ad_da_regs.h`
- SPI AXI-Lite 访问封装：
  - `Appli/Core/Inc/fpga_axil.h`
  - `Appli/Core/Src/fpga_axil.c`
- 当前寄存器组标识：
  - `ID = 0x41444441`
  - `VERSION = 0x00050000`
- FPGA AD/DA 寄存器窗口：
  - AXI base：`0x00200000`
  - window size：`64 KiB`
  - 访问宽度：32-bit word
  - 常规写 strobe：`0x0F`

正式 AD/DA 外设 SPI 访问默认使用 GPDMA 模式，`fpga_axil.c` 中 `FPGA_AXIL_USE_GPDMA` 默认值为 `1U`。当前 API 对上层仍表现为同步阻塞接口：函数返回时一次 SPI AXI-Lite 事务已经完成或超时失败。

## 2. 总体访问架构

MCU 侧通过 `fpga_axil_channel_t` 表示一个 SPI 到 FPGA AXI-Lite bridge 的访问通道。SPI2/SPI3/SPI4/SPI5 都映射到 FPGA 内部同一个 `0x00200000` AD/DA 寄存器窗口。

典型访问流程：

```c
fpga_axil_channel_t fpga;
volatile uint32_t last_hal_status;
uint32_t value;

if (fpga_axil_channel_init_bus(&fpga, FPGA_AXIL_BUS_SPI4, &last_hal_status) != HAL_OK)
{
  return HAL_ERROR;
}

if (fpga_axil_read32(&fpga, AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID), &value) != HAL_OK)
{
  return HAL_ERROR;
}

if (value != AC7100B_AD_DA_ID_VALUE)
{
  return HAL_ERROR;
}
```

可用 SPI bus 枚举：

| MCU bus | 枚举值 | 用途建议 |
|---|---|---|
| SPI2 | `FPGA_AXIL_BUS_SPI2` | 任意 AD/DA 寄存器访问 |
| SPI3 | `FPGA_AXIL_BUS_SPI3` | 任意 AD/DA 寄存器访问 |
| SPI4 | `FPGA_AXIL_BUS_SPI4` | 任意 AD/DA 寄存器访问 |
| SPI5 | `FPGA_AXIL_BUS_SPI5` | 任意 AD/DA 寄存器访问 |

FPGA 侧四路 SPI master 进入同一个 AXI SmartConnect，再访问同一个寄存器 slave。因此从地址权限上看，四路 SPI 都可以访问 AD/DA 外设全部寄存器；不会天然出现“SPI4/SPI5 能访问、SPI2/SPI3 不能访问某个外设”的逻辑限制。若某一路访问失败，优先按 SPI 硬件连接、CS、时序、DMA/HAL 状态或 board-level 连接问题处理。

## 3. 并发访问规则

多路 SPI 可以同时发起对 FPGA 的访问，但它们最终会在 FPGA AXI-Lite 互联和寄存器 slave 处被仲裁、串行完成。

上层软件需要遵守以下规则：

- 单个 32-bit 读写事务是独立完成的。
- 多寄存器组合操作不是天然原子操作，例如“写 DATA_A、写 DATA_B、写 UPDATE_ALL”需要 MCU 侧加互斥。
- UI、后台任务、自动测试任务若可能同时控制同一外设，应在 MCU 侧使用同一把外设级 mutex。
- 不要让两个任务同时对同一类 pulse/control 寄存器写入不同命令。
- 读改写字段时必须加锁，避免另一路 SPI 在读和写之间改动同一寄存器。
- 采集类流程应按“配置 -> clear -> arm/single -> poll -> read data”完整占用 scope/capture 资源。

推荐锁粒度：

| 锁 | 保护对象 |
|---|---|
| `fpga_reg_lock` | 通用寄存器读改写、identity/status |
| `dac8562_lock` | DAC8562 DATA/CONTROL/STATUS/APPLIED |
| `ad9708_lock` | AD9708 AWG CFG/frequency/phase/control |
| `scope_lock` | AD9288 scope trigger/capture/readout |
| `iq_lock` | IQ window 配置和结果读取 |
| `fft_lock` | FFT start/status/readout |

## 4. 底层 API 使用约定

### 4.1 读寄存器

```c
uint32_t id;
HAL_StatusTypeDef st;

st = fpga_axil_read32(&fpga,
                      AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID),
                      &id);
```

读寄存器返回 `HAL_OK` 只表示 SPI AXI-Lite 事务完成，业务层还需要检查读出的寄存器值是否符合预期，例如 ID、VERSION、status bit、done bit 等。

### 4.2 写寄存器

```c
HAL_StatusTypeDef st;

st = fpga_axil_write32(&fpga,
                       AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_WINDOW_SAMPLES),
                       100000U,
                       0x0FU);
```

常规 32-bit 写使用 strobe `0x0F`。如果只写 DAC8562 16-bit code，也建议仍使用 `0x0F`，保持访问形式统一；低 16 bit 有效。

### 4.3 访问错误判定

一次访问失败通常来自以下层级：

| 层级 | 典型现象 | 建议处理 |
|---|---|---|
| HAL/SPI/DMA | `HAL_ERROR`、`HAL_TIMEOUT`、DMA busy | 记录 `last_hal_status` 和 debug frame |
| AXI-Lite bridge | ACK byte 不符合预期 | 记录 bus、addr、data、ack |
| 寄存器业务 | ID/VERSION 不匹配，status error | 停止后续业务操作 |
| 外设流程 | DAC busy 卡死、scope timeout、overflow | clear/reinit 后重试，必要时上报 UI |

`g_fpga_axil_debug[]` 可用于调试 SPI AXI-Lite 帧，重点关注：

- 最近一次 frame length
- HAL status
- ACK byte
- 最近一次 RX word
- bus id

当前 DMA 上板读写验证中，四路 SPI 均已通过 FPGA ID/VERSION 读写测试，典型成功 ACK 为 `0x5E`。

## 5. 寄存器分组总览

| 分组 | 主要寄存器 | UI/业务用途 | 关键检查 |
|---|---|---|---|
| System | `ID`、`VERSION`、`STATUS`、`SAMPLE_CLOCK_HZ` | 连接状态、版本显示、时钟显示 | ID/VERSION 匹配，sample clock 为 100 MHz |
| DAC8562 | `DAC8562_DATA_A/B`、`CONTROL`、`STATUS`、`APPLIED_A/B`、`UPDATE_COUNT` | 0..2.5 V 输出控制，AGC 控制电压 | initialized=1，busy=0，error=0 |
| AD9708 AWG | `DAC1_CFG`、`DAC2_CFG`、`DAC*_FREQ_WORD_*`、`DAC*_AWG_CFG`、`AWG_CONTROL` | CH1/CH2 波形输出、满量程、频率、相位 | enable 生效，输出稳定 |
| AD9288 frontend | `ADC_FRONTEND`、`ADC_DEBUG` | x1/x10 档位、ADC 输入状态 | 档位正确，数据非全零/非饱和 |
| Scope | `SCOPE_*` | 触发、预触发、采样深度、数据读取 | done=1，overflow=0，write_count 合理 |
| IQ | `IQ_WINDOW_*`、`IQ_I/Q_*`、`MAG_*`、`PHASE_*` | I/Q、幅度、相位结果读取 | 窗口完成，结果随输入变化 |
| Capture | `CAPTURE_*` | 原始快速采集兼容入口 | done/status 正常 |
| ADC stats | `ADC_*_MINMAX`、`CLIP_COUNTS`、`SUM_*` | 幅度、clip、均值统计 | clip count 不异常 |
| FFT | `FFT_CONTROL`、`FFT_STATUS`、`FFT_READ_*`、`FFT_PEAK_*` | 1024 点功率谱、主峰 bin/功率 | done=1，overflow=0，峰值和谱线合理 |

## 6. UI 控件绑定建议

### 6.1 连接与版本页

| UI 控件/显示 | 访问动作 | 通过标准 |
|---|---|---|
| SPI bus 选择 | `fpga_axil_channel_init_bus()` | 返回 `HAL_OK` |
| FPGA 连接状态 | 读 `ID` | `0x41444441` |
| 寄存器版本 | 读 `VERSION` | `0x00050000` |
| sample clock | 读 `SAMPLE_CLOCK_HZ` | `100000000` |
| 通用状态 | 读 `STATUS` | 无业务 error bit |

建议 UI 在切换 SPI bus 后立即执行 ID/VERSION smoke，不通过则禁用该 bus 上的外设控制按钮。

### 6.2 DAC8562 控件

DAC8562 当前只使用 `0..2.5 V` 输出模式，不引入双极性或负电压模式。

| UI 控件 | 寄存器访问 | 备注 |
|---|---|---|
| OUTA code 输入 | 写 `DAC8562_DATA_A` | 低 16 bit 有效，范围 `0x0000..0xFFFF` |
| OUTB code 输入 | 写 `DAC8562_DATA_B` | 低 16 bit 有效，范围 `0x0000..0xFFFF` |
| OUTA 电压输入 | code = `round(mV * 65535 / 2500)` | 限幅到 `0..2500 mV` |
| OUTB 电压输入 | code = `round(mV * 65535 / 2500)` | 限幅到 `0..2500 mV` |
| 应用 OUTA | 写 `DAC8562_CONTROL.UPDATE_A` | 写后轮询 busy 清零 |
| 应用 OUTB | 写 `DAC8562_CONTROL.UPDATE_B` | 写后轮询 busy 清零 |
| 同步应用 A/B | 先写 DATA_A/B，再写 `UPDATE_ALL` | 推荐用于 AGC 同码扫描 |
| 清零 | 写 `ZERO_ALL` | 输出恢复到 0 V |
| 重新初始化 | 写 `REINITIALIZE` | 通信恢复或模块更换后使用 |
| 清 error | 写 `CLEAR_ERROR` | 清完后重新读 STATUS |

典型 OUTA/OUTB 同步更新：

```c
HAL_StatusTypeDef dac8562_write_ab(fpga_axil_channel_t *fpga, uint16_t code_a, uint16_t code_b)
{
  HAL_StatusTypeDef st;

  st = fpga_axil_write32(fpga,
                         AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_A),
                         code_a,
                         0x0FU);
  if (st != HAL_OK) return st;

  st = fpga_axil_write32(fpga,
                         AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_DATA_B),
                         code_b,
                         0x0FU);
  if (st != HAL_OK) return st;

  st = fpga_axil_write32(fpga,
                         AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC8562_CONTROL),
                         AC7100B_AD_DA_DAC8562_CONTROL_UPDATE_ALL_MASK,
                         0x0FU);
  return st;
}
```

写入后轮询：

- `DAC8562_STATUS.BUSY == 0`
- `DAC8562_STATUS.INITIALIZED == 1`
- `DAC8562_STATUS.ERROR == 0`
- `APPLIED_A/APPLIED_B` 与目标 code 一致

### 6.3 AD9708 AWG 控件

当前硬件观测关系：

- AD9708-1 对应示波器 CH1
- AD9708-2 对应示波器 CH2
- DAC8562 OUTB 控制 AD9708-1 AGC
- DAC8562 OUTA 控制 AD9708-2 AGC

AD9708 输出默认按满量程使用，幅度字段建议固定或默认 `255`。用户指定的 AGC 全码映射测试中，AD9708 输出频率固定为 `10 kHz`。

| UI 控件 | 寄存器访问 | 备注 |
|---|---|---|
| DAC1 enable | 写 `DAC1_CFG` bit0 | DAC1 即 AD9708-1/CH1 |
| DAC2 enable | 写 `DAC2_CFG` bit0 | DAC2 即 AD9708-2/CH2 |
| DAC1 amplitude | `DAC1_CFG[15:8]` | 满量程使用 `255` |
| DAC2 amplitude | `DAC2_CFG[15:8]` | 满量程使用 `255` |
| DAC1 offset | `DAC1_CFG[23:16]` | 典型中点 `128` |
| DAC2 offset | `DAC2_CFG[23:16]` | 典型中点 `128` |
| DAC1 frequency | `DAC1_FREQ_WORD_LO/HI` | 由 sample clock 换算 FTW |
| DAC2 frequency | `DAC2_FREQ_WORD_LO/HI` | 由 sample clock 换算 FTW |
| DAC1 waveform | `DAC1_AWG_CFG` | 波形枚举由 FPGA RTL/头文件定义为准 |
| DAC2 waveform | `DAC2_AWG_CFG` | 波形枚举由 FPGA RTL/头文件定义为准 |
| 相位偏移 | `DAC1/2_PHASE_OFFSET` | 用于相位调节 |
| 相位复位 | `AWG_CONTROL.DAC1/2_PHASE_RESET` | pulse bit |

配置通道时优先使用头文件 helper：

```c
uint32_t cfg = AC7100B_DAC_CFG_VALUE(1U, 255U, 128U);

fpga_axil_write32(&fpga,
                  AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_DAC1_CFG),
                  cfg,
                  0x0FU);
```

满量程 10 kHz 输出建议流程：

1. 读取 `SAMPLE_CLOCK_HZ`，确认 sample clock。
2. 计算 10 kHz 对应 FTW。
3. 写 `DAC1_FREQ_WORD_LO/HI` 和 `DAC2_FREQ_WORD_LO/HI`。
4. 写 `DAC1_CFG`、`DAC2_CFG`：enable=1，amplitude=255，offset=128。
5. 写 `DAC1_AWG_CFG`、`DAC2_AWG_CFG` 为 sine。
6. 写 `AWG_CONTROL` 触发相位复位或同步启动。
7. 示波器 CH1/CH2 观察输出。

### 6.4 AD9288 前端和 Scope 控件

AD9288 当前用于外部信号采集。理论映射关系：

- x1 档：`-512 mV .. +512 mV`
- x10 档：`-5.12 V .. +5.12 V`

| UI 控件 | 寄存器访问 | 备注 |
|---|---|---|
| 前端档位 x10 | 写 `ADC_FRONTEND = AC7100B_AD_DA_ADC_FRONTEND_AC_X10_VALUE` | 当前值 `0x00` |
| 前端档位 x1 | 写 `ADC_FRONTEND = AC7100B_AD_DA_ADC_FRONTEND_AC_X1_VALUE` | 当前值 `0x0A` |
| 触发源 A/B | `SCOPE_TRIGGER_CFG` source field | A 或 B |
| 上升/下降沿 | `SCOPE_TRIGGER_CFG` edge field | rising/falling |
| A 触发电平 | `SCOPE_A_TRIGGER_LEVEL` | ADC code |
| B 触发电平 | `SCOPE_B_TRIGGER_LEVEL` | ADC code |
| 预触发 | `SCOPE_PRETRIGGER` | 例如 512 |
| 采样深度 | `SCOPE_CAPTURE_DEPTH` | 不超过 FPGA scope buffer |
| 单次采集 | 写 `SCOPE_CONTROL.SINGLE` | 然后轮询 DONE |
| 强制触发 | 写 `SCOPE_CONTROL.FORCE_TRIGGER` | 调试用 |
| 清状态 | 写 `SCOPE_CONTROL.CLEAR` | 新采集前建议执行 |
| 读取 A/B 数据 | 写 `SCOPE_READ_ADDRESS`，读 `SCOPE_READ_DATA_A/B` | 顺序读出 |

单次触发采集建议流程：

```text
1. 写 ADC_FRONTEND，选择 x1 或 x10。
2. 写 SCOPE_CAPTURE_DEPTH。
3. 写 SCOPE_PRETRIGGER。
4. 写 SCOPE_TRIGGER_CFG。
5. 写 SCOPE_A_TRIGGER_LEVEL / SCOPE_B_TRIGGER_LEVEL。
6. 写 SCOPE_CONTROL.CLEAR。
7. 写 SCOPE_CONTROL.SINGLE。
8. 轮询 SCOPE_STATUS：
   - DONE == 1 表示采集完成
   - OVERFLOW == 0 表示无溢出
   - WRITE_COUNT 合理
9. 从 SCOPE_READ_ADDRESS = 0 开始读取 A/B 数据。
```

高频输入下，如果频率估计失败，需同时检查采样率、decimation、采样窗口长度和主峰识别策略。500 kHz/1 MHz 下出现频率估计失败，可能是采样点数、窗口和算法分辨率不足导致，也可能是 x10 档链路中的直流分量、谐波或量程设置导致主峰不是基波。UI 侧应保留原始波形查看入口，不只显示频率估计结果。

### 6.5 IQ 控件

| UI 控件 | 寄存器访问 | 备注 |
|---|---|---|
| IQ window samples | 写 `IQ_WINDOW_SAMPLES` | 例如 `100000` |
| IQ window cycles | 写 `IQ_WINDOW_CYCLES` | 与输入频率相关 |
| IQ window mode | 写 `IQ_WINDOW_MODE` | 模式定义以头文件为准 |
| sample count | 读 `SAMPLE_COUNT` | 运行计数 |
| cycle count | 读 `CYCLE_COUNT` | 窗口计数 |
| A 路 I/Q | 读 `IQ_I_A_LO/HI`、`IQ_Q_A_LO/HI` | 64-bit 结果 |
| B 路 I/Q | 读 `IQ_I_B_LO/HI`、`IQ_Q_B_LO/HI` | 64-bit 结果 |
| A/B mag | 读 `MAG_A`、`MAG_B` | 幅度结果 |
| A/B phase | 读 `PHASE_A`、`PHASE_B` | 相位结果 |

64-bit 结果读取建议低高各读一次，并在 UI 上标记为一次快照值。若后续 FPGA 增加结果锁存或 sequence counter，应改为“读 sequence -> 读结果 -> 再读 sequence”避免跨窗口撕裂。

### 6.6 FFT 功率谱控件

FFT 模块固定为 1024 点、矩形窗、32-bit 功率谱读回。输入可选 ADC A 或 ADC B，频率换算使用：

```text
bin_hz = bin * sample_clock_hz / 1024
```

| UI 控件 | 寄存器访问 | 备注 |
|---|---|---|
| FFT enable | `FFT_CONTROL.ENABLE` | 建议运行前置 1 |
| 输入通道 | `FFT_CONTROL.INPUT_SEL` | `0`=ADC A，`1`=ADC B |
| 开始单帧 | 写 `FFT_CONTROL.START` | pulse bit，采集并计算 1024 点 |
| 清状态 | 写 `FFT_CONTROL.CLEAR` | 新一帧前建议执行 |
| 状态显示 | 读 `FFT_STATUS` | busy、done、overflow、input_sel |
| 固定配置 | 读 `FFT_CONFIG` | `nfft_log2=10`、`window=0`、`format=0` |
| 主峰显示 | 读 `FFT_PEAK_BIN`、`FFT_PEAK_POWER` | 主峰包含 DC bin 0 |
| 谱线游标 | 写 `FFT_READ_ADDRESS`，读 `FFT_READ_POWER` | bin 范围 `0..1023` |

单帧 FFT 建议流程：

```text
1. 获取 fft_lock。
2. 写 FFT_CONTROL.CLEAR。
3. 写 FFT_CONTROL.ENABLE，并设置 INPUT_SEL。
4. 写 FFT_CONTROL.ENABLE | INPUT_SEL | START。
5. 轮询 FFT_STATUS，直到 DONE==1 或 timeout。
6. 若 OVERFLOW==1，上报并允许重试。
7. 读 FFT_PEAK_BIN / FFT_PEAK_POWER / FFT_FRAME_COUNT。
8. 遍历 bin 0..1023：写 FFT_READ_ADDRESS，空读一次 FFT_READ_POWER，再读第二次作为该 bin 功率。
9. 释放 fft_lock。
```

实数输入会在 `k` 和 `1024-k` 同时出现镜像谱线。UI 若显示单音频率，应把这两个 bin 视为同一个频率候选，例如 bin 10 和 bin 1014 都对应约 `10 * sample_clock_hz / 1024`。`FFT_PEAK_BIN` 默认包含 DC bin 0；输入直流偏置较大或幅度太小时，主峰可能落在 bin 0。UI 可以提供“忽略 DC”选项，在完整谱读回后从 bin 1..1023 重新找峰。

## 7. 推荐业务封装函数

为了让 UI 不直接操作零散寄存器，建议在 MCU 应用层增加或整理如下封装。以下是建议接口，不要求全部已经存在。

```c
HAL_StatusTypeDef fpga_ui_open(fpga_axil_channel_t *fpga,
                               fpga_axil_bus_id_t bus,
                               volatile uint32_t *last_hal_status);

HAL_StatusTypeDef fpga_ui_read_identity(fpga_axil_channel_t *fpga,
                                         uint32_t *id,
                                         uint32_t *version,
                                         uint32_t *sample_clock_hz);

HAL_StatusTypeDef fpga_ui_dac8562_set_code(fpga_axil_channel_t *fpga,
                                           uint16_t code_a,
                                           uint16_t code_b,
                                           bool update_a,
                                           bool update_b);

HAL_StatusTypeDef fpga_ui_dac8562_set_voltage_mv(fpga_axil_channel_t *fpga,
                                                 uint16_t outa_mv,
                                                 uint16_t outb_mv);

HAL_StatusTypeDef fpga_ui_ad9708_set_channel(fpga_axil_channel_t *fpga,
                                             uint8_t channel,
                                             bool enable,
                                             uint8_t amplitude,
                                             uint8_t offset);

HAL_StatusTypeDef fpga_ui_ad9708_set_frequency_hz(fpga_axil_channel_t *fpga,
                                                  uint8_t channel,
                                                  uint32_t frequency_hz);

HAL_StatusTypeDef fpga_ui_adc_set_frontend(fpga_axil_channel_t *fpga,
                                           bool x1_range);

HAL_StatusTypeDef fpga_ui_scope_single(fpga_axil_channel_t *fpga,
                                       uint32_t trigger_cfg,
                                       uint32_t trigger_level_a,
                                       uint32_t trigger_level_b,
                                       uint32_t pretrigger,
                                       uint32_t depth);

HAL_StatusTypeDef fpga_ui_iq_read_result(fpga_axil_channel_t *fpga,
                                         /* result struct */ void *result);

HAL_StatusTypeDef fpga_ui_fft_run(fpga_axil_channel_t *fpga,
                                  uint8_t input_sel,
                                  uint32_t timeout_ms,
                                  uint16_t *peak_bin,
                                  uint32_t *peak_power,
                                  uint32_t *frame_count);

HAL_StatusTypeDef fpga_ui_fft_read_power(fpga_axil_channel_t *fpga,
                                         uint16_t bin,
                                         uint32_t *power);
```

UI 绑定时优先绑定这些业务函数，而不是直接绑定 `fpga_axil_write32()`。这样可以把互斥、timeout、状态轮询、错误码翻译和日志记录统一放在 MCU 侧。

## 8. 典型业务序列

### 8.1 启动自检

```text
1. 初始化选定 SPI bus。
2. 读 ID，必须等于 0x41444441。
3. 读 VERSION，必须等于 0x00050000。
4. 读 SAMPLE_CLOCK_HZ，确认 100 MHz。
5. 读 DAC8562_STATUS，确认 initialized=1、busy=0、error=0。
6. UI 标记 FPGA online。
```

### 8.2 DAC8562 0..2.5 V 输出

```text
1. UI 输入 OUTA/OUTB mV。
2. MCU 限幅到 0..2500 mV。
3. 换算 code = round(mV * 65535 / 2500)。
4. 写 DAC8562_DATA_A/B。
5. 写 UPDATE_A/UPDATE_B/UPDATE_ALL。
6. 轮询 DAC8562_STATUS busy 清零。
7. 读 APPLIED_A/B，更新 UI 回读值。
```

### 8.3 AD9708 满量程 10 kHz 输出

```text
1. 获取 sample clock。
2. 计算 10 kHz FTW。
3. 配置 DAC1/DAC2 frequency word。
4. 配置 DAC1/DAC2 enable=1、amplitude=255、offset=128。
5. 配置 waveform=sine。
6. 触发 phase reset/sync。
7. UI 显示 CH1/CH2 应有稳定输出。
```

### 8.4 AD9288 单次触发采集

```text
1. 选择 x1 或 x10 档。
2. 配置 trigger source、edge、level、pretrigger、depth。
3. clear scope。
4. single arm。
5. poll DONE，检查 OVERFLOW。
6. 读取波形数据。
7. 计算 p2p、mean、freq_est、clip count。
8. UI 同时显示原始波形和估算结果。
```

### 8.5 1024 点 FFT 功率谱

```text
1. 选择 ADC A 或 ADC B，必要时先设置 ADC_FRONTEND 为 x1/x10。
2. 写 FFT_CONTROL.CLEAR。
3. 写 FFT_CONTROL.ENABLE，并设置 INPUT_SEL。
4. 写 FFT_CONTROL.ENABLE | INPUT_SEL | START。
5. poll FFT_STATUS.DONE，检查 FFT_STATUS.OVERFLOW。
6. 读 FFT_PEAK_BIN、FFT_PEAK_POWER、FFT_FRAME_COUNT。
7. 对 bin 0..1023 写 FFT_READ_ADDRESS。
8. 每个地址空读一次 FFT_READ_POWER，再读第二次作为功率值。
9. UI 按 bin_hz = bin * sample_clock_hz / 1024 标注横轴。
10. 若用于单音频率显示，可忽略 bin 0 并合并 k/1024-k 镜像峰。
```

## 9. 寄存器访问注意事项

- 所有寄存器地址应使用 `AC7100B_AD_DA_ADDR(offset)` 和 `AC7100B_AD_DA_REG_*` 宏，不要在业务代码里散落硬编码 offset。
- 所有版本判断应使用 `AC7100B_AD_DA_ID_VALUE` 和 `AC7100B_AD_DA_VERSION_VALUE`。
- `CONTROL`、`AWG_CONTROL`、`SCOPE_CONTROL`、`DAC8562_CONTROL` 中的命令位多为 pulse/side-effect，不应假设写入后读回仍保持为 1。
- `FFT_CONTROL.START` 和 `FFT_CONTROL.CLEAR` 同样是 pulse/side-effect；启动时应保留 `ENABLE` 和 `INPUT_SEL` 的目标值。
- `FFT_READ_POWER` 是注册读回，写 `FFT_READ_ADDRESS` 后建议空读一次或延时后再取值。
- `FFT_PEAK_BIN` 包含 DC bin；输入幅度过小或 DC 偏置较大时，bin 0 可能压过目标单音。
- 对 busy/done 类状态轮询必须带 timeout。
- UI 滑条类控件不要在拖动过程中无限高频写 FPGA；建议节流或在 release 时写入，实时预览场景也应限制刷新率。
- AGC 全码扫描等长任务应独占 DAC8562 和 AD9708 资源，并阻止 UI 手动写同一外设。
- 若 SPI 访问失败，先记录 bus id、addr、write/read、data、strobe、HAL status、ACK，再提示用户检查连接或重试。

## 10. 当前上板验证记录

截至 2026-07-05，FPGA `0x00050000` bitstream 已完成 JTAG smoke 和 FFT 单音验证：

| 项目 | 结果 |
|---|---|
| ID readback | `0x41444441` |
| VERSION readback | `0x00050000` |
| FFT 输入 | ADC A / ADC B |
| FFT 配置 | 1024 点，矩形窗，32-bit 功率谱 |
| 信号源 | bin 10 单音，约 `976562.5 Hz` |
| ADC A 主峰 | bin 1014，bin 10 镜像非零 |
| ADC B 主峰 | bin 10，bin 1014 镜像非零 |
| 注意事项 | 小幅度输入会被 DC bin 主导；x10 档约 1.5 Vpp 后主峰稳定出现在目标镜像 bin |

2026-07-04 的 `0x00040000` 正式 AD/DA 外设寄存器访问已完成 DMA 模式上板读写验证：

| 项目 | 结果 |
|---|---|
| 启动测试宏 | `AD_DA_SPI_ENTRY_STARTUP_TEST=1` |
| SPI bus | SPI2/SPI3/SPI4/SPI5 |
| pass mask | `0x0000000F` |
| fail mask | `0x00000000` |
| ID readback | 四路均为 `0x41444441` |
| VERSION readback | 四路均为 `0x00040000` |
| 写回测试 | SPI2 `0x22220002`，SPI3 `0x33330003`，SPI4 `0x44440004`，SPI5 `0x55550005` |
| cross-read | 四路交叉读回均匹配 |
| 典型 DMA ACK | `0x5E` |
| 典型 HAL status | `0` |

该历史记录说明 MCU 侧四路 SPI 到 FPGA 统一 AD/DA 寄存器窗口的基本 DMA 读写链路已经通过。`0x00050000` 上板后，MCU 侧需要用新版头文件重新执行 ID/VERSION smoke，并补充 FFT 业务级封装、互斥和错误显示。

## 11. 后续维护规则

- FPGA 寄存器 RDL 或生成头文件更新后，必须同步检查本文档。
- MCU 侧不再使用迁移前旧 AD9708/AD9288 AXIS/BRAM 寄存器假设。
- UI 控件绑定应优先绑定 MCU 业务函数，不直接绑定裸寄存器地址。
- 新增寄存器时，需要补充：
  - offset 和 bit 字段
  - 读写属性
  - 默认值
  - side-effect
  - UI 控件绑定建议
  - timeout/error 处理
  - 上板验证记录
