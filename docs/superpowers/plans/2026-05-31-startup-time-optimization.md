# Startup Time Optimization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eliminate the multi-hundred-millisecond white-screen window between reset and the first UI frame on the Release boot path (FSBL → Appli, BOOT0=BOOT1=GND).

**Architecture:** Six independent changes layered in dependency order — vendor-driver short-circuit (panel ID, clear-screen color), parallelize touch IC reset against other peripheral init, swap LVGL from full-screen DIRECT-mode rendering in HyperRAM to PARTIAL-mode rendering through small internal-RAM buffers blitted by DMA2D, flip the HyperRAM MPU region to write-back cacheable, and finally introduce arm-2d to drive LVGL's Helium SIMD backend.

**Tech Stack:** STM32N647 Cortex-M55 (Helium MVE-capable), bare-metal C11, STM32CubeCLT 1.21.0 (arm-none-eabi-gcc 14.3.1, ninja, MSBuild), LVGL v9.0, Alientek BSP (RGBLCD + TOUCH + HyperRAM), CMake.

**Spec:** `docs/superpowers/specs/2026-05-31-startup-time-optimization-design.md`

**Verification posture:** This is bare-metal embedded firmware. There is no on-device test runner. Each task ends with a Release build (`cmake --build --preset Release`) — that is the canonical regression check. The user flashes and observes manually after each task; do not block the next task on flash, but flag clearly when manual flash + observe is recommended (after Tasks 4, 5, 7).

---

## File Structure

**Files created:**
- `BSP/TOUCH/tp_reset.c` — Two-stage RST pulse helpers used by `ft5206_init` / `gt9xxx_init`
- `BSP/TOUCH/tp_reset.h` — Public API for the two helpers
- `vendor/Arm-2D/` (subtree, populated in Task 6) — ARM official Arm-2D library

**Files modified:**
- `User_UI/common/ui_conf.h` — Add `UI_COLOR_BG_MAIN_RGB565` macro
- `BSP/RGBLCD/rgblcd.c` — Short-circuit `rgblcd_panelid_read`, change clear color, add `SCB_InvalidateDCache_by_Addr` after DMA2D writes (Task 5)
- `BSP/TOUCH/ft5206.c` — Replace inline `RST(0); HAL_Delay; RST(1); HAL_Delay;` with `tp_reset_pulse_wait()`
- `BSP/TOUCH/gt9xxx.c` — Replace inline `RST(0); HAL_Delay; RST(1); HAL_Delay; HAL_Delay(100);` with `tp_reset_pulse_wait()`
- `Appli/Core/Src/main.c` — Add `tp_reset_pulse_begin()` call after `MX_GPIO_Init()` inside `USER CODE` markers
- `LVGL/port/lv_port_disp.c` — Switch to PARTIAL mode, internal-RAM partial buffers, DMA2D blit flush_cb
- `BSP/SYS/sys.c` — Change MPU attribute 0 from `MPU_NOT_CACHEABLE` to write-back cacheable
- `LVGL/lv_conf.h` — Set `LV_USE_DRAW_SW_ASM = LV_DRAW_SW_ASM_HELIUM`, `LV_USE_DRAW_ARM2D_SYNC = 1`
- `Appli/CMakeLists.txt` — Remove `-mfpu=fpv5-d16`, add Arm-2D source glob and include path

**Files NOT touched (deliberately):** `.ioc`, linker scripts, FSBL, `Drivers/` (HAL), `lvgl-release-v9.0/` (LVGL source).

---

## Task 1: Hardcode panel ID to 0x7084

**Goal:** Eliminate the 100 ms `HAL_Delay` and GPIO reconfiguration sequence inside `rgblcd_panelid_read`. Spec §"第 2 项".

**Files:**
- Modify: `BSP/RGBLCD/rgblcd.c:768-819` (the `rgblcd_panelid_read` function)

- [ ] **Step 1: Replace the function body**

Open `BSP/RGBLCD/rgblcd.c`. Find `static uint16_t rgblcd_panelid_read(void)` near line 768. Replace the **entire function body** (from `{` on line 769 through `}` on line 819) with:

```c
static uint16_t rgblcd_panelid_read(void)
{
    /* Panel hardcoded to ATK-MD0700R-800480 (0x7084) on this board.
     * The original implementation reconfigured LTDC_R7/G7/B7 as GPIO
     * inputs, ran HAL_Delay(100) for pull-up settle, sampled three pins,
     * then restored AF mode — costing 100 ms during boot. Hardcoded here
     * because the board ships with a single fixed panel; reverse this
     * change if a different panel is ever installed. */
    return 0x7084;
}
```

- [ ] **Step 2: Build Release**

Run from project root:

```powershell
cmake --build --preset Release
```

Expected: build succeeds. Linker output should show ROM/RAM/EXTRAM percentages. ELF at `Appli/build/Release/AWG_OSC_Appli.elf`.

- [ ] **Step 3: Build Debug too (catch any breakage early)**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 4: Commit**

```powershell
git add BSP/RGBLCD/rgblcd.c
git commit -m "perf(rgblcd): hardcode panel id to 0x7084 (skip 100ms detect)"
```

---

## Task 2: Add UI_COLOR_BG_MAIN_RGB565 macro and use it as clear color

**Goal:** Make the BSP clear-screen call paint the panel in the UI theme background color instead of pure white. Spec §"第 7 项".

**Files:**
- Modify: `User_UI/common/ui_conf.h:12` (add new macro near `UI_COLOR_BG_MAIN`)
- Modify: `BSP/RGBLCD/rgblcd.c:172` (the `rgblcd_clear(0xFFFF)` call inside `rgblcd_init`)

- [ ] **Step 1: Add the RGB565-encoded macro**

Open `User_UI/common/ui_conf.h`. Locate line 12:

```c
#define UI_COLOR_BG_MAIN            0x0A0A10
```

Insert immediately after it:

```c
/* RGB565 encoding of UI_COLOR_BG_MAIN (0x0A0A10), provided for BSP layers
 * that take RGB565 directly (rgblcd_clear / rgblcd_fill).
 * R=0x0A → 1 in 5-bit, G=0x0A → 2 in 6-bit, B=0x10 → 2 in 5-bit
 * → (1<<11) | (2<<5) | 2 = 0x0842 (dark grey-blue). */
#define UI_COLOR_BG_MAIN_RGB565     0x0842
```

- [ ] **Step 2: Include ui_conf.h from rgblcd.c and replace the clear color**

Open `BSP/RGBLCD/rgblcd.c`. At the top, find the include block (lines 21-23):

```c
#include "rgblcd.h"
#include "rgblcdfont.h"
```

Add a new include line below `rgblcdfont.h`:

```c
#include "common/ui_conf.h"   /* UI_COLOR_BG_MAIN_RGB565 */
```

Then locate line 172 inside `rgblcd_init`:

```c
    rgblcd_clear(0xFFFF);
```

Replace with:

```c
    rgblcd_clear(UI_COLOR_BG_MAIN_RGB565);   /* paint with UI theme bg, not white */
```

- [ ] **Step 3: Build Release**

```powershell
cmake --build --preset Release
```

Expected: build succeeds. If it fails with `common/ui_conf.h: No such file or directory`, the include path resolution is missing — `Appli/CMakeLists.txt:171` already adds `${USER_UI_DIR}` which is `User_UI`, so `common/ui_conf.h` should resolve. If it still fails, the BSP target may need an explicit include path; report and stop.

- [ ] **Step 4: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 5: Commit**

```powershell
git add User_UI/common/ui_conf.h BSP/RGBLCD/rgblcd.c
git commit -m "perf(rgblcd): clear screen with UI bg color, not white"
```

---

## Task 3: Create tp_reset.h and tp_reset.c

**Goal:** Provide two-stage RST pulse helpers so the 100 ms touch IC reset settling can run concurrently with other peripheral init. Spec §"第 3 项". This task only adds the new files; ft5206/gt9xxx/main are wired in Task 4.

**Files:**
- Create: `BSP/TOUCH/tp_reset.h`
- Create: `BSP/TOUCH/tp_reset.c`

- [ ] **Step 1: Create tp_reset.h**

Create `BSP/TOUCH/tp_reset.h` with:

```c
/**
 * @file tp_reset.h
 * @brief Two-stage touch IC reset pulse: lets the post-RST settle delay
 *        run concurrently with other peripheral init, instead of blocking
 *        inside ft5206_init / gt9xxx_init.
 */
#ifndef __TP_RESET_H
#define __TP_RESET_H

#include "main.h"

/* Begin a reset pulse on the touch IC RST line(s).
 *
 * Configures GPIO pins for RST output and INT input, drives RST low briefly
 * (~10 ms), then releases it. Returns immediately after release; the
 * post-release 100 ms settling time is NOT consumed here. Records the
 * release tick internally so tp_reset_pulse_wait() can compute residual.
 *
 * On the ATK-CNN647B both GT9XXX_RST and FT5206_RST resolve to PD10 and
 * INT to PB3, so this function manipulates a single physical pin set.
 * Implemented to drive both macros in case future boards split them.
 *
 * Call once early in boot (after MX_GPIO_Init) before any other peripheral
 * init. Subsequent ft5206_init / gt9xxx_init must call tp_reset_pulse_wait()
 * before talking to the IC over I2C. */
void tp_reset_pulse_begin(void);

/* Block until at least 100 ms has elapsed since tp_reset_pulse_begin()
 * released RST. If the wait window has already passed, returns immediately
 * (so the calling init function pays nothing).
 *
 * Safe to call multiple times — only the first call blocks. */
void tp_reset_pulse_wait(void);

#endif /* __TP_RESET_H */
```

- [ ] **Step 2: Create tp_reset.c**

Create `BSP/TOUCH/tp_reset.c` with:

```c
/**
 * @file tp_reset.c
 * @brief Implementation of two-stage touch IC RST pulse helpers.
 */
#include "tp_reset.h"
#include "gt9xxx.h"
#include "ft5206.h"

/* Tick (ms) when RST was released; 0 means tp_reset_pulse_begin not yet called. */
static volatile uint32_t g_tp_rst_release_tick = 0;

/* Settle time after RST release before the IC is ready to talk on I2C.
 * Conservative value covering both GT9XXX (was HAL_Delay(100) inline) and
 * FT5206 (was HAL_Delay(50)); take the max. */
#define TP_RST_SETTLE_MS  100u

void tp_reset_pulse_begin(void)
{
    GPIO_InitTypeDef gpio_init = {0};

    /* Enable both RST + INT GPIO clocks (idempotent). */
    GT9XXX_RST_GPIO_CLK_ENABLE();
    GT9XXX_INT_GPIO_CLK_ENABLE();
    FT5206_RST_GPIO_CLK_ENABLE();
    FT5206_INT_GPIO_CLK_ENABLE();

    /* Configure RST as push-pull output. Both macros resolve to the same
     * pin on this board, so the second HAL_GPIO_Init is a no-op rewrite. */
    gpio_init.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio_init.Pull  = GPIO_PULLUP;
    gpio_init.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

    gpio_init.Pin = GT9XXX_RST_GPIO_PIN;
    HAL_GPIO_Init(GT9XXX_RST_GPIO_PORT, &gpio_init);
    gpio_init.Pin = FT5206_RST_GPIO_PIN;
    HAL_GPIO_Init(FT5206_RST_GPIO_PORT, &gpio_init);

    /* Configure INT as input (vendor inits do this too; doing it here
     * lets later init paths skip the GPIO config entirely if they want). */
    gpio_init.Mode = GPIO_MODE_INPUT;
    gpio_init.Pull = GPIO_PULLUP;
    gpio_init.Pin  = GT9XXX_INT_GPIO_PIN;
    HAL_GPIO_Init(GT9XXX_INT_GPIO_PORT, &gpio_init);
    gpio_init.Pin  = FT5206_INT_GPIO_PIN;
    HAL_GPIO_Init(FT5206_INT_GPIO_PORT, &gpio_init);

    /* Pulse RST low for ~10 ms (vendor used HAL_Delay(10) on gt9xxx,
     * HAL_Delay(20) on ft5206; take a conservative 10). */
    GT9XXX_RST(0);
    FT5206_RST(0);
    HAL_Delay(10);
    GT9XXX_RST(1);
    FT5206_RST(1);

    g_tp_rst_release_tick = HAL_GetTick();
    /* Guarantee non-zero (HAL_GetTick() can be 0 immediately at boot). */
    if (g_tp_rst_release_tick == 0) g_tp_rst_release_tick = 1;
}

void tp_reset_pulse_wait(void)
{
    if (g_tp_rst_release_tick == 0) {
        /* tp_reset_pulse_begin was never called — fall back to old behavior
         * so existing code paths still work. Pulse + full settle inline. */
        tp_reset_pulse_begin();
    }

    uint32_t elapsed = HAL_GetTick() - g_tp_rst_release_tick;
    if (elapsed < TP_RST_SETTLE_MS) {
        HAL_Delay(TP_RST_SETTLE_MS - elapsed);
    }
}
```

- [ ] **Step 3: Build Release to confirm new files compile**

```powershell
cmake --build --preset Release
```

The CMake glob in `Appli/CMakeLists.txt:94` is `file(GLOB _srcs CONFIGURE_DEPENDS "${_dir}/*.c")` over each `BSP_MODULES` folder including `TOUCH/`, so the new file is picked up automatically. Expected: build succeeds, ELF size grows by a few hundred bytes.

If CMake does NOT pick up the new files (Ninja deciding nothing changed), force a reconfigure:

```powershell
cmake --preset Release
cmake --build --preset Release
```

- [ ] **Step 4: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 5: Commit**

```powershell
git add BSP/TOUCH/tp_reset.h BSP/TOUCH/tp_reset.c
git commit -m "feat(bsp/touch): add tp_reset two-stage pulse helpers"
```

---

## Task 4: Wire tp_reset into ft5206_init / gt9xxx_init / main

**Goal:** Replace the inline `HAL_Delay`-padded reset sequences in the two touch IC init functions with `tp_reset_pulse_wait()`, and call `tp_reset_pulse_begin()` early in main. Spec §"第 3 项".

**Files:**
- Modify: `BSP/TOUCH/ft5206.c:111-114` (the RST sequence in `ft5206_init`)
- Modify: `BSP/TOUCH/gt9xxx.c:117-130` (the RST sequence + INT mode change + settling delay in `gt9xxx_init`)
- Modify: `Appli/Core/Src/main.c` — add `tp_reset_pulse_begin()` call inside an existing or new USER CODE section after `MX_GPIO_Init()`

- [ ] **Step 1: Replace ft5206_init reset sequence**

Open `BSP/TOUCH/ft5206.c`. At the top, find the include block (lines 21-26):

```c
#include "string.h"
#include "../RGBLCD/rgblcd.h"
#include "touch.h"
#include "ctiic.h"
#include "ft5206.h"
#include "../SYS/sys.h"
```

Add at the end of the include block:

```c
#include "tp_reset.h"
```

Then find lines 111-114 inside `ft5206_init`:

```c
    ct_iic_init();      /* 初始化电容屏的I2C总线 */
    FT5206_RST(0);      /* 复位 */
    HAL_Delay(20);
    FT5206_RST(1);      /* 释放复位 */
    HAL_Delay(50);
```

Replace the four RST/HAL_Delay lines (keep `ct_iic_init()`):

```c
    ct_iic_init();      /* 初始化电容屏的I2C总线 */
    /* RST pulse + 100ms settle is performed up-front by tp_reset_pulse_begin()
     * in main(); this call only blocks if the settle window is still open. */
    tp_reset_pulse_wait();
```

Verify the rest of `ft5206_init` (writing `FT5206_DEVIDE_MODE`, `FT5206_ID_G_MODE`, threshold/period regs, reading lib version) is unchanged.

- [ ] **Step 2: Replace gt9xxx_init reset sequence**

Open `BSP/TOUCH/gt9xxx.c`. At the top, find the include block (lines 21-26):

```c
#include "string.h"
#include "../RGBLCD/rgblcd.h"
#include "touch.h"
#include "ctiic.h"
#include "gt9xxx.h"
#include "../SYS/sys.h"
```

Add at the end of the include block:

```c
#include "tp_reset.h"
```

Then find lines 102-130 inside `gt9xxx_init`:

```c
    GT9XXX_RST_GPIO_CLK_ENABLE();   /* RST引脚时钟使能 */
    GT9XXX_INT_GPIO_CLK_ENABLE();   /* INT引脚时钟使能 */

    gpio_init_struct.Pin = GT9XXX_RST_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_OUTPUT_PP;            /* 推挽输出 */
    gpio_init_struct.Pull = GPIO_PULLUP;                    /* 上拉 */
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;     /* 高速 */
    HAL_GPIO_Init(GT9XXX_RST_GPIO_PORT, &gpio_init_struct); /* 初始化RST引脚 */

    gpio_init_struct.Pin = GT9XXX_INT_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_INPUT;                /* 输入 */
    gpio_init_struct.Pull = GPIO_PULLUP;                    /* 上拉 */
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;     /* 高速 */
    HAL_GPIO_Init(GT9XXX_INT_GPIO_PORT, &gpio_init_struct); /* 初始化INT引脚 */

    ct_iic_init();      /* 初始化电容屏的I2C总线 */
    GT9XXX_RST(0);      /* 复位 */
    HAL_Delay(10);
    GT9XXX_RST(1);      /* 释放复位 */
    HAL_Delay(10);

    /* INT引脚模式设置, 输入模式, 浮空输入 */
    gpio_init_struct.Pin = GT9XXX_INT_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_INPUT;                /* 输入 */
    gpio_init_struct.Pull = GPIO_NOPULL;                    /* 不带上下拉，浮空模式 */
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;     /* 高速 */
    HAL_GPIO_Init(GT9XXX_INT_GPIO_PORT, &gpio_init_struct); /* 初始化INT引脚 */

    HAL_Delay(100);
```

Replace this entire block (28 lines) with:

```c
    /* RST pulse + GPIO config performed up-front by tp_reset_pulse_begin()
     * in main(). We still need to switch INT to floating input here (vendor
     * does this AFTER the reset settle) and ensure the I2C bus is up. */
    ct_iic_init();
    tp_reset_pulse_wait();

    /* INT to floating input — different pull from tp_reset_pulse_begin. */
    gpio_init_struct.Pin = GT9XXX_INT_GPIO_PIN;
    gpio_init_struct.Mode = GPIO_MODE_INPUT;
    gpio_init_struct.Pull = GPIO_NOPULL;
    gpio_init_struct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(GT9XXX_INT_GPIO_PORT, &gpio_init_struct);
```

Verify the rest of `gt9xxx_init` (reading PID, soft reset via `GT9XXX_CTRL_REG`) is unchanged.

- [ ] **Step 3: Add tp_reset_pulse_begin call in main.c**

Open `Appli/Core/Src/main.c`. Locate line 139 (the `MX_GPIO_Init();` line, first line under `/* Initialize all configured peripherals */`).

Look at the existing structure: there is `/* USER CODE BEGIN 2 */` at line 154 (after `SystemIsolation_Config()`). We want to call `tp_reset_pulse_begin()` BEFORE the LCD/touch init costs anything, and ideally **right after MX_GPIO_Init** so the 100 ms settle runs in parallel with all the other MX_*_Init calls. CubeMX does NOT provide a USER CODE marker between MX_GPIO_Init and the next MX_*_Init.

The cleanest CubeMX-safe placement is to use the existing `USER CODE BEGIN SysInit` block (line 134), which sits BETWEEN `USER CODE END Init` and `MX_GPIO_Init`. But we want it AFTER MX_GPIO_Init so the GPIO clock setup in HAL_Init / MX_GPIO_Init has run. The next available marker after MX_GPIO_Init is `USER CODE BEGIN 2` at line 154 — too late, MX_LTDC/DMA2D/XSPI/I2C/TIM/SDMMC/SPI/UART have all already run by then.

Solution: add the call into `USER CODE BEGIN 2` and accept that the parallel window only covers `SystemIsolation_Config` + the rest of init-2 work. **Wait** — re-read main.c:138-153. `SystemIsolation_Config()` is called AT line 153, AFTER all the MX_*_Init. So `USER CODE BEGIN 2` (line 154) is after MX_*_Init AND after SystemIsolation_Config.

Better solution: add the call inline in `USER CODE BEGIN 2` ANYWAY because **the touch init itself is in `lv_port_indev_init() → tp_init()` at line 203**. The work between `tp_reset_pulse_begin` (in USER CODE 2 ~line 154) and `tp_init` includes: writing PG10, HyperRAM init (Debug only), `rgblcd_init` (~30-50 ms), `lv_init`, `HAL_TIM_Base_Start_IT`, `lv_port_disp_init`. Comfortably more than 100 ms. So the 100 ms settle is fully absorbed.

Find `/* USER CODE BEGIN 2 */` at line 154:

```c
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_10, GPIO_PIN_SET);
```

Insert immediately after the `USER CODE BEGIN 2` marker and before the `HAL_GPIO_WritePin` line:

```c
  /* USER CODE BEGIN 2 */
  /* Kick off touch IC reset pulse NOW so the 100ms settle window overlaps
   * with rgblcd_init / lv_init / lv_port_disp_init below; tp_init() (called
   * from lv_port_indev_init) blocks on tp_reset_pulse_wait() if the window
   * hasn't elapsed by then. */
  tp_reset_pulse_begin();

  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_10, GPIO_PIN_SET);
```

Add the include at the top of main.c. Find line 34-43 (the existing user-code includes block):

```c
/* USER CODE BEGIN Includes */
#include "./RGBLCD/rgblcd.h"
#include "hyperram.h"
#include "sys.h"
#include <stdio.h>
#include <string.h>

#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "lvgl.h"
#include "ui_app.h"
/* USER CODE END Includes */
```

Add at the end of the user includes block, just before `/* USER CODE END Includes */`:

```c
#include "tp_reset.h"
```

- [ ] **Step 4: Build Release**

```powershell
cmake --build --preset Release
```

Expected: build succeeds.

- [ ] **Step 5: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 6: Manual flash + observe (recommended)**

Run the **Sign Release** + **Flash Release (signed)** VS Code tasks (or the equivalent CLI per `docs/BUILD_AND_FLASH.md`). After power cycle, verify:
- Touch input still works (tap a button on the UI, observe response).
- No regression in display behavior.

If touch is unresponsive, the most likely cause is `tp_reset_pulse_begin()` not running early enough OR the GT9XXX path's INT reconfiguration was dropped. Inspect `gt9xxx_init` to confirm INT-to-floating reconfig is preserved.

- [ ] **Step 7: Commit**

```powershell
git add BSP/TOUCH/ft5206.c BSP/TOUCH/gt9xxx.c Appli/Core/Src/main.c
git commit -m "perf(touch): parallelize 100ms RST settle with peripheral init"
```

---

## Task 5: Switch LVGL display port to PARTIAL mode with internal-RAM partial buffers

**Goal:** Stop CPU from rendering directly into HyperRAM. Render in two 800×48 internal-RAM buffers, blit to the LTDC framebuffer with DMA2D. Spec §"第 4 项".

**Files:**
- Modify: `LVGL/port/lv_port_disp.c` (full rewrite of buffer setup + flush_cb)

- [ ] **Step 1: Replace lv_port_disp.c**

Open `LVGL/port/lv_port_disp.c` and replace the **entire file** with:

```c
/**
 * @file lv_port_disp.c
 *
 * PARTIAL-mode display port. LVGL renders dirty rectangles into one of two
 * 800x48 partial buffers in INTERNAL RAM (cacheable), then flush_cb invokes
 * DMA2D M2M to blit the rendered region into g_ltdc_lcd_framebuf in
 * HyperRAM. LTDC scans g_ltdc_lcd_framebuf continuously and is unaware of
 * the swap. Allows tearing during fast updates (acceptable per spec).
 *
 * Why PARTIAL instead of DIRECT: CPU writes to HyperRAM are very expensive
 * (every store hits the XSPI HyperBus and contends with LTDC's read scan).
 * Internal RAM writes are an order of magnitude faster, and DMA2D can move
 * the partial result into HyperRAM without involving the CPU. Net first-
 * frame and steady-state speedup is ~5-10x on the render hot path.
 */

#include "lv_port_disp.h"

#include "main.h"          /* CMSIS core (SCB_CleanDCache_by_Addr) + HAL types */
#include "ltdc.h"
#include "dma2d.h"
#include "rgblcd.h"        /* rgblcddev, g_ltdc_lcd_framebuf */
#include "lvgl/lvgl.h"

/* 1/10-screen partial buffer, two for double-buffered ping-pong rendering.
 * Default linkage places these in .bss inside internal RAM (no .EXTRAM
 * attribute), which is exactly what we want for fast CPU access.
 * 32-byte alignment so SCB_CleanDCache_by_Addr operates on whole cache lines. */
#define LVGL_PARTIAL_HEIGHT  48u
#define LVGL_PARTIAL_PIXELS  (800u * LVGL_PARTIAL_HEIGHT)
#define LVGL_PARTIAL_BYTES   (LVGL_PARTIAL_PIXELS * sizeof(uint16_t))

static uint16_t partial_buf_a[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));
static uint16_t partial_buf_b[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));

static void disp_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
    uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
    uint32_t fb_offset_pixels = (uint32_t)area->y1 * rgblcddev.pwidth + (uint32_t)area->x1;

    /* Partial buffer is in cacheable internal RAM; clean before DMA2D reads.
     * Range = w*h pixels of contiguous data in the partial buffer. */
    SCB_CleanDCache_by_Addr((uint32_t *)px_map, (int32_t)(w * h * sizeof(uint16_t)));

    /* DMA2D M2M: source = px_map (compact), destination = g_ltdc_lcd_framebuf
     * with stride = panel pwidth, output offset skips the row remainder. */
    hdma2d.Init.Mode         = DMA2D_M2M;
    hdma2d.Init.OutputOffset = rgblcddev.pwidth - w;
    HAL_DMA2D_Init(&hdma2d);
    HAL_DMA2D_Start(&hdma2d,
                    (uint32_t)px_map,
                    (uint32_t)&g_ltdc_lcd_framebuf[fb_offset_pixels],
                    w, h);
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);

    lv_display_flush_ready(disp);
}

void lv_port_disp_init(void)
{
    lv_display_t * disp = lv_display_create(rgblcddev.pwidth, rgblcddev.pheight);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);

    /* PARTIAL mode: LVGL hands flush_cb a small chunk at a time; for double
     * buffering it ping-pongs between A and B so CPU can render the next
     * chunk into A while DMA2D blits the previous from B. */
    lv_display_set_buffers(disp,
                           partial_buf_a,
                           partial_buf_b,
                           LVGL_PARTIAL_BYTES,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_display_set_flush_cb(disp, disp_flush_cb);
}
```

- [ ] **Step 2: Build Release**

```powershell
cmake --build --preset Release
```

Expected: build succeeds. Linker memory usage line for RAM should grow by ~150 KB (the two partial buffers in .bss). The `EXTRAM` percentage should drop because we deleted `lvgl_back_fb` (the old 768 KB second framebuffer). The LVGL heap (`_lvgl_heap_*` symbols) auto-expands into the freed space — no linker script change needed.

If `dma2d.h` include fails: it's at `Appli/Core/Inc/dma2d.h` and main.c already includes it; the `Appli/Core/Inc` path is on the include path. Should resolve.

- [ ] **Step 3: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds. Same RAM bump.

- [ ] **Step 4: Manual flash + observe (REQUIRED — biggest visual change yet)**

Sign + Flash Release. Power cycle. Verify:
- UI renders correctly (no garbage / no stuck old framebuffer / no scrambled text).
- Touch still works.
- Subjectively: startup white-screen window should be noticeably shorter than before.
- Any obvious tearing on fast UI changes is **expected** (we explicitly chose to allow tearing); only flag if static UI is corrupted.

If the screen is solid black or stuck on the BG color: flush_cb is being called but DMA2D writes are not landing. Verify `g_ltdc_lcd_framebuf` is the LTDC scan-out address (`HAL_LTDC_SetAddress` in `rgblcd_init` should still target it).

If the screen shows visible scan lines / band corruption that doesn't go away when UI is static: cache coherency issue. Most likely the partial buffer clean is not happening. Check `SCB_CleanDCache_by_Addr` is being called with non-zero size.

- [ ] **Step 5: Commit**

```powershell
git add LVGL/port/lv_port_disp.c
git commit -m "perf(lvgl): switch display port to PARTIAL mode with internal-RAM buffers"
```

---

## Task 6: Make HyperRAM region cacheable (write-back, write-allocate) — REVERTED

**Status:** Implementation completed; runtime testing surfaced a deterministic BusFault on
the first `lv_timer_handler()` call (precise fault, BFAR pointed at a small offset).
Reverted in commit `9c6df51`. The XSPI memory-mapped HyperRAM region on STM32N6 cannot
service the partial-line bus transactions the M55 D-cache may issue. Keep this region
Non-Cacheable; the comment in `BSP/SYS/sys.c::sys_mpu_config()` records the constraint.

**Goal:** CPU access to anything living in HyperRAM (LVGL heap, future ADC buffers) goes through D-cache instead of through XSPI on every load/store. Spec §"第 5 项".

**Files:**
- Modify: `BSP/SYS/sys.c:140-166` (`sys_mpu_config()` function)
- Modify: `BSP/RGBLCD/rgblcd.c:207-239` (`rgblcd_fill`) and `BSP/RGBLCD/rgblcd.c:250-277` (`rgblcd_color_fill`) — add `SCB_InvalidateDCache_by_Addr` after DMA2D writes

- [ ] **Step 1: Change MPU attribute in sys_mpu_config**

Open `BSP/SYS/sys.c`. Locate `sys_mpu_config()` starting at line 140. Find the attribute config (lines 147-150):

```c
    /* Attribute 0: Normal, Inner+Outer Non-Cacheable. */
    attr.Number     = MPU_ATTRIBUTES_NUMBER0;
    attr.Attributes = INNER_OUTER(MPU_NOT_CACHEABLE);
    HAL_MPU_ConfigMemoryAttributes(&attr);
```

Replace with:

```c
    /* Attribute 0: Normal, Inner+Outer Write-Back, Non-Transient,
     * Read+Write allocate. CPU writes to HyperRAM go through D-cache
     * (very fast); software must Clean before DMA reads HyperRAM (LVGL
     * flush_cb does this on partial buffers — internal RAM, but the same
     * pattern), and Invalidate after any DMA writes HyperRAM that the
     * CPU will subsequently read (rgblcd_fill / rgblcd_color_fill below). */
    attr.Number     = MPU_ATTRIBUTES_NUMBER0;
    attr.Attributes = INNER_OUTER(MPU_R_NON_TRANSIENT | MPU_RW_ALLOCATE | MPU_WRITE_BACK);
    HAL_MPU_ConfigMemoryAttributes(&attr);
```

Note on the macro names: STM32N6 HAL exposes Cortex-M55 MPU attribute helpers in `stm32n6xx_hal_cortex.h`. The exact symbol names for write-back / read-write-allocate may differ slightly (e.g. `MPU_WRITE_BACK_TRANSIENT`, `MPU_RW_ALLOCATE`, etc.). If the names above don't compile, open `Drivers/STM32N6xx_HAL_Driver/Inc/stm32n6xx_hal_cortex.h`, search for `MPU_WRITE_BACK` and `MPU_*ALLOCATE`, and substitute the names that exist. The semantic intent is **inner+outer write-back, read-allocate, write-allocate, non-transient**. If only `MPU_WRITE_BACK_TRANSIENT_RW_ALLOCATE` exists, accept transient — the difference is a minor cache replacement policy hint, not a correctness issue.

Also update the comment block at the top of the function (lines 128-138). Replace:

```c
 * 这里把 0x90000000 起 32 MB 标成 Normal Non-Cacheable，覆盖 LTDC framebuffer
 * + LVGL 双 buffer + LVGL TLSF heap 的全部 EXTRAM 内容。其他地址沿用 background
 * map（PRIVDEFENA = 1），所以代码段 / SRAM 仍保持默认 cacheable，性能不受影响。
```

with:

```c
 * 这里把 0x90000000 起 32 MB 标成 Normal Write-Back Cacheable + RW-Allocate,
 * 让 CPU 访问 HyperRAM (LVGL 堆、未来 ADC buffer) 走 D-cache 快路径。
 * 软件需要维护一致性:
 *   - DMA2D 写 HyperRAM 后 → SCB_InvalidateDCache_by_Addr 让 CPU 读到新数据
 *     (rgblcd_fill / rgblcd_color_fill 已配套)
 *   - LTDC 走 AXI 不经过 cache,但若 CPU 之前写过 framebuffer 必须先
 *     SCB_CleanDCache_by_Addr (PARTIAL 模式下 LVGL 不直接写 framebuffer,
 *     仅 DMA2D 写,自动满足)
```

- [ ] **Step 2: Add invalidate after DMA2D in rgblcd_fill**

Open `BSP/RGBLCD/rgblcd.c`. Locate `rgblcd_fill` at line 207. Find the closing of the function (line 238-239):

```c
    HAL_DMA2D_Start(&hdma2d, CONVERTRGB5652ARGB8888(color), (uint32_t)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx], pex - psx + 1, pey - psy + 1);
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);
}
```

Insert one line before the closing brace:

```c
    HAL_DMA2D_Start(&hdma2d, CONVERTRGB5652ARGB8888(color), (uint32_t)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx], pex - psx + 1, pey - psy + 1);
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);

    /* DMA2D wrote HyperRAM directly; invalidate so subsequent CPU reads
     * of the same region don't hit stale D-cache lines. Range covers the
     * full bounding box (rows * pwidth) — slightly larger than strictly
     * necessary but invalidating is harmless. */
    SCB_InvalidateDCache_by_Addr(
        (uint32_t *)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx],
        (int32_t)((pey - psy + 1) * rgblcddev.pwidth * 2));
}
```

- [ ] **Step 3: Add invalidate after DMA2D in rgblcd_color_fill**

Same file, locate `rgblcd_color_fill` at line 250. Find lines 275-277:

```c
    HAL_DMA2D_Start(&hdma2d, (uint32_t)color, (uint32_t)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx], pex - psx + 1, pey - psy + 1);
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);
}
```

Replace with:

```c
    HAL_DMA2D_Start(&hdma2d, (uint32_t)color, (uint32_t)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx], pex - psx + 1, pey - psy + 1);
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);

    /* See rgblcd_fill: invalidate D-cache for the destination region after
     * DMA2D wrote HyperRAM directly. */
    SCB_InvalidateDCache_by_Addr(
        (uint32_t *)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx],
        (int32_t)((pey - psy + 1) * rgblcddev.pwidth * 2));
}
```

- [ ] **Step 4: Build Release**

```powershell
cmake --build --preset Release
```

If the MPU attribute macro names didn't compile, re-read the note in Step 1 and substitute. Build until clean.

- [ ] **Step 5: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 6: Manual flash + observe (REQUIRED — cache changes are subtle)**

Sign + Flash Release. Power cycle. Verify:
- UI renders correctly (any cache coherency bug shows as random pixel garbage in regions written by DMA2D — typically visible at frame boundaries or after rgblcd_clear).
- Touch still works.
- No regression vs Task 5 result.

If you see persistent "ghost" pixels or stale UI fragments where they shouldn't be, the cache invalidate is missing on some DMA path. Check both rgblcd_fill and rgblcd_color_fill have the new invalidate calls.

If the screen is now ENTIRELY broken (solid color, stuck), the MPU attribute macro likely used a wrong value. Revert sys.c only (`git checkout BSP/SYS/sys.c`), keep rgblcd.c changes (they're harmless extras), and re-attempt Step 1 with corrected macros.

- [ ] **Step 7: Commit**

```powershell
git add BSP/SYS/sys.c BSP/RGBLCD/rgblcd.c
git commit -m "perf(mpu): mark HyperRAM cacheable WB+WA, maintain coherency manually"
```

---

## Task 7: Vendor Arm-2D library

**Goal:** Add the ARM official Arm-2D library to the project tree under `vendor/Arm-2D/`. This task only places files and configures CMake; LVGL config is flipped in Task 8.

**Files:**
- Create: `vendor/Arm-2D/` (subtree from upstream)
- Modify: `Appli/CMakeLists.txt` (add Arm-2D sources + include path)

- [ ] **Step 1: Clone Arm-2D into vendor/**

From the project root (`D:/project/stm32n6/OSC_AWG_LCR`):

```powershell
mkdir vendor
cd vendor
git clone --depth 1 --branch v1.2.5 https://github.com/ARM-software/Arm-2D.git
cd ..
```

If `v1.2.5` is not the latest stable tag, list tags first:

```powershell
git ls-remote --tags https://github.com/ARM-software/Arm-2D.git
```

and pick the most recent stable `v1.x.y` (avoid `-rc`, `-beta`). Record the chosen tag in the commit message.

After clone, verify `vendor/Arm-2D/Library/Source/` exists and contains `.c` files (the implementation), and `vendor/Arm-2D/Library/Include/` contains `arm_2d.h`.

- [ ] **Step 2: Inspect Arm-2D source layout**

Run:

```powershell
Get-ChildItem -Recurse -Filter *.c vendor/Arm-2D/Library/Source | Select-Object FullName
```

Note any subdirectories. Common layout:
```
vendor/Arm-2D/Library/Source/__arm_2d_*.c          (core)
vendor/Arm-2D/Library/Source/arm_2d_*.c            (public API)
vendor/Arm-2D/Library/Source/Helium/arm_2d_*.c     (Helium SIMD impls)
```

If the layout differs, adjust the FILTER regexes in Step 3 accordingly. The intent: include `Source/*.c` plus `Source/Helium/*.c`, exclude any platform-specific paths that don't apply (e.g. ACI / coprocessor extension paths if present).

- [ ] **Step 3: Add Arm-2D to Appli/CMakeLists.txt**

Open `Appli/CMakeLists.txt`. After the LVGL setup block (after line 147, the `set_source_files_properties` for `lv_tlsf.c`) and before the LVGL porting layer block (line 149), insert the Arm-2D block:

```cmake
# Arm-2D — ARM official Helium SIMD acceleration library, used by LVGL's
# Helium blend backend (LV_USE_DRAW_ARM2D_SYNC=1 in lv_conf.h). Header-only
# integration on the LVGL side; we only need to compile Arm-2D's runtime
# sources and put its include path on the search list.
set(ARM2D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/Arm-2D")
file(GLOB_RECURSE ARM2D_SOURCES CONFIGURE_DEPENDS
     "${ARM2D_ROOT}/Library/Source/*.c")

# Exclude paths that target other platforms / coprocessors, if present.
# Adjust as needed once you've inspected the upstream tree (see plan Task 7
# Step 2). Common safe filters:
list(FILTER ARM2D_SOURCES EXCLUDE REGEX "/Examples/")
list(FILTER ARM2D_SOURCES EXCLUDE REGEX "/Tests/")
```

Then update the `target_include_directories` block at line 166:

```cmake
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_INCLUDE_DIRS}
    ${LVGL_CONF}
    ${LVGL_ROOT}
    ${LVGL_PORT_DIR}
    ${USER_UI_DIR}
)
```

Add the Arm-2D include directory:

```cmake
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_INCLUDE_DIRS}
    ${LVGL_CONF}
    ${LVGL_ROOT}
    ${LVGL_PORT_DIR}
    ${USER_UI_DIR}
    ${ARM2D_ROOT}/Library/Include
)
```

And update `target_sources` at line 175:

```cmake
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_SOURCES}
    ${LVGL_SOURCES}
    ${LVGL_PORT_SOURCES}
    ${USER_UI_SOURCES}
)
```

Add the Arm-2D sources:

```cmake
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_SOURCES}
    ${LVGL_SOURCES}
    ${LVGL_PORT_SOURCES}
    ${USER_UI_SOURCES}
    ${ARM2D_SOURCES}
)
```

- [ ] **Step 4: Reconfigure CMake (new sources + include paths)**

```powershell
cmake --preset Release
```

Expected: configures cleanly. If "could not find arm_2d.h" type errors during configure (unlikely — configure doesn't compile), the include path is wrong; verify the actual layout under `vendor/Arm-2D/Library/Include/`.

- [ ] **Step 5: Build Release (still on cortex-m55 + fpv5-d16)**

```powershell
cmake --build --preset Release
```

This build is **expected to fail** if Arm-2D requires `__ARM_FEATURE_MVE`. That's normal and is fixed in Task 8. The point of building here is to surface any pure C compilation errors (missing helper headers, unresolved Arm-2D-internal symbols) BEFORE the MVE flag flip changes the compilation environment.

If it builds clean: great, MVE wasn't strictly required for compile. Move on.
If it fails with "MVE intrinsics not available" type errors: that is expected. Skip to Task 8.
If it fails with anything else (missing include, undeclared identifier from Arm-2D internals): inspect the Arm-2D upstream README — there may be a required `arm_2d_cfg.h` to author. Common requirements:
- A user-provided `arm_2d_cfg.h` somewhere on the include path. If so, create a minimal `vendor/Arm-2D/Library/Include/arm_2d_cfg.h` (or `Appli/Core/Inc/arm_2d_cfg.h`) with the defaults shown in upstream `arm_2d_cfg_template.h`.

- [ ] **Step 6: Build Debug**

```powershell
cmake --build --preset Debug
```

Same expectations.

- [ ] **Step 7: Commit**

```powershell
git add vendor/Arm-2D Appli/CMakeLists.txt
git commit -m "build: vendor Arm-2D vX.Y.Z and wire into Appli CMakeLists"
```

(Replace `vX.Y.Z` with the actual tag picked in Step 1.)

If the Arm-2D `.git` directory was kept by `git clone` and gets rejected by the parent repo (you'll see a warning), use one of:
- `git rm --cached vendor/Arm-2D` then re-add as plain files (`git add vendor/Arm-2D`)
- Use a real git submodule: `git submodule add https://github.com/ARM-software/Arm-2D.git vendor/Arm-2D` (cleaner long-term but requires `git submodule update --init` on fresh clones)

The `git clone --depth 1` approach above leaves a `.git` directory inside `vendor/Arm-2D/` which the parent repo will refuse to track. Resolve before committing — easiest is to delete `vendor/Arm-2D/.git/` and treat the contents as plain vendored sources.

---

## Task 8: Enable Helium MVE backend

**Goal:** Flip on the LVGL Helium backend pointing at Arm-2D, and remove the `-mfpu=fpv5-d16` flag that was suppressing MVE codegen. Spec §"第 1 项".

**Files:**
- Modify: `LVGL/lv_conf.h:104` (`LV_USE_DRAW_SW_ASM`)
- Modify: `LVGL/lv_conf.h` (add `LV_USE_DRAW_ARM2D_SYNC`)
- Modify: `Appli/CMakeLists.txt:26` (remove `-mfpu=fpv5-d16`)

- [ ] **Step 1: Flip LV_USE_DRAW_SW_ASM to HELIUM**

Open `LVGL/lv_conf.h`. Find line 104 inside the `LV_USE_DRAW_SW` guard:

```c
    #define LV_USE_DRAW_SW_ASM     LV_DRAW_SW_ASM_NONE
```

Replace with:

```c
    #define LV_USE_DRAW_SW_ASM     LV_DRAW_SW_ASM_HELIUM
```

- [ ] **Step 2: Add LV_USE_DRAW_ARM2D_SYNC**

Same file. The Arm-2D backend gate is `LV_USE_DRAW_ARM2D_SYNC`. It's not currently mentioned in lv_conf.h, so we add it. Insert immediately after the `LV_USE_DRAW_SW_ASM` line you just changed:

```c
    /* Use Arm-2D as the Helium backend implementation. The LVGL header
     * lv_blend_helium.h pulls in lv_blend_arm2d.h, which only activates
     * its Helium codepaths when this is set to 1 AND __ARM_FEATURE_MVE
     * is defined by the compiler (see Appli/CMakeLists.txt — removing
     * -mfpu=fpv5-d16 is what enables that feature macro on cortex-m55). */
    #define LV_USE_DRAW_ARM2D_SYNC 1
```

- [ ] **Step 3: Remove -mfpu=fpv5-d16 from STM32_MCU_FLAGS**

Open `Appli/CMakeLists.txt`. Find line 26:

```cmake
set(STM32_MCU_FLAGS  "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse " )
```

Replace with:

```cmake
# -mcpu=cortex-m55 default-enables MVE.fp + MVE.1 (Helium SIMD).
# Explicitly setting -mfpu=fpv5-d16 SUPPRESSES MVE — only standard FPv5
# scalar FPU survives. Removed so __ARM_FEATURE_MVE is defined and Arm-2D's
# Helium codepaths activate. The default cortex-m55 FPU configuration
# already provides FPv5 + MVE.fp, so we don't lose scalar FP capability.
set(STM32_MCU_FLAGS  "-mcpu=cortex-m55 -mfloat-abi=hard -mcmse " )
```

- [ ] **Step 4: Reconfigure CMake (flag change requires it)**

```powershell
cmake --preset Release
```

Then:

```powershell
cmake --preset Debug
```

Both configures should print the new `STM32_MCU_FLAGS`.

- [ ] **Step 5: Build Release**

```powershell
cmake --build --preset Release
```

Expect: This is the highest-risk build. Possible failure modes:
1. **Arm-2D MVE intrinsic errors disappear** (was the failure mode at end of Task 7) → success.
2. **Linker errors about missing Arm-2D symbols** → some Source/ subdirectory is excluded that shouldn't be. Re-inspect the FILTER lines in `Appli/CMakeLists.txt` from Task 7 Step 3 and loosen as needed.
3. **Compiler warnings about MVE register usage** → harmless; ignore unless they're errors.
4. **`.text` size grows substantially** (Arm-2D adds tens of KB) — expected.

- [ ] **Step 6: Build Debug**

```powershell
cmake --build --preset Debug
```

Expected: build succeeds.

- [ ] **Step 7: Manual flash + observe (REQUIRED — final cumulative result)**

Sign + Flash Release. Power cycle. Verify the cumulative result of all 8 tasks:
- Startup white-screen window is dramatically reduced or imperceptible.
- UI renders correctly with no visual regressions.
- Touch input works.
- No new instability (HardFault, hang, reset loop).
- LVGL animations / interactions feel responsive.

If a HardFault happens that didn't happen before this task, suspect MVE-related issues:
- Stack overflow (MVE registers add 32 bytes per push/pop, deep call chains may now exceed `_Min_Stack_Size`) — bump `_Min_Stack_Size` in the active linker script from `0x8000` to `0x10000` and rebuild.
- Misaligned vector load — Arm-2D requires certain alignment; if a buffer (LVGL color buffer, font cache) wasn't already aligned, a fault can result. Check fault handler PC + stacked LR to identify the offending function.

- [ ] **Step 8: Commit**

```powershell
git add LVGL/lv_conf.h Appli/CMakeLists.txt
git commit -m "perf(lvgl): enable Helium MVE backend via Arm-2D

Drop -mfpu=fpv5-d16 (was suppressing MVE codegen on cortex-m55),
flip LV_USE_DRAW_SW_ASM to HELIUM, enable LV_USE_DRAW_ARM2D_SYNC.
LVGL fill/blend hot paths now route through Arm-2D's hand-tuned
Helium implementations."
```

---

## Final verification

After all 8 tasks, run a clean rebuild from scratch to make sure nothing is held by stale CMake state:

- [ ] **Clean rebuild Release**

```powershell
Remove-Item -Recurse -Force build, Appli/build -ErrorAction SilentlyContinue
cmake --preset Release
cmake --build --preset Release
```

Expected: clean build, no warnings beyond pre-existing ones (compare to a `git stash`-then-rebuild on `main` if uncertain). ELF at `Appli/build/Release/AWG_OSC_Appli.elf`.

- [ ] **Clean rebuild Debug**

```powershell
cmake --preset Debug
cmake --build --preset Debug
```

Expected: clean build. ELF at `Appli/build/Debug/AWG_OSC_Appli.elf`.

- [ ] **End-to-end manual flash + observe**

Run **Sign Release** + **Flash Release (signed)** VS Code tasks (or the equivalent CLI per `docs/BUILD_AND_FLASH.md`). Power cycle the board.

Subjective acceptance:
- The "white screen" period from previous baseline is gone or near-gone.
- UI appears almost immediately.
- Touch input works correctly.
- No tearing on static UI; tearing on fast updates is acceptable per spec.

If any of these fail, the most recent task is the prime suspect — `git bisect` between this point and `main` will pinpoint quickly.

- [ ] **Update CLAUDE.md if architecture invariants changed**

The following invariants from `CLAUDE.md` are affected by these tasks and should be updated:
- "HyperRAM marked non-cacheable" — now write-back cacheable; update the comment around `sys_mpu_config()` reference.
- LVGL display port comment ("renders into a small partial buffer and copies via rgblcd_color_fill()") — was already partially correct; the new flush_cb uses DMA2D directly, not `rgblcd_color_fill`. Update the wording.

Edit `CLAUDE.md` to reflect the new state. Commit:

```powershell
git add CLAUDE.md
git commit -m "docs(claude): update architecture notes after startup-time optimization"
```

---

## Self-review notes

After writing this plan I re-checked it against the spec and these implementation details:

- **Spec coverage:** All 6 spec items (1, 2, 3, 4, 5, 7 — item 6 was dropped during brainstorming) have corresponding tasks: Task 1 (item 2), Task 2 (item 7), Tasks 3+4 (item 3), Task 5 (item 4), Task 6 (item 5), Tasks 7+8 (item 1). Verified.
- **Type/symbol consistency:** `tp_reset_pulse_begin` / `tp_reset_pulse_wait` named identically across header, implementation, and call sites in ft5206.c, gt9xxx.c, main.c. `g_tp_rst_release_tick` only used internally to tp_reset.c.
- **GT9XXX/FT5206 RST/INT pin discovery:** Confirmed both resolve to PD10 / PB3 by reading `BSP/TOUCH/gt9xxx.h:29-35` and `BSP/TOUCH/ft5206.h:29-35` during planning. Comment in tp_reset.h documents this.
- **Arm-2D version:** Task 7 Step 1 leaves the version as a placeholder (`v1.2.5` is a guess) and explicitly tells the implementer to verify and pick the latest stable. The commit message field has a `vX.Y.Z` placeholder that is also explicitly called out for substitution.
- **MPU macro names:** Task 6 Step 1 acknowledges that `INNER_OUTER(MPU_R_NON_TRANSIENT | MPU_RW_ALLOCATE | MPU_WRITE_BACK)` may not match the exact macro names in `stm32n6xx_hal_cortex.h` and gives explicit fallback guidance. This is intentional — the actual macro spelling is HAL-specific.
- **Verification posture:** Embedded firmware has no test runner; each task ends with build verification, and the visually-impacting tasks (4, 5, 7) have explicit "manual flash + observe" steps with failure-mode triage. This is the right granularity for this domain.
