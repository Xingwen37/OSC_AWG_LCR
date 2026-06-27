# AD9708 SPI4 scope sweep test

## Purpose

This optional firmware test drives the FPGA AD9708 waveform generator through
MCU SPI4 only. It is used for board-level oscilloscope validation after the
FPGA AD9708 bitstream is loaded.

SPI5 is intentionally not part of this validation round.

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

1. SPI4 bus initialization.
2. FPGA AD/DA ID and version readback.
3. Continuous waveform sweep.

The normal full startup digital test can be run first by enabling
`AD9708_FULL_STARTUP_TEST`. In the 2026-06-28 validation this produced:

- phase: `0xFFFF0001`
- error: `0x00000000`
- case count: 40
- pass count: 40

## Sweep matrix

The continuous sweep uses:

- bus: SPI4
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

The SPI4 AXI bridge occasionally misses a transaction immediately after board
programming or during rapid case changes. The sweep test therefore uses short
delays and up to 10 retries while switching cases. This keeps the analog sweep
running long enough for oscilloscope capture without hiding persistent errors:
any exhausted retry still sets `g_ad9708_test_error` and stops the sweep.

## Host-side capture

The FPGA workspace includes two scripts:

- `tools/ad9708_scope_sweep_capture.py`
- `tools/ad9708_stress_monitor.py`

They use SWD to read the sweep phase and PyVISA to read the RIGOL DHO4404.

2026-06-28 captured artifacts:

- internal waveform matrix summary:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep\ad9708_scope_sweep_report.md`
- 10-minute stress log:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep\ad9708_10min_stress.csv`
- final stress screenshot:
  `D:\project\FPGA_Agent\xc7a100t\system_design\reports\ad9708_scope_sweep\ad9708_after_10min_stress.png`
