# MCU/SPI AC7100B AD/DA Register Adaptation Validation - 2026-07-04

## Scope

Validate that the STM32N6 firmware can access the migrated FPGA
`ac7100b_ad_da_regs` register map through the MCU SPI AXI-Lite protocol.

FPGA target:

- Base address: `0x00200000`
- ID: `0x41444441`
- VERSION: `0x00040000`
- Sample clock: `100000000`

MCU image:

- ELF: `Appli/build/Debug/AWG_OSC_Appli.elf`
- Startup tests enabled: `DAC8562_CLOSED_LOOP_STARTUP_TEST=1`,
  `AD9708_FULL_STARTUP_TEST=1`, `AD9288_SCOPE_STARTUP_TEST=1`

## Commands

Build:

```powershell
cmake --build --preset Debug
```

Run from RAM:

```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
```

Read result variables:

```powershell
STM32_Programmer_CLI -c port=SWD mode=HotPlug -halt -r32 0x340E3614 100
STM32_Programmer_CLI -c port=SWD mode=HotPlug -halt -r32 0x340E3694 204
```

## Result Summary

Overall MCU/SPI register adaptation result: PASS for the active validation
path.

The SPI4 AXI-Lite path completed the new AD/DA register-map validation:

- `g_ad9708_test_phase = 0xFFFF0001`
- `g_ad9708_test_error = 0x00000000`
- `g_ad9708_test_case_count = 4`
- `g_ad9708_test_pass_count = 4`
- ID readback: `0x41444441`
- VERSION readback: `0x00040000`
- STATUS readback: `0x00000001`
- sample clock readback: `100000000`
- DAC1 cfg readback: `0x0080FF01`
- DAC2 cfg readback: `0x0080FF01`
- DAC1 FTW readback for 10 kHz at 100 MHz: `0x00068DB8_BAC710CB`
- DAC2 FTW readback for 100 kHz at 100 MHz: `0x00418937_4BC6A7F0`
- IQ window/mode register readback: `0x00000005`
- IQ sample/cycle counters and raw I/Q result registers were readable.
- IQ capture status/data registers were readable.
- Scope status readback after clear: `0x00000000`

The DAC8562 SPI2 closed-loop validation also passed:

- `g_dac8562_test_done = 0x44414331`
- `g_dac8562_test_result = 1`
- `g_dac8562_test_error = 0`
- ID readback: `0x41444441`
- VERSION readback: `0x00040000`
- Test codes: OUTA `0x4000`, OUTB `0x8000`
- Applied codes matched target codes
- Final zero-code check passed

The AD9288 scope/capture validation over the new unified register map also
passed through the SPI4 AXI-Lite path:

- `g_ad9288_scope_test_phase = 0xFFFF0001`
- `g_ad9288_scope_test_error = 0x00000000`
- `g_ad9288_scope_test_case_count = 3`
- `g_ad9288_scope_test_pass_count = 3`
- ID readback: `0x41444441`
- VERSION readback: `0x00040000`
- STATUS readback: `0x00000001`
- sample clock readback: `100000000`
- ADC frontend write/readback: x1 `0x0A`, then x10 `0x00`
- Scope status: `0x01000004`
- Scope done: `1`
- Scope overflow: `0`
- Scope write count: `256`
- Scope sample readback checkpoints:
  - A0/B0: `0x00000000` / `0x00000000`
  - Amid/Bmid: `0x00000004` / `0x00000002`
  - Alast/Blast: `0x00000004` / `0x00000002`
- Scope stats A/B: `0x00040404` / `0x00020202`
- ADC min/max and clip-count registers were readable with no clip counts set.

## SPI5 Note

SPI5 was probed but is not used as the blocking validation path for this run.
The probe recorded:

- `g_ad9708_test_spi5_probe_id = 0xFFFFFFFF`
- `g_ad9708_test_spi5_probe_error = 0x000F0201`
- `g_ad9708_test_spi5_probe_hal_status = 0`

Per board-side observation, this is treated as a hardware connection issue and
does not block the MCU/SPI register adaptation result. Re-test SPI5 after the
connection is restored.

## Acceptance Mapping

- MCU can read ID/version: PASS through SPI4 and SPI2.
- MCU can control DAC8562 registers: PASS through SPI2.
- MCU can control AD9708 AWG registers: PASS through SPI4.
- MCU can trigger and read AD9288 scope/capture registers: PASS through SPI4.
- MCU can write/read IQ control, result, and capture registers: PASS through SPI4.
- MCU can write/read scope control/status registers: PASS through SPI4.
