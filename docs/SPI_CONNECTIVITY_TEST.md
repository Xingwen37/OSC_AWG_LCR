# FPGA SPI Connectivity Test Firmware

This document records the retained firmware path for checking STM32N6 to FPGA
SPI2/SPI3/SPI4/SPI5 connectivity.

## Purpose

Use this firmware when the board needs a direct communication check for all four
MCU-to-FPGA SPI links. It is independent from the AD9288/AD9708 application
tests and is meant for bring-up, connector checks, and regression after
hardware rework.

The test runs each bus sequentially:

- SPI2, CS = PC1
- SPI3, CS = PD7
- SPI4, CS = PE11
- SPI5, CS = PH6

The FPGA must be programmed with the reference multi-AXI bitstream:

```powershell
cd D:\project\FPGA_Agent\xc7a100t\system_design
& 'D:\Xilinx\Vivado\2023.2\bin\vivado.bat' -mode batch -source projects/c7a100t_reference/tcl/program_bit.tcl -tclargs build/ac7100b_mcu_multi_axi/output/ac7100b_mcu_multi_axi.bit
```

## MCU Build

The retained test is implemented in:

- `Appli/Core/Src/fpga_spi_connectivity_test.c`
- `Appli/Core/Inc/fpga_spi_connectivity_test.h`

It is compiled into the project but remains disabled unless this CMake option is
set:

```text
FPGA_SPI_CONNECTIVITY_STARTUP_TEST=1
```

Recommended build command for a standalone connectivity firmware:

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

Optionally preserve the generated ELF under a fixed name:

```powershell
Copy-Item -Force Appli\build\Debug\AWG_OSC_Appli.elf Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf
```

Build outputs are ignored by git, so regenerate the ELF when needed.

## MCU Program

```powershell
cd D:\project\stm32n6\OSC_AWG_LCR
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli_spi_connectivity.elf -g 0x34000400
```

If using the normal output name:

```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
```

## Result Variables

Get current addresses from the ELF before reading memory:

```powershell
& 'D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin\arm-none-eabi-nm.exe' -n Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf | Select-String 'g_fpga_spi_conn_'
```

Core variables:

- `g_fpga_spi_conn_sample_count`
- `g_fpga_spi_conn_result`: 1 = PASS, 2 = FAIL
- `g_fpga_spi_conn_pass_mask`: expected `0xF`
- `g_fpga_spi_conn_fail_mask`: expected `0x0`
- `g_fpga_spi_conn_channel_phase[4]`
- `g_fpga_spi_conn_channel_item_pass_mask[4]`: expected `0x7FFF` per channel
- `g_fpga_spi_conn_channel_item_fail_mask[4]`: expected `0`
- `g_fpga_spi_conn_channel_expected[4]`
- `g_fpga_spi_conn_channel_actual[4]`
- `g_fpga_spi_conn_axil_words_written[4]`: expected `8192` per channel
- `g_fpga_spi_conn_axil_words_read[4]`: expected `8192` per channel
- `g_fpga_spi_conn_axil_bytes_verified[4]`: expected `32768` per channel

The channel order is SPI2, SPI3, SPI4, SPI5.

Example read after one run:

```powershell
STM32_Programmer_CLI -c port=SWD mode=HotPlug -halt -r32 <g_fpga_spi_conn_sample_count_addr> 400
```

Use HotPlug halt so SRAM state is not cleared by reset.

## Test Coverage

Each channel performs:

- status signature read
- protocol error injection and recovery
- CRC/header/length/command error counter checks
- AXI core ID read
- readonly/unmapped DECERR checks
- scratch register write/read
- byte-lane WSTRB checks
- BRAM last-address write/read
- 8192 32-bit word BRAM write/read with per-channel salt
- final status check

The default connectivity firmware uses conservative SPI prescaling:

```text
g_fpga_spi_conn_baud_prescaler = 0x00200020
```

This keeps link/connectivity diagnosis separate from high-speed stress testing.

## 2026-06-28 Board Result

With reference FPGA bitstream `ac7100b_mcu_multi_axi.bit` and the retained
connectivity firmware:

```text
g_fpga_spi_conn_sample_count = 1
g_fpga_spi_conn_result       = 2
g_fpga_spi_conn_pass_mask    = 0x7
g_fpga_spi_conn_fail_mask    = 0x8
```

Interpretation:

- SPI2 PASS
- SPI3 PASS
- SPI4 PASS
- SPI5 FAIL

Observed SPI5 details:

```text
expected ACK = 0x5E
actual ACK   = 0xFF
last TX      = A5 5A 04 00 20 00 ... 04 D9 8A 19
last RX      = mostly FF
```

FPGA-side debug counters at the same stop point:

```text
SPI2 frame=000081BE sck=00551098 byte=000AA213 header_err=00000001
SPI3 frame=000081BE sck=00551166 byte=000AA213 header_err=00000001
SPI4 frame=00008024 sck=00541D31 byte=000A83A5 header_err=00000001
SPI5 frame=00000003 sck=0000015A byte=0000002B header_err=00000002
```

Conclusion: the retained firmware and FPGA framework can validate all four
links. In this run, SPI2/SPI3/SPI4 completed the full test matrix while SPI5
still showed a physical/protocol receive issue.
