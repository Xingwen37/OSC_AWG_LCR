# SI5351 clock generator

This project uses an external SI5351A-B-GTR with a 25 MHz crystal. The device is
connected to STM32 I2C2:

- `SI5351_SDA`: PD4 / I2C2_SDA
- `SI5351_SCL`: PD14 / I2C2_SCL
- 7-bit I2C address: `0x60`

The driver lives in `BSP/SI5351/`.

## Driver notes

- Call `si5351_init()` before configuring outputs.
- Use `si5351_set_frequency()` for a single output.
- Use `si5351_configure_outputs()` when several outputs must remain active at
  different frequencies. This API plans CLK0/CLK1/CLK2 together so a later
  single-channel change does not accidentally break an earlier channel.
- The stable multi-output range is currently limited to `2.5 kHz` to
  `112.5 MHz`.
- Output enable pin control is masked with register 9 (`0xFF`) during init so
  external OEB state does not silently disable clock outputs.
- Do not force register 183 crystal load unless the board crystal network has
  been revalidated. On this board, explicitly writing the 10 pF load setting
  was observed to stop a marginal 25 MHz crystal. The verified path leaves the
  power-on crystal load behavior intact.
- For cleaner high-frequency outputs, the planner prefers even integer
  MultiSynth dividers. For example, `100 MHz` uses `800 MHz / 8`, not
  `900 MHz / 9`.

## Verified outputs

The following configurations were verified on the scope after replacing the
faulty SI5351 device:

| Test | Result |
| --- | --- |
| CLK0 XTAL passthrough | 25 MHz observed |
| CLK0 PLL/MS output | 1 MHz observed |
| CLK0 single API output | 100 MHz observed, 10 ns period |
| Multi-output | CLK0 = 10 MHz, CLK1 = 25 MHz, CLK2 = 50 MHz all observed |

## FPGA input verification

The SI5351 CLK0/CLK1/CLK2 outputs were also verified at the FPGA input pins
with the Vivado diagnostic project:

`D:/project/FPGA_Agent/xc7a100t/system_design/projects/c7a100t_si5351_clk_diag`

| SI5351 output | FPGA pin | Expected | ILA 1 ms delta | Result |
| --- | --- | --- | --- | --- |
| CLK0 | E16 | 10 MHz | 10000-10001 | Pass |
| CLK1 | D16 | 25 MHz | 25001 | Pass |
| CLK2 | B15 | 50 MHz | 50004 | Pass |

The FPGA design samples each clock input in the 200 MHz system-clock domain and
latches the number of rising edges in a 1 ms window. A passing capture has
`clk0_ok`, `clk1_ok`, `clk2_ok`, and `all_ok` all high. The last verified CSV
capture was written to:

`D:/project/FPGA_Agent/xc7a100t/system_design/build/c7a100t_si5351_clk_diag/output/si5351_ila_capture.csv`

## Startup test hook

`Appli/ThreadX/App/app_threadx.c` contains the SI5351 startup test used by the
FPGA AD/DA external-clock build. It is disabled by default because SI5351 and
the capacitive touchscreen share `PD14/PD4`; enabling the startup probe
reconfigures those pins back to I2C2 and breaks GUI touch input.

```c
#define SI5351_ENABLE_FPGA_CLK_TEST 0
```

Only set it to `1` for dedicated FPGA clock tests where touch input is not
needed, or after the SI5351/touch bus ownership has been redesigned.

The current AD/DA bring-up frequencies are:

- CLK0 = 50 MHz
- CLK1 = 50 MHz
- CLK2 = 50 MHz

## Troubleshooting checklist

If I2C works but no clock appears:

1. Confirm the 25 MHz crystal is oscillating.
2. Confirm VDDO/output-bank power is present at the SI5351.
3. Confirm register 9 reads back `0xFF` so OEB is masked.
4. Test CLK0 XTAL passthrough before PLL/MS output. If passthrough works, the
   output stage and route are healthy.
5. For 25 MHz or faster outputs, avoid slow timebase/ROLL mode on the scope.
   Use DC coupling, 10x probe, short ground, and a sampling rate high enough to
   avoid aliasing.
