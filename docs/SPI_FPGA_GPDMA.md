# SPI 与 FPGA 通信：GPDMA 配置、测试与开关

本文记录 MCU 通过 SPI2/SPI3/SPI4/SPI5 与 FPGA 通信时的 DMA 配置、测试方法和注意事项。

当前结论：SPI2–SPI5 使用 **GPDMA1**，不要再切回 HPDMA。HPDMA 在本板实测中可以产生 SPI 时钟/传输活动，但 RX 数据不可靠；GPDMA 已通过 FPGA full AXI 测试。

## 当前 SPI DMA 映射

| SPI | TX DMA | RX DMA | Request |
| --- | --- | --- | --- |
| SPI2 | GPDMA1 Channel 0 | GPDMA1 Channel 1 | `GPDMA1_REQUEST_SPI2_TX/RX` |
| SPI3 | GPDMA1 Channel 2 | GPDMA1 Channel 3 | `GPDMA1_REQUEST_SPI3_TX/RX` |
| SPI4 | GPDMA1 Channel 4 | GPDMA1 Channel 5 | `GPDMA1_REQUEST_SPI4_TX/RX` |
| SPI5 | GPDMA1 Channel 6 | GPDMA1 Channel 7 | `GPDMA1_REQUEST_SPI5_TX/RX` |

通道配置原则：

- TX：`DMA_MEMORY_TO_PERIPH`，source increment，destination fixed。
- RX：`DMA_PERIPH_TO_MEMORY`，source fixed，destination increment。
- Data width：byte。
- Burst length：1。
- Mode：normal。
- Transfer allocated port：保持当前已验证的 `Port0 | Port0`。
- GPDMA channel、SPI、GPIO 均配置为 secure/privileged，和当前 TrustZone 工程一致。

## GPDMA 与 HPDMA 选择

GPDMA 更适合普通外设 request 驱动的传输，例如 SPI、USART、I2C、ADC、定时器等。SPI2–SPI5 的 TX/RX request 可以直接绑定到 GPDMA1 channel。

HPDMA 更偏高性能大块搬运或特定高速数据路径。它的名字听起来更快，但并不代表更适合 SPI 外设。对当前 FPGA SPI 链路来说，瓶颈主要在 SPI 时钟、片选时序、FPGA 侧 FIFO/AXI bridge 和协议开销，而不是 GPDMA 本身。

本工程实测结果：

- HPDMA：SPI 线上有活动，但 RX buffer 读回异常，测试失败。
- GPDMA：SPI2/SPI3/SPI4/SPI5 全部通过。

因此当前项目约定：**SPI ↔ FPGA 通信使用 GPDMA1**。

## DMA buffer 与 cache

SPI DMA buffer 必须避免 D-cache coherency 问题。当前工程提供：

```c
#define GPDMA_BUFFER __attribute__((section(".noncacheable"), aligned(32)))
```

对应 linker script 中的 `.noncacheable` 段位于内部 SRAM，并由 `sys_mpu_config()` 标记为 Non-cacheable。

如果后续临时使用 cacheable buffer，必须在 DMA 前后调用：

- `gpdma_prepare_tx_buffer()`
- `gpdma_prepare_rx_buffer()`
- `gpdma_complete_rx_buffer()`

优先方案仍然是：大块 SPI DMA buffer 直接放 `.noncacheable`。

## 启动自测开关

FPGA SPI/GPDMA 启动自测默认关闭，避免普通固件启动时占用 SPI 总线或依赖 FPGA bitstream。

默认配置在：

```cmake
FPGA_SPI_GPDMA_STARTUP_TEST=0
```

文件：`Appli/CMakeLists.txt`

`main.c` 中的调用由数值宏保护：

```c
#if FPGA_SPI_GPDMA_STARTUP_TEST
  fpga_spi_gpdma_startup_test();
#endif
```

需要重新开启测试时，把宏改为：

```cmake
FPGA_SPI_GPDMA_STARTUP_TEST=1
```

然后重新构建 Debug。

## FPGA 测试流程

测试工程：

```text
D:\project\FPGA_Agent\xc7a100t\system_design
```

当前使用 full AXI SPI bitstream：

```text
build\ac7100b_mcu_multi_axi\output\ac7100b_mcu_multi_axi.bit
```

下载 FPGA：

```powershell
& 'D:\Xilinx\Vivado\2023.2\bin\vivado.bat' `
  -mode batch `
  -source projects/c7a100t_reference/tcl/program_bit.tcl `
  -tclargs build/ac7100b_mcu_multi_axi/output/ac7100b_mcu_multi_axi.bit
```

构建并从 RAM 运行 MCU Debug：

```powershell
cmake --preset Debug
cmake --build --preset Debug

& 'D:\ST\STM32CubeCLT_1.21.0\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe' `
  -c port=SWD mode=UR -halt `
  -w Appli\build\Debug\AWG_OSC_Appli.elf `
  -g 0x34000400
```

用 `arm-none-eabi-nm` 找测试结果变量地址：

```powershell
& 'D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin\arm-none-eabi-nm.exe' `
  -n Appli\build\Debug\AWG_OSC_Appli.elf |
  Select-String 'g_fpga_spi_gpdma_test_(done|result|pass_mask|fail_mask)'
```

用 OpenOCD 读回变量：

```powershell
& tools\xpack-openocd-0.12.0-7\bin\openocd.exe `
  -f interface/stlink.cfg `
  -f target/stm32n6x.cfg `
  -c init -c halt `
  -c 'mdw <done_addr> 1' `
  -c 'mdw <result_addr> 1' `
  -c 'mdw <pass_mask_addr> 1' `
  -c 'mdw <fail_mask_addr> 1' `
  -c shutdown
```

通过时应看到：

```text
done      = 0x47504431  // "GPD1"
result    = 0x00000001
pass_mask = 0x0000000f
fail_mask = 0x00000000
```

`pass_mask = 0x0f` 表示 SPI2、SPI3、SPI4、SPI5 四路全部通过。

## 后续大数据传输建议

如果后续 MCU 与 FPGA 之间需要传递大量数据，优先优化以下点：

1. 增大单次 DMA block size，减少小包频繁启动 DMA。
2. TX/RX buffer 使用 `.noncacheable`，并保持 32 字节对齐。
3. 使用 `HAL_SPI_TransmitReceive_DMA()` 做全双工传输，避免 TX/RX 时序错位。
4. FPGA 侧使用 FIFO/streaming，避免 MCU 等 FPGA 内部慢逻辑。
5. 必要时并行使用 SPI2–SPI5 四路链路。
6. 再考虑提高 SPI clock；每次提频后都需要重新跑 full AXI 测试。

不要优先通过“换回 HPDMA”来提速。当前板级证据显示，GPDMA 是 SPI 外设通信的稳定路径。
