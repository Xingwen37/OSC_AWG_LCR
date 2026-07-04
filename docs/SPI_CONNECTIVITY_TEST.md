# FPGA SPI 连通性测试固件

本文档记录用于检查 STM32N6 与 FPGA 之间 SPI2/SPI3/SPI4/SPI5
连通性的保留测试固件。

## 用途

当需要直接验证 MCU 到 FPGA 的 4 路 SPI 通信链路时，使用该固件。它独立于
AD9288/AD9708 应用测试，主要用于板级 bring-up、连接器检查、硬件返修后的
回归验证。

测试按顺序依次执行 4 路总线：

- SPI2，CS = PC1
- SPI3，CS = PD7
- SPI4，CS = PE11
- SPI5，CS = PH6

FPGA 侧需要先下载 reference multi-AXI bitstream：

```powershell
cd D:\project\FPGA_Agent\xc7a100t\system_design
& 'D:\Xilinx\Vivado\2023.2\bin\vivado.bat' -mode batch -source projects/c7a100t_reference/tcl/program_bit.tcl -tclargs build/ac7100b_mcu_multi_axi/output/ac7100b_mcu_multi_axi.bit
```

## MCU 编译

保留测试代码位于：

- `Appli/Core/Src/fpga_spi_connectivity_test.c`
- `Appli/Core/Inc/fpga_spi_connectivity_test.h`

该模块会参与工程编译，但默认不运行。只有打开下面的 CMake 开关后，启动时
才会执行四路 SPI 连通性测试：

```text
FPGA_SPI_CONNECTIVITY_STARTUP_TEST=1
```

推荐使用下面命令生成独立连通性测试固件：

```powershell
cd D:\project\stm32n6\OSC_AWG_LCR
cmake -S Appli -B Appli\build\Debug -DCMAKE_BUILD_TYPE=Debug `
  -DFPGA_SPI_CONNECTIVITY_STARTUP_TEST=1 `
  -DFPGA_SPI_GPDMA_STARTUP_TEST=0 `
  -DDAC8562_CLOSED_LOOP_STARTUP_TEST=0 `
  -DAD9708_FULL_STARTUP_TEST=0 `
  -DAD9708_SCOPE_SWEEP_TEST=0
cmake --build Appli\build\Debug
```

可以选择把生成的 ELF 另存为固定名称，避免被后续普通编译覆盖：

```powershell
Copy-Item -Force Appli\build\Debug\AWG_OSC_Appli.elf Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf
```

构建产物已被 git 忽略；需要使用时重新生成即可。

## MCU 烧录

Debug RAM 下载统一使用 STM32CubeProgrammer CLI，不使用 OpenOCD 烧录或启动测试固件。
通用流程见 `docs/BUILD_AND_FLASH.md` 的“加载到 RAM 运行(Debug)”。

```powershell
cd D:\project\stm32n6\OSC_AWG_LCR
cmake --build --preset Debug
STM32_Programmer_CLI -c port=SWD mode=UR -halt `
  -w Appli/build/Debug/AWG_OSC_Appli_spi_connectivity.elf `
  -g 0x34000400
```

若出现 `failed to download Sector[0]`，或命令显示启动成功但测试结果始终为
`SampleCount=0`，先完整断电数秒后重新上电，再执行同一条 CubeProgrammer 命令。
不要切换到 OpenOCD 绕过该恢复流程。

如果使用普通输出文件名：

```powershell
Ctrl+Shift+P -> Tasks: Run Task -> Run from RAM (Debug)
```

## 结果变量

读内存前，先从 ELF 中获取当前符号地址：

```powershell
& 'D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin\arm-none-eabi-nm.exe' -n Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf | Select-String 'g_fpga_spi_conn_'
```

核心结果变量：

- `g_fpga_spi_conn_sample_count`
- `g_fpga_spi_conn_result`：1 = PASS，2 = FAIL
- `g_fpga_spi_conn_pass_mask`：期望 `0xF`
- `g_fpga_spi_conn_fail_mask`：期望 `0x0`
- `g_fpga_spi_conn_channel_phase[4]`
- `g_fpga_spi_conn_channel_item_pass_mask[4]`：每路期望 `0x7FFF`
- `g_fpga_spi_conn_channel_item_fail_mask[4]`：期望 `0`
- `g_fpga_spi_conn_channel_expected[4]`
- `g_fpga_spi_conn_channel_actual[4]`
- `g_fpga_spi_conn_axil_words_written[4]`：每路期望 `8192`
- `g_fpga_spi_conn_axil_words_read[4]`：每路期望 `8192`
- `g_fpga_spi_conn_axil_bytes_verified[4]`：每路期望 `32768`

通道顺序固定为 SPI2、SPI3、SPI4、SPI5。

单轮运行后可用下面命令读取结果区域：

```powershell
STM32_Programmer_CLI -c port=SWD mode=HotPlug -halt -r32 <g_fpga_spi_conn_sample_count_addr> 400
```

建议使用 HotPlug halt，避免 reset 清空 SRAM 中的测试结果。

## 测试覆盖项

每一路 SPI 都会执行：

- 状态签名读取
- 协议错误注入与恢复
- CRC/header/length/command 错误计数检查
- AXI core ID 读取
- 只读寄存器/unmapped 地址 DECERR 检查
- scratch 寄存器写读
- WSTRB 字节写使能检查
- BRAM 最后地址写读
- 8192 个 32-bit word BRAM 写读，每路使用不同 salt
- 最终状态检查

默认连通性固件使用保守 SPI 分频：

```text
g_fpga_spi_conn_baud_prescaler = 0x00200020
```

这样可以把“链路/连接诊断”和“高速压力测试”分开，避免混淆问题来源。

## 2026-06-28 上板结果

使用 reference FPGA bitstream `ac7100b_mcu_multi_axi.bit` 与保留连通性固件时，
本次实测结果如下：

```text
g_fpga_spi_conn_sample_count = 1
g_fpga_spi_conn_result       = 2
g_fpga_spi_conn_pass_mask    = 0x7
g_fpga_spi_conn_fail_mask    = 0x8
```

解释：

- SPI2 PASS
- SPI3 PASS
- SPI4 PASS
- SPI5 FAIL

SPI5 观测细节：

```text
expected ACK = 0x5E
actual ACK   = 0xFF
last TX      = A5 5A 04 00 20 00 ... 04 D9 8A 19
last RX      = mostly FF
```

同一停止点下，FPGA 侧 debug 计数器为：

```text
SPI2 frame=000081BE sck=00551098 byte=000AA213 header_err=00000001
SPI3 frame=000081BE sck=00551166 byte=000AA213 header_err=00000001
SPI4 frame=00008024 sck=00541D31 byte=000A83A5 header_err=00000001
SPI5 frame=00000003 sck=0000015A byte=0000002B header_err=00000002
```

结论：该保留固件与 FPGA reference 框架可以验证四路 SPI 链路。本次测试中，
SPI2/SPI3/SPI4 完成完整测试矩阵并通过，SPI5 仍存在物理链路或协议接收异常。

## 诊断指令

可以使用脚本自动解析 ELF 中的 `g_fpga_spi_conn_*` 符号地址，然后通过 `HotPlug` 读取 MCU SRAM 中的测试状态并打印最终结果：

```powershell
cd D:\project\stm32n6\OSC_AWG_LCR
powershell -ExecutionPolicy Bypass -File scripts\spi_connectivity_diag.ps1
```

默认读取 `Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf`，并在读取前执行一次 `HotPlug -halt`。脚本不会 reset MCU，因此不会清空测试结果。

如果 ELF 路径不同，可以显式指定：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\spi_connectivity_diag.ps1 -Elf Appli\build\Debug\AWG_OSC_Appli.elf
```

脚本会输出：

- 总体 `PASS/FAIL`、`sample_count`、`pass_mask`、`fail_mask`
- SPI2/SPI3/SPI4/SPI5 每路的 phase、项目 pass/fail mask、mismatch、期望值/实际值
- 每路 frame/byte 计数、BRAM 写读 word 数、已验证字节数、response retry
- CRC/header/length/cmd 主动错误注入计数
- 失败通道的最后 TX/RX 帧内容

退出码约定：

- `0`：四路 SPI 全部通过，且每路完整项目 mask 全覆盖
- `2`：任一路 SPI 失败、项目未覆盖、BRAM 验证不足或结果尚未完成
