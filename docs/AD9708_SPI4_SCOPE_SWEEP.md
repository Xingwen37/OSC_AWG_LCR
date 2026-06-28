# AD9708 SPI4/SPI5 split scope sweep test

## Purpose

This optional firmware test drives the FPGA AD9708 waveform generator through a
split MCU bus assignment:

- AD9708 CH1 / DAC9708 1: MCU SPI4, CS = PE11
- AD9708 CH2 / DAC9708 2: MCU SPI5, CS = PH6

It is used for board-level oscilloscope validation after the FPGA AD9708
bitstream is loaded.

## Build options

Enable the startup digital test and the continuous scope sweep:

```powershell
cmake -S Appli -B Appli/build/Debug `
  -DAD9708_FULL_STARTUP_TEST=1 `
  -DAD9708_SCOPE_SWEEP_TEST=1

cmake --build Appli/build/Debug --target AWG_OSC_Appli -j 8
```

The root CMake project forwards these cache options to the `Appli` external
project as well.

## Program command

After the FPGA has been programmed, load the MCU Debug ELF to RAM:

```powershell
STM32_Programmer_CLI `
  -c port=SWD freq=1000 mode=UR `
  -halt `
  -w Appli/build/Debug/AWG_OSC_Appli.elf `
  -g 0x34000400
```

## Test flow

`ad9708_scope_sweep_test()` performs:

1. SPI5 bus initialization.
2. SPI4 bus initialization.
3. FPGA AD/DA ID and version readback on both buses.
4. Continuous waveform sweep.

The normal full startup digital test can be run first by enabling
`AD9708_FULL_STARTUP_TEST`. The split-bus test validates that:

- CH1 configuration, generation, table write/read, and commit go through SPI4.
- CH2 configuration, generation, table write/read, and commit go through SPI5.
- Global start/stop is issued through SPI4 after both channels are committed.

SPI5 is initialized and read first. On this board the SPI5 AXI entry is
first-frame sensitive if SPI4 is used first after programming; initializing and
probing SPI5 first makes the split sweep repeatable.

## Sweep matrix

The continuous sweep uses:

- bus assignment: SPI4 for CH1, SPI5 for CH2
- target frequency: 100 kHz
- waveforms: sine, square, saw, pulse
- point counts: 16, 64, 256, 1024, 4096
- channels: both AD9708 channels use the same waveform and point count

Each case stays active for about 2.2 seconds. The test loops forever.

## Status variables

The host reads `g_ad9708_test_phase` and the following adjacent variables with
`STM32_Programmer_CLI -r32`.

For sweep cases:

```text
g_ad9708_test_phase = 0xA1000000 | (waveform << 16) | (point_index << 8)
```

Waveform index:

- 0: sine
- 1: square
- 2: saw
- 3: pulse

Point index:

- 0: 16
- 1: 64
- 2: 256
- 3: 1024
- 4: 4096

`g_ad9708_test_error` stays zero while the sweep is healthy.

## Reliability note

The SPI AXI bridge can miss a transaction immediately after board programming
or during rapid case changes. The sweep test therefore uses short delays and up
to 10 retries while switching cases. This keeps the analog sweep running long
enough for oscilloscope capture without hiding persistent errors: any exhausted
retry still sets `g_ad9708_test_error` and stops the sweep.

`fpga_axil_configure_spi()` also applies the same SPI kernel clock setup used by
the retained SPI2/SPI3/SPI4/SPI5 connectivity test: SPI4/SPI5 use IC9 from PLL2
with divider 16 and SPI prescaler 32.

## Host-side capture

The FPGA workspace includes two scripts:

- `tools/ad9708_scope_sweep_capture.py`
- `tools/ad9708_stress_monitor.py`

They use SWD to read the sweep phase and PyVISA to read the RIGOL DHO4404.

2026-06-28 captured artifacts:

- split SPI internal waveform matrix summary:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep_spi4_ch1_spi5_ch2_20260628_0805\ad9708_scope_sweep_report.md`
- split SPI summary CSV:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep_spi4_ch1_spi5_ch2_20260628_0805\ad9708_scope_sweep_summary.csv`
- 1-minute split SPI stress log:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep_spi4_ch1_spi5_ch2_20260628_0805\ad9708_1min_stress.csv`

Split SPI validation result:

- scope sweep captured 20/20 waveform/point-count cases, 40 channel traces
  total.
- stress monitor sampled 12 times over 60 seconds.
- `g_ad9708_test_error` remained `0x00000000`.
- case/pass counters advanced monotonically from `76/76` to `125/125`.
- two samples landed mid-case with `case_count = pass_count + 1`; later samples
  caught up, so this is treated as a monitor timing artifact rather than a
  persistent failure.
