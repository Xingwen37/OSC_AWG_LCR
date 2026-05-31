# LVGL 卡顿修复实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 实施 `docs/superpowers/specs/2026-06-01-lvgl-perf-fixes-design.md` 里的 6 项 LVGL 卡顿修复,从最小改动到最大改动逐项 commit。

**Architecture:** 6 项独立 fix,按"小改先行 / 风险递增"排序:#4(删一行)→ #6(改注释)→ #3(改 lv_conf)→ #5(cursor 重定位)→ #1(DMA2D 异步)→ #2(LVGL 堆搬家)。每项独立 commit,出问题方便单点回滚。

**Tech Stack:** STM32N647 Cortex-M55、CubeCLT 1.21.0、CMake/Ninja、LVGL v9.0、Arm-2D v1.2.6、bare-metal、TrustZone secure side。

**前置情况:**
- 这是裸机固件项目,**没有自动化测试框架**——"TDD"在这里退化为"build 必须双 preset 都过 + 设备上手动验证"。
- 主验证手段:`cmake --build --preset Debug` + `cmake --build --preset Release` 必须无错;Debug build 通过 SWD load-to-RAM 上板冒烟。
- 每个 task 末尾都有构建 + 手动验证步骤,绝大多数情况下可以在不上板的情况下验证 build,只有 Task 5/6 强烈建议上板再 commit。

---

## Task 1: 删除 main.c 主循环里重复的 `ui_kernel_tick()`(对应设计 #4)

**Files:**
- Modify: `Appli/Core/Src/main.c:236-253`

- [ ] **Step 1: 读取当前 main loop 上下文确认未漂移**

Run: `Read Appli/Core/Src/main.c offset=236 limit=20`
Expected: 看到 `lv_timer_handler_run_in_period(5);` 与下一行 `ui_kernel_tick();`,以及包围的注释。

- [ ] **Step 2: 删一行,补一行说明**

把 main.c 里 main loop 这一段:

```c
  while (1)
  {
    /* Service LVGL with a 5 ms period floor. lv_timer_handler_run_in_period
     * returns the time-to-next-timer; if no timer is due it returns quickly
     * without rerunning render / indev / kernel-tick logic. Replacing the
     * raw lv_timer_handler() (which had no throttle) was the key fix for
     * touch-response latency — the bare-call variant pinned the CPU at
     * 100% spinning through indev reads and dirty-rect checks, so user
     * input dispatch sat behind a queue of redundant work each cycle. */
    lv_timer_handler_run_in_period(5);
    ui_kernel_tick();
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
```

替换为:

```c
  while (1)
  {
    /* Service LVGL with a 5 ms period floor. lv_timer_handler_run_in_period
     * returns the time-to-next-timer; if no timer is due it returns quickly
     * without rerunning render / indev / kernel-tick logic. Replacing the
     * raw lv_timer_handler() (which had no throttle) was the key fix for
     * touch-response latency — the bare-call variant pinned the CPU at
     * 100% spinning through indev reads and dirty-rect checks, so user
     * input dispatch sat behind a queue of redundant work each cycle.
     *
     * ui_kernel_tick is dispatched as a 5 ms LVGL timer (see lv_timer_create
     * above), so don't double-invoke from this loop. */
    lv_timer_handler_run_in_period(5);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
```

(改动:删 `ui_kernel_tick();` 一行 + 注释末尾追加一段说明)

- [ ] **Step 3: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```
Expected: 两条都成功,没有警告变化。

- [ ] **Step 4: Commit**

```bash
git add Appli/Core/Src/main.c
git commit -m "perf(ui): drop double-invoked ui_kernel_tick from main loop

ui_kernel_tick is already dispatched as a 5 ms LVGL timer (registered
in main() at lv_timer_create call). The bare invocation in the main
loop ran ui_kernel_tick on every iteration, completely bypassing the
5 ms throttle and forcing osc_wave_source_tick (2x8KB memcpy +
version commit) on every loop turn."
```

---

## Task 2: MPU region 0 注释订正(对应设计 #6)

**Files:**
- Modify: `BSP/SYS/sys.c:158`

- [ ] **Step 1: 读取当前注释定位**

Run: `Read BSP/SYS/sys.c offset=155 limit=15`
Expected: 看到 `Region 0: HyperRAM 32 MB @ 0x90000000.` 注释。

- [ ] **Step 2: 替换注释**

把 `BSP/SYS/sys.c` 里的:

```c
    /* Region 0: HyperRAM 32 MB @ 0x90000000. */
```

替换为:

```c
    /* Region 0: HyperRAM 16 MiB @ 0x90000000 (链接脚本 EXTRAM LENGTH 同步).
     * 板上物理 32 MiB,但 EXTRAM 只用前 16 MiB,后 16 MiB 落 M55 默认 attr.
     * 后期扩段时同步更新 LimitAddress 与 ld 文件 LENGTH. */
```

代码不动(`region.LimitAddress = 0x90FFFFFF` 保持)。

- [ ] **Step 3: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```
Expected: 两条都成功。注释修改不应改变任何二进制。

- [ ] **Step 4: Commit**

```bash
git add BSP/SYS/sys.c
git commit -m "docs(mpu): correct HyperRAM region size comment

The MPU region covers 16 MiB and the linker EXTRAM section is also
16 MiB; the previous '32 MB' comment was misleading. Board has
32 MiB physical HyperRAM but only the first 16 MiB is mapped."
```

---

## Task 3: 关闭 LVGL 重 assert(对应设计 #3)

**Files:**
- Modify: `LVGL/lv_conf.h:134-138`

- [ ] **Step 1: 改两行 #define**

把 `LVGL/lv_conf.h` 里的:

```c
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 1
#define LV_USE_ASSERT_OBJ           1
```

替换为:

```c
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
/* MEM_INTEGRITY 在每次 malloc/free 都跑 lv_tlsf_check 走整个空闲链;
 * ASSERT_OBJ 在几乎每个公共 LVGL API 入口验证对象,走父链.
 * 两者 O(N) 遍历,LVGL 一帧操作上千次堆访问 → Debug 编译大杀手.
 * 关掉,排查疑似堆/对象损坏 bug 时再临时打开. */
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0
```

- [ ] **Step 2: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```
Expected: 两条都成功。关 assert 应让 `.text` 段变小(LVGL 几十处 assert 调用被预处理掉)——可对比 `Appli/build/Debug/AWG_OSC_Appli.map` 的 `.text` 大小,改前改后应有可见缩减(几 KB 量级)。这一步只是 sanity check,不强制。

- [ ] **Step 3: Commit**

```bash
git add LVGL/lv_conf.h
git commit -m "perf(lvgl): disable LV_USE_ASSERT_OBJ and ASSERT_MEM_INTEGRITY

These two asserts run O(N) traversals on virtually every public LVGL
API call (ASSERT_OBJ walks the parent chain) and on every malloc/free
(ASSERT_MEM_INTEGRITY walks the TLSF free list). With LVGL's heap on
non-cacheable HyperRAM and ~thousands of heap operations per frame,
these dominated Debug runtime. NULL and MALLOC asserts kept — they
are O(1) and catch the most common bugs."
```

---

## Task 4: cursor PRESSING 回调 `lv_obj_align` → `lv_obj_set_pos`(对应设计 #5)

**Files:**
- Modify: `User_UI/presenters/presenter_osc_wave_display.c:139-160`

- [ ] **Step 1: 读取当前 PRESSING 回调定位**

Run: `Read User_UI/presenters/presenter_osc_wave_display.c offset=119 limit=45`
Expected: 看到 `osc_cursor_line_pressing_cb` 函数,内部有 4 个 `lv_obj_align` 调用(X 轴 line + label,Y 轴 line + label)。

- [ ] **Step 2: 替换回调里的 align 调用为 set_pos**

把 `osc_cursor_line_pressing_cb` 函数里的 X/Y 两个分支替换。原代码:

```c
    if (axis == OSC_AXIS_X) {
        int px = LV_CLAMP(0, rel_x, OSC_WAVE_AREA_W);
        lv_obj_align(osc_cursor_label[cursor_index][OSC_AXIS_X], LV_ALIGN_OUT_LEFT_MID, px - 20, 0);
        lv_obj_align(osc_cursor_line[cursor_index][OSC_AXIS_X],  LV_ALIGN_OUT_LEFT_MID, px,      0);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float t = ui_geom_px_to_time(px, osc_data_get_time_scale(), osc_data_get_time_offset());
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AX : OSC_CURSOR_DATA_BX, t);
    } else {
        /* Y 轴沿用旧 slider 的 0=底、H=顶坐标系给 ui_geom_px_to_voltage，
         * 与改造前物理量计算 1:1 一致。 */
        int rel_y_clamped = LV_CLAMP(0, rel_y, OSC_WAVE_AREA_H);
        int slider_equivalent = OSC_WAVE_AREA_H - rel_y_clamped;
        lv_obj_align(osc_cursor_label[cursor_index][OSC_AXIS_Y], LV_ALIGN_OUT_TOP_MID, OSC_WAVE_AREA_W - 20, OSC_WAVE_AREA_H - slider_equivalent - 20);
        lv_obj_align(osc_cursor_line[cursor_index][OSC_AXIS_Y],  LV_ALIGN_OUT_TOP_MID, 0,                   OSC_WAVE_AREA_H - slider_equivalent);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float v = ui_geom_px_to_voltage(slider_equivalent, osc_data_get_voltage_scale(ch), osc_data_get_voltage_offset(ch));
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AY : OSC_CURSOR_DATA_BY, v);
    }
```

替换为:

```c
    /* set_pos 直写坐标,跳过 lv_obj_align 的父容器 layout 重算.
     * 几何换算:
     *   LV_ALIGN_OUT_LEFT_MID(x_ofs, y_ofs)
     *     → obj 右边贴父左边、垂直居中、再加偏移
     *     → set_pos(x_ofs - obj_w, (parent_h - obj_h)/2 + y_ofs)
     *   LV_ALIGN_OUT_TOP_MID(x_ofs, y_ofs)
     *     → obj 下边贴父上边、水平居中、再加偏移
     *     → set_pos((parent_w - obj_w)/2 + x_ofs, y_ofs - obj_h)
     * obj_w/h 在创建期定型(line set_points 已固定,label 受文本/字体)
     * 但每帧 get_width/height 仅读取缓存的 ext_draw_size,不走 layout. */
    if (axis == OSC_AXIS_X) {
        int px = LV_CLAMP(0, rel_x, OSC_WAVE_AREA_W);

        lv_obj_t *line  = osc_cursor_line[cursor_index][OSC_AXIS_X];
        lv_obj_t *label = osc_cursor_label[cursor_index][OSC_AXIS_X];
        int line_w  = lv_obj_get_width(line);
        int line_h  = lv_obj_get_height(line);
        int label_w = lv_obj_get_width(label);
        int label_h = lv_obj_get_height(label);

        /* line: align(LV_ALIGN_OUT_LEFT_MID, px, 0) */
        lv_obj_set_pos(line,
                       px - line_w,
                       (OSC_WAVE_AREA_H - line_h) / 2);
        /* label: align(LV_ALIGN_OUT_LEFT_MID, px - 20, 0) */
        lv_obj_set_pos(label,
                       (px - 20) - label_w,
                       (OSC_WAVE_AREA_H - label_h) / 2);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float t = ui_geom_px_to_time(px, osc_data_get_time_scale(), osc_data_get_time_offset());
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AX : OSC_CURSOR_DATA_BX, t);
    } else {
        /* Y 轴沿用旧 slider 的 0=底、H=顶坐标系给 ui_geom_px_to_voltage，
         * 与改造前物理量计算 1:1 一致。 */
        int rel_y_clamped = LV_CLAMP(0, rel_y, OSC_WAVE_AREA_H);
        int slider_equivalent = OSC_WAVE_AREA_H - rel_y_clamped;

        lv_obj_t *line  = osc_cursor_line[cursor_index][OSC_AXIS_Y];
        lv_obj_t *label = osc_cursor_label[cursor_index][OSC_AXIS_Y];
        int line_w  = lv_obj_get_width(line);
        int line_h  = lv_obj_get_height(line);
        int label_w = lv_obj_get_width(label);
        int label_h = lv_obj_get_height(label);

        /* line: align(LV_ALIGN_OUT_TOP_MID, 0, OSC_WAVE_AREA_H - slider_equivalent) */
        lv_obj_set_pos(line,
                       (OSC_WAVE_AREA_W - line_w) / 2,
                       (OSC_WAVE_AREA_H - slider_equivalent) - line_h);
        /* label: align(LV_ALIGN_OUT_TOP_MID, OSC_WAVE_AREA_W - 20, OSC_WAVE_AREA_H - slider_equivalent - 20) */
        lv_obj_set_pos(label,
                       (OSC_WAVE_AREA_W - label_w) / 2 + (OSC_WAVE_AREA_W - 20),
                       (OSC_WAVE_AREA_H - slider_equivalent - 20) - label_h);

        ui_channel_t ch = osc_data_get_selected_channel();
        if (ch >= UI_CH_COUNT) return;
        float v = ui_geom_px_to_voltage(slider_equivalent, osc_data_get_voltage_scale(ch), osc_data_get_voltage_offset(ch));
        osc_data_set_cursor_value(ch, cursor_index == OSC_CURSOR_A ? OSC_CURSOR_DATA_AY : OSC_CURSOR_DATA_BY, v);
    }
```

- [ ] **Step 3: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```
Expected: 两条都成功。

- [ ] **Step 4: 上板冒烟测试 cursor**

Run:
```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
```
Expected:
- UI 正常显示。
- 拖动 4 条 cursor(AX/AY/BX/BY)各一遍,line 和 label 跟手运动。
- **关键回归点**:label 与 line 之间的相对位置应与改前一致(label 在 line 左侧/上方 20px)。如果发现 label 飞到屏外或贴住 line,说明 `lv_obj_get_width/height` 取到了非预期值——回到 Step 2 检查计算式。

如果偏差 ±2px 以内可接受;偏差大于 5px 或 label 位置错乱,**不要 commit**,先在断点里打印 `line_w/h` 和 `label_w/h` 的实际值,验证是否符合 `LV_ALIGN_OUT_LEFT_MID/TOP_MID` 的语义假设。

- [ ] **Step 5: Commit**

```bash
git add User_UI/presenters/presenter_osc_wave_display.c
git commit -m "perf(ui): replace lv_obj_align with set_pos in cursor PRESSING

lv_obj_align triggers a parent-layout recalc on every call; in the
PRESSING event handler this fires every indev tick (33 ms) while the
user holds a cursor, stacking layout work on top of the 30 Hz wave
redraw. Direct lv_obj_set_pos with manual alignment math skips the
layout pass."
```

---

## Task 5: DMA2D 异步化(对应设计 #1)

**Files:**
- Modify: `Appli/Core/Src/dma2d.c`(MspInit 加 NVIC enable)
- Modify: `Appli/Core/Src/stm32n6xx_it.c`(加 DMA2D_IRQHandler)
- Modify: `Appli/UserLVGLPort/lv_port_disp.c`(disp_flush 改非阻塞 + lv_port_disp_init 一次性 commit M2M + 注册 TC 回调)

- [ ] **Step 1: 读取 dma2d.c::HAL_DMA2D_MspInit 当前内容**

Run: `Read Appli/Core/Src/dma2d.c offset=62 limit=20`
Expected: 看到 `HAL_DMA2D_MspInit` 函数体,目前只有 `__HAL_RCC_DMA2D_CLK_ENABLE();`。

- [ ] **Step 2: 在 MspInit 里加 NVIC enable**

把 `Appli/Core/Src/dma2d.c` 里的 `HAL_DMA2D_MspInit`:

```c
void HAL_DMA2D_MspInit(DMA2D_HandleTypeDef* dma2dHandle)
{

  if(dma2dHandle->Instance==DMA2D)
  {
  /* USER CODE BEGIN DMA2D_MspInit 0 */

  /* USER CODE END DMA2D_MspInit 0 */
    /* DMA2D clock enable */
    __HAL_RCC_DMA2D_CLK_ENABLE();
  /* USER CODE BEGIN DMA2D_MspInit 1 */

  /* USER CODE END DMA2D_MspInit 1 */
  }
}
```

替换为(只改 USER CODE BEGIN DMA2D_MspInit 1 / USER CODE END DMA2D_MspInit 1 之间的内容,保持 CubeMX 兼容):

```c
void HAL_DMA2D_MspInit(DMA2D_HandleTypeDef* dma2dHandle)
{

  if(dma2dHandle->Instance==DMA2D)
  {
  /* USER CODE BEGIN DMA2D_MspInit 0 */

  /* USER CODE END DMA2D_MspInit 0 */
    /* DMA2D clock enable */
    __HAL_RCC_DMA2D_CLK_ENABLE();
  /* USER CODE BEGIN DMA2D_MspInit 1 */
    /* DMA2D 全局中断 —— 由 lv_port_disp.c 的 disp_flush 用 HAL_DMA2D_Start_IT
     * 启 transfer,完成后 TC 中断触发 dma2d_xfer_complete_cb 通知 LVGL.
     * 优先级 5: 不抢 SysTick(0)、TIM3(0,LVGL tick).
     * NVIC 优先级分组在 HAL_Init 里设为 NVIC_PRIORITYGROUP_4(全 preempt). */
    HAL_NVIC_SetPriority(DMA2D_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA2D_IRQn);
  /* USER CODE END DMA2D_MspInit 1 */
  }
}
```

- [ ] **Step 3: 在 stm32n6xx_it.c 加 DMA2D_IRQHandler**

Read: `Appli/Core/Src/stm32n6xx_it.c offset=210 limit=35`(确认现有 IRQ 处理顺序)。

需要新增 `DMA2D_IRQHandler` 转发到 HAL,放在 TIM3_IRQHandler 之后(符合现有顺序)。

在 `Appli/Core/Src/stm32n6xx_it.c` 里 TIM3_IRQHandler 函数之后(line 230 附近),`HAL_TIM_PeriodElapsedCallback` 函数之前的 `/* USER CODE BEGIN 1 */` 之内,新增:

```c
/**
 * @brief DMA2D 全局中断 —— TC 由 lv_port_disp.c 的 dma2d_xfer_complete_cb
 *        消费,调 lv_display_flush_ready 让 LVGL 推下一片 partial.
 *        DMA2D 还有 TE/AHBE 等错误中断,目前不处理,假设硬件健全.
 */
void DMA2D_IRQHandler(void)
{
    HAL_DMA2D_IRQHandler(&hdma2d);
}
```

注:`hdma2d` 是 `Appli/Core/Src/dma2d.c` 里定义的全局,`stm32n6xx_it.c` 里需要 `extern` 声明或 include `dma2d.h`。检查 `stm32n6xx_it.c` 顶部是否已经 `#include "dma2d.h"`,没有则加上(它在 main.h 里也可能间接 include)。

Run: `Grep -n true output_mode=content path=Appli/Core/Src/stm32n6xx_it.c pattern="^#include"`
Expected: 看到现有 include 列表。如果 `dma2d.h` 不在,在 `/* USER CODE BEGIN Includes */` / `/* USER CODE END Includes */` 之内加 `#include "dma2d.h"`。

- [ ] **Step 4: 改 lv_port_disp.c —— disp_flush 异步 + init 一次性**

完整替换 `Appli/UserLVGLPort/lv_port_disp.c` 内容:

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
 * the partial result into HyperRAM without involving the CPU.
 *
 * Async DMA2D: HAL_DMA2D_Start_IT kicks transfer non-blocking; TC IRQ fires
 * dma2d_xfer_complete_cb which calls lv_display_flush_ready. LVGL's PARTIAL
 * double-buffer ping-pong actually works now — CPU renders into the next
 * partial buffer while DMA2D moves the previous one to HyperRAM in the
 * background. Previously this was synchronous (HAL_DMA2D_PollForTransfer),
 * so double buffering achieved nothing.
 */

#include "lv_port_disp.h"
#include "main.h"          /* CMSIS core (SCB_CleanDCache_by_Addr) + HAL types */
#include "ltdc.h"
#include "dma2d.h"
#include "./RGBLCD/rgblcd.h" /* rgblcddev, g_ltdc_lcd_framebuf */
#include "lvgl.h"

/* 1/10-screen partial buffer, two for double-buffered ping-pong rendering.
 * Default linkage places these in .bss inside internal RAM (no .EXTRAM
 * attribute), which is exactly what we want for fast CPU access.
 * 32-byte alignment so SCB_CleanDCache_by_Addr operates on whole cache lines. */
#define LVGL_PARTIAL_HEIGHT  48u
#define LVGL_PARTIAL_PIXELS  (800u * LVGL_PARTIAL_HEIGHT)
#define LVGL_PARTIAL_BYTES   (LVGL_PARTIAL_PIXELS * sizeof(uint16_t))

static uint16_t partial_buf_a[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));
static uint16_t partial_buf_b[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));

/* 当前正在 flush 的 disp,TC 回调用它调 lv_display_flush_ready.
 * LVGL 一次只对一个 disp 走 flush_cb,且 LVGL 等 flush_ready 才发下一片,
 * 所以单变量足够,无需队列. */
static lv_display_t * s_active_disp;

static void dma2d_xfer_complete_cb(DMA2D_HandleTypeDef * h)
{
    (void)h;
    /* lv_display_flush_ready 内部仅 disp->flushing = 0 + flushing_last = 0,
     * 两个 store,IRQ 安全. */
    lv_display_flush_ready(s_active_disp);
}

static void disp_flush(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
    uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
    uint32_t fb_offset_pixels = (uint32_t)area->y1 * rgblcddev.pwidth + (uint32_t)area->x1;

    /* Partial buffer is in cacheable internal RAM; clean before DMA2D reads.
     * Range = w*h pixels of contiguous data in the partial buffer. */
    SCB_CleanDCache_by_Addr((uint32_t *)px_map, (int32_t)(w * h * sizeof(uint16_t)));

    s_active_disp = disp;

    /* OutputOffset 每帧不同,直接写 OOR 寄存器 —— HAL_DMA2D_Start_IT 不会
     * 重写 OOR. OOR 只用低 14 位 (LO),pwidth 最大 1280 远小于 2^14,直接
     * 赋值即可. */
    hdma2d.Instance->OOR     = rgblcddev.pwidth - w;
    hdma2d.Init.OutputOffset = rgblcddev.pwidth - w;  /* 同步 sw state */

    HAL_DMA2D_Start_IT(&hdma2d,
                       (uint32_t)px_map,
                       (uint32_t)&g_ltdc_lcd_framebuf[fb_offset_pixels],
                       w, h);
    /* 不再 PollForTransfer,不再调 lv_display_flush_ready —— 由 TC 中断回调处理 */
}

void lv_port_disp_init(void)
{
    /* rgblcd_init 之前在 main 里跑过,会通过 rgblcd_clear → rgblcd_fill 把
     * hdma2d.Init.Mode 改成 DMA2D_R2M 并自调 HAL_DMA2D_Init. LVGL 接管之后
     * 我们走 M2M,这里固化一次,后续每帧 disp_flush 只改 OutputOffset 不再
     * 走 HAL_DMA2D_Init —— 那条路径每帧重写整个外设,是修复前的瓶颈之一. */
    hdma2d.Init.Mode         = DMA2D_M2M;
    hdma2d.Init.ColorMode    = DMA2D_OUTPUT_RGB565;
    hdma2d.Init.OutputOffset = 0;             /* 每帧覆盖 */
    HAL_DMA2D_Init(&hdma2d);
    HAL_DMA2D_ConfigLayer(&hdma2d, 1);
    hdma2d.XferCpltCallback  = dma2d_xfer_complete_cb;

    /* Resolution comes from the panel detected by rgblcd_init(). The two
     * partial buffers are statically sized for an 800-pixel-wide panel;
     * a wider panel would need their stride bumped. */
    lv_display_t * disp = lv_display_create(rgblcddev.pwidth, rgblcddev.pheight);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, disp_flush);

    /* PARTIAL mode: LVGL hands flush_cb a small chunk at a time; for double
     * buffering it ping-pongs between A and B so CPU can render the next
     * chunk into A while DMA2D blits the previous from B. */
    lv_display_set_buffers(disp,
                           partial_buf_a,
                           partial_buf_b,
                           LVGL_PARTIAL_BYTES,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
}
```

- [ ] **Step 5: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```
Expected: 两条都成功。注意是否报 `dma2d_xfer_complete_cb is defined but not used`(说明 XferCpltCallback 没用上)——若有,先排查 lv_port_disp_init 是否漏了 `hdma2d.XferCpltCallback = ...` 这行。

- [ ] **Step 6: 上板冒烟 + 异步流水自检**

Run:
```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
```

Expected:
- UI 正常显示,所有 widget 都能看到。
- 拖动 cursor 比 Task 4 后还要更顺(异步 DMA2D + LVGL 真双缓冲生效)。
- 触摸响应无明显延迟。

**如果屏幕停在第一帧 / 完全黑屏 / 雪花**:说明 TC 中断没 fire(NVIC 没 enable / 优先级冲突 / IRQHandler 没接通)。挂调试器,在 `dma2d_xfer_complete_cb` 第一行下断点 → 是否进入?在 `disp_flush` 入口下断点 → 是否每帧都进?两个断点的命中次数应该 1:1。

如果只有 disp_flush 进、TC 没进 → 看 NVIC 寄存器 `NVIC->ISER[0..]` 中 DMA2D_IRQn 那一位(在 stm32n647xx.h 里查 IRQ 编号)是否为 1。

如果两边都进但屏幕错位 → 看 `hdma2d.Instance->OOR` 是否在 disp_flush 后是 `pwidth - w`。

- [ ] **Step 7: Commit**

```bash
git add Appli/Core/Src/dma2d.c Appli/Core/Src/stm32n6xx_it.c Appli/UserLVGLPort/lv_port_disp.c
git commit -m "perf(lvgl): make disp_flush async via DMA2D TC interrupt

Previously disp_flush called HAL_DMA2D_PollForTransfer (CPU spin up
to 50 ms) then lv_display_flush_ready, which made LVGL's PARTIAL
double-buffer ping-pong useless — CPU couldn't render buf B while
DMA2D moved buf A. Also re-ran HAL_DMA2D_Init every flush.

Now: HAL_DMA2D_Start_IT kicks transfer, returns immediately;
DMA2D_IRQHandler → HAL → XferCpltCallback → lv_display_flush_ready.
DMA2D Mode/ColorMode set once in lv_port_disp_init (after rgblcd_init
left it in R2M); per-flush only writes OOR register. NVIC priority 5
(below SysTick=0 and TIM3=0)."
```

---

## Task 6: LVGL 堆搬到内部 RAM 定长 256 KiB(对应设计 #2)

**Files:**
- Modify: `Appli/STM32N647XX_LRUN_RAMxspi1.ld`
- Modify: `Appli/STM32N647XX_ROMxspi2_RAMxspi1.ld`
- Modify: `BSP/SYS/lvgl_heap.c`(注释订正)
- Modify: `Appli/Core/Src/main.c`(加监测变量 + timer)

- [ ] **Step 1: 改 Debug 链接脚本** (`Appli/STM32N647XX_LRUN_RAMxspi1.ld`)

读取当前 `_user_heap_stack` 与 `.EXTRAM` 段:Run `Read Appli/STM32N647XX_LRUN_RAMxspi1.ld offset=250 limit=45`。

把这一段:

```ld
  /* User_heap_stack section, used to check that there is enough "RAM" Ram  type memory left */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  /* Remove information from the compiler libraries */
  /DISCARD/ :
  {
    libc.a:* ( * )
    libm.a:* ( * )
    libgcc.a:* ( * )
  }

  /* External RAM section */
  .EXTRAM (NOLOAD) :
  {
    . = ALIGN(8);
    _sextram = .;
    *(.EXTRAM)
    . = ALIGN(8);
    _eextram = .;

    /* LVGL heap — eats whatever is left in EXTRAM after the static
     * .EXTRAM contents (LTDC framebuffer + LVGL display buffers). The
     * CUSTOM allocator (BSP/SYS/lvgl_heap.c) reads these symbols at
     * lv_mem_init time and hands the range to lv_tlsf_create_with_pool.
     * Avoids the BUILTIN-mode requirement to declare LV_MEM_SIZE up
     * front and the static work_mem_int[] cap that came with it. */
    _lvgl_heap_start = .;
    . = ORIGIN(EXTRAM) + LENGTH(EXTRAM);
    _lvgl_heap_end = .;
  } >EXTRAM
```

替换为:

```ld
  /* User_heap_stack section, used to check that there is enough "RAM" Ram  type memory left */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  /* LVGL TLSF heap — fixed 256 KiB carved from internal RAM. Moved here
   * from the tail of .EXTRAM (HyperRAM) because HyperRAM is configured
   * Non-Cacheable for the LTDC framebuffer's sake; that left every LVGL
   * widget/style/dirty-list operation hitting XSPI HyperBus with no
   * D-cache benefit. Internal RAM access via D-cache is 10-25x faster.
   * Size chosen with ~2.5x margin over expected peak (~100 KB for current
   * widget tree); link will fail at build time if RAM is exhausted. */
  ._lvgl_heap (NOLOAD) : ALIGN(8)
  {
    _lvgl_heap_start = .;
    . = . + 256K;
    _lvgl_heap_end = .;
  } >RAM

  /* Remove information from the compiler libraries */
  /DISCARD/ :
  {
    libc.a:* ( * )
    libm.a:* ( * )
    libgcc.a:* ( * )
  }

  /* External RAM section */
  .EXTRAM (NOLOAD) :
  {
    . = ALIGN(8);
    _sextram = .;
    *(.EXTRAM)
    . = ALIGN(8);
    _eextram = .;
    /* _lvgl_heap_* moved to ._lvgl_heap section in RAM. EXTRAM tail is
     * unused for now — available for future signal-path data buffers. */
  } >EXTRAM
```

- [ ] **Step 2: 改 Release 链接脚本** (`Appli/STM32N647XX_ROMxspi2_RAMxspi1.ld`)

读取并做相同修改。Read: `Appli/STM32N647XX_ROMxspi2_RAMxspi1.ld offset=240 limit=50`。

预期看到结构和 Debug 几乎一样,只是 `_user_heap_stack` 和 `.EXTRAM` 在略微不同的行号。把同样的 `._lvgl_heap` 段插到 `_user_heap_stack` 之后、`/DISCARD/` 之前;`.EXTRAM` 段去掉 `_lvgl_heap_start/_end` 那段。

- [ ] **Step 3: 改 lvgl_heap.c 文件头注释**

读取:Run `Read BSP/SYS/lvgl_heap.c limit=15`。

把文件头注释里:

```c
/**
 * @file lvgl_heap.c
 * @brief LVGL CUSTOM stdlib backend — TLSF pool sized at link time.
 *
 * Activated by LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM in lv_conf.h. Replaces
 * the default lv_mem_core_builtin.c (which forces a fixed LV_MEM_SIZE static
 * array) and lets the LVGL heap fill whatever EXTRAM is left over after the
 * static .EXTRAM section (LTDC framebuffer + LVGL display buffers).
 *
 * The linker script exports _lvgl_heap_start / _lvgl_heap_end at the tail of
 * .EXTRAM. We feed that range to LVGL's own TLSF allocator so we still get
 * proper free/realloc/coalesce — same behavior as builtin, just with the pool
 * sized by the linker rather than baked into a #define.
 */
```

替换为:

```c
/**
 * @file lvgl_heap.c
 * @brief LVGL CUSTOM stdlib backend — TLSF pool sized at link time.
 *
 * Activated by LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM in lv_conf.h. Replaces
 * the default lv_mem_core_builtin.c (which forces a fixed LV_MEM_SIZE static
 * array) and lets the LVGL heap live in a dedicated linker section.
 *
 * The linker script exports _lvgl_heap_start / _lvgl_heap_end pointing at a
 * 256 KiB ._lvgl_heap section in internal RAM (was .EXTRAM tail; moved
 * because HyperRAM is Non-Cacheable for the LTDC framebuffer's sake, and
 * having LVGL's heap there meant every widget/style/dirty-list access hit
 * XSPI HyperBus with no D-cache benefit). Feeding that range to LVGL's own
 * TLSF allocator gives proper free/realloc/coalesce — same behavior as
 * builtin, just with the pool sized by the linker rather than baked into
 * a #define. The 256 KiB cap traps overflow at link time rather than at
 * runtime.
 */
```

代码不变。

- [ ] **Step 4: 加 main.c 堆水位监测**

读取 main.c USER CODE BEGIN 0 / USER CODE BEGIN 2 上下文:Run `Read Appli/Core/Src/main.c offset=88 limit=15` 和 `Read Appli/Core/Src/main.c offset=225 limit=15`。

在 `Appli/Core/Src/main.c` 里两处插入。

(a) 在 `USER CODE BEGIN 0` 段(line 89-101)的 `static void ui_kernel_tick_lv_cb` 之前(或之后,注释清晰即可),新增:

```c
/* LVGL TLSF 堆水位监测 —— 堆现在在内部 RAM 的 ._lvgl_heap 段(256 KiB).
 * GDB watch 这三个变量,跑 5 分钟确认 g_lvgl_heap_max_used < 200 KiB(206848 B).
 * 不走 printf —— syscalls.c::_write 是空 stub,见 LVGL/lv_conf.h 注释.
 * volatile 防优化 —— 否则 release 下 dead-store 可能消失. */
volatile uint32_t g_lvgl_heap_max_used;
volatile uint32_t g_lvgl_heap_used;
volatile uint32_t g_lvgl_heap_free;

static void lvgl_heap_monitor_cb(lv_timer_t * t)
{
    (void)t;
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    g_lvgl_heap_used     = mon.used_cnt;
    g_lvgl_heap_max_used = mon.max_used;
    g_lvgl_heap_free     = mon.free_size;
}
```

(b) 在 main() 里 `ui_kernel_init()` 之后、`lv_timer_create(ui_kernel_tick_lv_cb, ...)` 之前(Task 1 之后这一段在 line 226-234 附近),新增一行 `lv_timer_create`:

```c
  ui_kernel_init();

  /* 堆水位监测 timer —— 1s 周期,见 g_lvgl_heap_* 全局变量定义处的注释. */
  lv_timer_create(lvgl_heap_monitor_cb, 1000, NULL);

  /* Hand ui_kernel_tick off to LVGL's timer scheduler — period 5 ms is the
   ...
```

- [ ] **Step 5: 双 preset 构建**

Run:
```powershell
cmake --build --preset Debug
cmake --build --preset Release
```

Expected: 两条都成功。**重点查看链接器输出**:
- 不应出现 `region 'RAM' overflowed by N bytes`。
- 看 `Appli/build/Debug/AWG_OSC_Appli.map`,搜索 `_lvgl_heap_start` 和 `_lvgl_heap_end`,确认地址在 `0x340xxxxx`(内部 RAM)而非 `0x90xxxxxx`(HyperRAM)。

如果报 `region 'RAM' overflowed`:
- 把两个 .ld 里 `. = . + 256K;` 改成 `. = . + 192K;` 重试;再不行 `128K`。
- 实在不行回退本 task 改动,#2 留作后续课题。

如果 .map 显示堆地址在 `0x90...`:链接脚本改错了,回 Step 1/2 检查段落顺序。

- [ ] **Step 6: 上板冒烟 + 堆水位采样**

Run:
```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
```

Expected:
- UI 正常显示。
- 触摸/拖动响应正常,**显著比 Task 5 后还要顺**(LVGL 内部堆操作走 D-cache 之后)。

挂 GDB(F5 或 OpenOCD/ST-LINK):
- watch `g_lvgl_heap_max_used`、`g_lvgl_heap_used`、`g_lvgl_heap_free`。
- 操作 UI 5 分钟(切几个 toolbar、拖几次 cursor),观察 `g_lvgl_heap_max_used`:
  - **正常**:< 200 KiB(< 204800)。继续。
  - **风险**:200~240 KiB。还能跑,但余量薄了。在文档/注释里记一笔,后续 widget 增加要警惕。
  - **严重**:> 240 KiB。不要 commit。把堆调到 320 KiB 或排查泄漏。

- [ ] **Step 7: Commit**

```bash
git add Appli/STM32N647XX_LRUN_RAMxspi1.ld Appli/STM32N647XX_ROMxspi2_RAMxspi1.ld BSP/SYS/lvgl_heap.c Appli/Core/Src/main.c
git commit -m "perf(lvgl): move TLSF heap from HyperRAM tail to internal RAM (256 KiB)

LVGL's heap (widgets, styles, dirty lists, anim state) lived at the
tail of .EXTRAM (HyperRAM) which is configured Non-Cacheable for the
LTDC framebuffer's sake. That meant every LVGL heap access hit XSPI
HyperBus with no D-cache benefit, while LTDC was concurrently consuming
the same bus for framebuffer scan-out.

Now: dedicated 256 KiB ._lvgl_heap section in internal RAM. With
~2.5x margin over the current ~100 KiB widget peak, link-time
overflow detection, and a runtime watermark monitor exposed via three
volatile globals (g_lvgl_heap_used/max_used/free) for GDB inspection."
```

---

## 完成后整体回归

所有 6 个 task commit 完成后,跑一遍:

- [ ] **Smoke 整体**:
  ```powershell
  cmake --build --preset Debug
  cmake --build --preset Release
  STM32_Programmer_CLI -c port=SWD mode=UR -halt -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400
  ```
  操作 UI:切 sidebar 几个分页、拖动每条 cursor、触发 modal,目视确认无回归。

- [ ] **启动时间回归**:从 BOOT0 拉低到首屏 UI 可见的时间用秒表估,不应明显变长(< +200 ms)。2026-05-31 那次启动优化的成果不能丢。

- [ ] **堆水位最终采样**:`g_lvgl_heap_max_used` 跑 5 分钟,记录值,写到本计划末尾的"实施记录"里(可选,但有用)。

- [ ] **Release flash 路径冒烟**(可选,如时间允许):
  ```powershell
  STM32_SigningTool_CLI -nk -t ssbl -hv 2.3 -align -bin Appli/build/Release/AWG_OSC_Appli.bin -o Appli/build/Release/AWG_OSC_Appli-trusted.bin
  STM32_Programmer_CLI -c port=SWD mode=UR -el MX25UM25645G_ATK-CNN647B_ExtMemLoader.stldr -w Appli/build/Release/AWG_OSC_Appli-trusted.bin 0x70100000
  ```
  把 BOOT 跳成 Flash boot,上电观察。

---

## 失败兜底参考

按设计文档 §"失败兜底":
- 单 Task 出问题:`git revert <commit-hash>`,其他 task 改动保留。
- Task 5(DMA2D 异步)出问题:三文件回滚,其他 task 改动可独立留。
- Task 6(LVGL 堆)出问题:四文件回滚(两 ld + lvgl_heap.c + main.c)。

每 commit 独立、每 commit 一句"why"——后续若要 cherry-pick 或排查回归很方便。

---

## 实施记录(execute 时填)

- Task 1 commit: ____
- Task 2 commit: ____
- Task 3 commit: ____
- Task 4 commit: ____
- Task 5 commit: ____
- Task 6 commit: ____
- 最终 `g_lvgl_heap_max_used`: ____ KiB
- 启动时间是否回归: ____
