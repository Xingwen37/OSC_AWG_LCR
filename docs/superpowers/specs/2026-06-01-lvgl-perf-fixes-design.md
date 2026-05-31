# LVGL 卡顿修复设计文档

**日期**: 2026-06-01
**目标**: 消除 LVGL UI 运行期卡顿与触摸延迟,把渲染流水线从"CPU 全程同步等 DMA2D 完成 + LVGL 堆访问全打 HyperBus"改造成"DMA2D 异步 + 堆走 D-cache 内部 SRAM"。

## 背景

启动时间优化(2026-05-31)做完后,UI 已经能跑通,但运行期卡顿明显:重绘有可见迟滞,拖动 cursor 时有跳变感。系统化排查后定位到 6 个独立根因,按对卡顿的影响排序:

| # | 根因 | 影响层级 |
|---|------|---------|
| 1 | `disp_flush` 全程阻塞等 DMA2D + 每帧重新 init DMA2D 外设 | 严重(单点最大瓶颈) |
| 2 | LVGL TLSF 堆全部在 Non-Cacheable HyperRAM | 严重(背景拖慢源) |
| 3 | Debug 编译开了重 assert(`ASSERT_OBJ`/`ASSERT_MEM_INTEGRITY`) | 高(只在 Debug) |
| 4 | `ui_kernel_tick` 在 main loop 和 LVGL timer 里被双重调用 | 中 |
| 5 | cursor 拖动 PRESSING 回调用 `lv_obj_align`(走父容器 layout) | 低 |
| 6 | MPU 注释写 32MB,实际链接脚本只 16MB,两边一致但注释误导 | 文档 |

证据收集与诊断细节见 brainstorm 阶段对话,这里不复述。

## 范围

六项改动,按"小改无依赖先做、有架构变化后做"排列:

| # | 改动 | 文件 | 预期收益 | 风险 |
|---|------|------|----------|------|
| 4 | 删 main.c:248 裸 `ui_kernel_tick()` | `Appli/Core/Src/main.c` | 杂项 tick 开销减半 | 极低 |
| 6 | MPU 注释订正 | `BSP/SYS/sys.c` | 文档准确 | 零 |
| 3 | 关 `ASSERT_OBJ` + `ASSERT_MEM_INTEGRITY` | `LVGL/lv_conf.h` | Debug 大幅加速 | 低(留 NULL/MALLOC) |
| 5 | cursor PRESSING:`lv_obj_align` → `lv_obj_set_pos` | `User_UI/presenters/presenter_osc_wave_display.c` | 拖动更顺 | 低 |
| 1 | DMA2D 异步化 + 去掉 per-flush init | `Appli/UserLVGLPort/lv_port_disp.c`、`Appli/Core/Src/dma2d.c`、`Appli/Core/Src/stm32n6xx_it.c` | 渲染流水线打开,FPS 接近上限 | 中 |
| 2 | LVGL 堆搬到内部 RAM,定长 256 KB | 两个 `.ld` 链接脚本、`BSP/SYS/lvgl_heap.c`(注释订正) | 堆访问从 HyperBus 跑到 D-cache 内部 SRAM,LVGL 内部操作快 10-25× | 中 |

不在范围内:HyperRAM 改 Cacheable WT-noWA(选项 B,放弃);cursor 单独 layer(#5 大改方案,放弃,留作后续观测);ADC/DDS 信号路径(无关)。

## 详细改动

### 第 4 项 — 删除 main.c:248 的裸 `ui_kernel_tick()`

**问题**:`main.c:233` 已经把 `ui_kernel_tick` 注册成 5ms 周期的 LVGL timer,而 main loop 同时还在裸调:

```c
while (1) {
    lv_timer_handler_run_in_period(5);  // 内部已经会触发 ui_kernel_tick_lv_cb
    ui_kernel_tick();                   // ⚠ 重复
}
```

后果:每跑一圈 main loop 都要遍历 8 个 module 的版本检查;`osc_wave_area` 每次都跑 `osc_wave_source_tick`(2×8KB memcpy + version commit)。LVGL timer 节流的 5ms 间隔被 main loop 直接绕开。

**改动**:`Appli/Core/Src/main.c:248` 删除一行,补一行说明 kernel tick 已委托给 LVGL timer 调度:

```c
while (1) {
    /* ui_kernel_tick is dispatched as a 5 ms LVGL timer (see lv_timer_create
     * above), so don't double-invoke from this loop. */
    lv_timer_handler_run_in_period(5);
}
```

**回退**:还原一行。

### 第 6 项 — MPU 注释订正

**问题**:`BSP/SYS/sys.c:158` 注释写 "HyperRAM 32 MB @ 0x90000000",但 `region.LimitAddress = 0x90FFFFFF` 只覆盖 16 MiB,链接脚本里 `EXTRAM LENGTH = 16M` 也是 16 MiB——MPU 与链接脚本一致,注释和 CLAUDE.md 描述的"32MB HyperRAM"对不上。

**改动**:`BSP/SYS/sys.c:158` 注释改为:

```c
/* Region 0: HyperRAM 16 MiB @ 0x90000000 (链接脚本 EXTRAM LENGTH 同步).
 * 板上物理 32 MiB,但 EXTRAM 只用前 16 MiB,后 16 MiB 落 M55 默认 attr.
 * 后期扩段时同步更新 LimitAddress 与 ld 文件 LENGTH. */
```

不动代码,不扩 EXTRAM 大小。

**回退**:还原注释。

### 第 3 项 — 关闭重 LVGL assert

**问题**:`LVGL/lv_conf.h:134-138` 开了:

```c
#define LV_USE_ASSERT_NULL          1   /* 便宜,留 */
#define LV_USE_ASSERT_MALLOC        1   /* 便宜,留 */
#define LV_USE_ASSERT_STYLE         0   /* 已关 */
#define LV_USE_ASSERT_MEM_INTEGRITY 1   /* ⚠ 每次 malloc/free 都跑 lv_tlsf_check 走整个空闲链 */
#define LV_USE_ASSERT_OBJ           1   /* ⚠ 几乎每个公共 LVGL API 入口验证对象,走父链 */
```

`MEM_INTEGRITY` 和 `ASSERT_OBJ` 在每次堆操作和 obj API 调用时都要做 O(N) 遍历,LVGL 一帧操作上千次堆访问 → 性能大杀手。LVGL 官方文档明确说 production 应关闭这两个。

**改动**:`LVGL/lv_conf.h`

```c
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0
```

`NULL` 和 `MALLOC` 保留(成本可忽略,捕获最常见错误)。

**回退**:还原成 1。排查疑似堆/对象损坏 bug 时临时打开。

### 第 5 项 — cursor PRESSING 回调改 `set_pos`

**问题**:`User_UI/presenters/presenter_osc_wave_display.c:141-154` 在 PRESSING 事件里调 `lv_obj_align(cursor_label/line, LV_ALIGN_OUT_*, ...)`。`lv_obj_align` 会走父容器 layout 计算,比直接写坐标贵。

**改动**:把 `lv_obj_align` 替换为 `lv_obj_set_pos`,坐标按当前 align 模式手算。

**几何换算依据**(`LV_ALIGN_OUT_LEFT_MID` 的语义):对象的**右边缘**贴到父容器的**左边缘**,垂直居中,然后施加 (x_ofs, y_ofs) 偏移。换算到父容器坐标系下的 set_pos:
```
x = x_ofs - obj_width
y = (parent_height - obj_height) / 2 + y_ofs
```

类似地 `LV_ALIGN_OUT_TOP_MID`:
```
x = (parent_width - obj_width) / 2 + x_ofs
y = y_ofs - obj_height
```

**实施步骤**:
1. 先用 `lv_obj_get_width/height` 取每个 cursor line/label 的实际尺寸(在 PRESSING 回调首次进入时缓存)。
2. 把上面公式套到现有 4 个 `lv_obj_align` 调用上,生成对应的 set_pos 调用。
3. 创建期(`view_osc_wave_display.c::view_osc_wave_display_create_cursor`)的 `lv_obj_align` **不动**——那是初始位置,执行一次,不在热路径。
4. 拖动一遍每条 cursor,目视确认像素和改前对齐(允许 ±1px 抖动,因为整除可能差 1)。如有偏差,通过对比改前/改后截图微调常量。

**为什么不直接给完整的 set_pos 代码**:`obj_width/height` 依赖 LVGL 创建期计算的实际尺寸(label 的 width 受文本和字体影响),不能在设计期写死常量。实施时让程序员在断点里查实际值再代入。

**回退**:还原成 `lv_obj_align`。

### 第 1 项 — DMA2D 异步化 + 去掉 per-flush init

**问题**:`Appli/UserLVGLPort/lv_port_disp.c:34-56` 当前 disp_flush:

```c
SCB_CleanDCache_by_Addr(...);
hdma2d.Init.Mode         = DMA2D_M2M;
hdma2d.Init.OutputOffset = rgblcddev.pwidth - w;
HAL_DMA2D_Init(&hdma2d);                              /* ① 每帧重写整个外设 */
HAL_DMA2D_Start(&hdma2d, ...);
HAL_DMA2D_PollForTransfer(&hdma2d, 50);               /* ② CPU 自旋等最多 50ms */
lv_display_flush_ready(disp);                          /* ③ 等 DMA2D 完才通知 */
```

后果:LVGL PARTIAL 双缓冲的 ping-pong 失效——CPU 在 PollForTransfer 期间什么都做不了,buf B 不会被并行渲染;每帧重写 DMA2D 寄存器是浪费。

**前置事实(自审已确认)**:`rgblcd_init` 在 `MX_DMA2D_Init` 之后被 main 调用,会通过 `rgblcd_clear` → `rgblcd_fill` 把 `hdma2d.Init.Mode` 改成 `DMA2D_R2M` 并自调 `HAL_DMA2D_Init`。等到 `lv_port_disp_init` 时,DMA2D 处于 R2M 模式,不是 M2M。BSP 三个 fill helper(`rgblcd_fill/rgblcd_color_fill/rgblcd_clear`)运行期都不再被调用(`main.c:205` 注释明确"don't call rgblcd_clear here"),除非走触摸校准路径(`BSP/TOUCH/touch.c:381/409/445/479/484/583`),那条路径只在无校准数据时跑、且当前板载 GT9xxx 不走电阻屏校准——可视为不发生。

所以"DMA2D Mode = M2M"这件事的正确归宿是 **`lv_port_disp_init`**,不是 `MX_DMA2D_Init`(那里被 rgblcd_init 覆盖)。

**改动 a — `Appli/UserLVGLPort/lv_port_disp.c::lv_port_disp_init`**:
在 `lv_display_create` 之前,做一次性的 DMA2D 模式 commit:

```c
/* rgblcd_init 之前在 main 里跑过,把 DMA2D 留在 R2M 模式;LVGL 接管之后
 * 我们走 M2M。这里固化一次,后续每帧 disp_flush 只改 OutputOffset 不再
 * 走 HAL_DMA2D_Init —— 那条路径每帧重写整个外设,是修复前的瓶颈之一。 */
hdma2d.Init.Mode         = DMA2D_M2M;
hdma2d.Init.ColorMode    = DMA2D_OUTPUT_RGB565;
hdma2d.Init.OutputOffset = 0;             /* 每帧覆盖 */
HAL_DMA2D_Init(&hdma2d);
HAL_DMA2D_ConfigLayer(&hdma2d, 1);
hdma2d.XferCpltCallback  = dma2d_xfer_complete_cb;  /* TC 回调注册 */
```

`MX_DMA2D_Init`(`Appli/Core/Src/dma2d.c`)**不动**——保留它原本的 `DMA2D_M2M_PFC` 默认值,因为那是 CubeMX 生成的 stub,且 BSP 任意一个 fill 调用都会自己覆写,不依赖该默认值。

**改动 b — `Appli/Core/Src/dma2d.c::HAL_DMA2D_MspInit`**:
启用 DMA2D 全局中断:

```c
__HAL_RCC_DMA2D_CLK_ENABLE();
HAL_NVIC_SetPriority(DMA2D_IRQn, 5, 0);  /* 实施时复核 stm32n6xx_it 里其他 IRQ
                                            的优先级,DMA2D 不应抢 SysTick(0)
                                            和 TIM3(LVGL tick); 5 是初值,改之
                                            前先 grep `HAL_NVIC_SetPriority` 全
                                            文统一规划 */
HAL_NVIC_EnableIRQ(DMA2D_IRQn);
```

**改动 c — `Appli/Core/Src/stm32n6xx_it.c`**:
新增 `DMA2D_IRQHandler` 转发到 HAL,HAL 内部会调到 `XferCpltCallback`:

```c
void DMA2D_IRQHandler(void)
{
    HAL_DMA2D_IRQHandler(&hdma2d);
}
```

**改动 d — `Appli/UserLVGLPort/lv_port_disp.c::disp_flush`**:
1. 新增静态变量保存 disp 指针(回调里没法直接拿到):
   ```c
   static lv_display_t * s_active_disp;

   static void dma2d_xfer_complete_cb(DMA2D_HandleTypeDef * h)
   {
       (void)h;
       lv_display_flush_ready(s_active_disp);
   }
   ```
   `lv_display_flush_ready` 内部仅写两个 flag(`disp->flushing = 0; disp->flushing_last = 0;`),IRQ 安全。

2. `disp_flush` 改为非阻塞:
   ```c
   static void disp_flush(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
   {
       uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
       uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
       uint32_t fb_offset_pixels = (uint32_t)area->y1 * rgblcddev.pwidth + (uint32_t)area->x1;

       SCB_CleanDCache_by_Addr((uint32_t *)px_map, (int32_t)(w * h * sizeof(uint16_t)));

       s_active_disp = disp;
       /* OutputOffset 每帧不同,直接写寄存器 —— HAL_DMA2D_Start_IT 不会重写 OOR.
        * OOR 只用低 14 位 (LO),pwidth 最大 1280 远小于 2^14,直接赋值即可. */
       hdma2d.Instance->OOR     = rgblcddev.pwidth - w;
       hdma2d.Init.OutputOffset = rgblcddev.pwidth - w;  /* 同步 sw state */

       HAL_DMA2D_Start_IT(&hdma2d,
                          (uint32_t)px_map,
                          (uint32_t)&g_ltdc_lcd_framebuf[fb_offset_pixels],
                          w, h);
       /* 不再 PollForTransfer,不再调 lv_display_flush_ready —— 由 TC 中断回调处理 */
   }
   ```

3. 移除 disp_flush 里所有 `HAL_DMA2D_Init` 调用。Mode 已经在 `lv_port_disp_init` 里 commit,以后不再变。

**LVGL 双缓冲此时才真正生效**:CPU 渲染下一片 partial buf 的时候,DMA2D 在后台搬上一片;LVGL 的 flush_cb 被允许尽快返回,LVGL 内部会自动 ping-pong。

**调试支援**:如果 TC 回调没触发(NVIC 没启用、优先级问题),屏幕会停在第一帧。在 `disp_flush` 入口加一个 `static uint32_t s_flush_cnt = 0; s_flush_cnt++;` 计数,通过断点看是不是每帧都进;TC 回调里也加一个,两边对得上说明流水线打通。

**回退**:还原 `HAL_DMA2D_Start` + `PollForTransfer` + 立即 `lv_display_flush_ready`,关 NVIC,删 stm32n6xx_it 里的 IRQHandler。

### 第 2 项 — LVGL 堆搬到内部 RAM,定长 256 KB

**问题**:`BSP/SYS/lvgl_heap.c` 的 TLSF pool 通过 `_lvgl_heap_start/_end` 取 EXTRAM 末尾约 13.85 MiB。HyperRAM 是 Non-Cacheable(`BSP/SYS/sys.c:155` `INNER_OUTER(MPU_NOT_CACHEABLE)`),LVGL 一帧渲染上千次堆访问全部走 XSPI HyperBus,无 D-cache 命中。

**改动 a — 链接脚本** (`Appli/STM32N647XX_LRUN_RAMxspi1.ld` 和 `Appli/STM32N647XX_ROMxspi2_RAMxspi1.ld` 都要改):

在 `RAM` 区切一段 256 KiB 的 `.lvgl_heap`,放在 `_user_heap_stack` 之后(stack 底)、`/DISCARD/` 之前。把 `_lvgl_heap_start/_end` 从 `.EXTRAM` 段移到这里:

```ld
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

  /DISCARD/ :
  ...

  /* External RAM section */
  .EXTRAM (NOLOAD) :
  {
    . = ALIGN(8);
    _sextram = .;
    *(.EXTRAM)
    . = ALIGN(8);
    _eextram = .;
    /* No more _lvgl_heap_* here. EXTRAM tail is unused for now. */
  } >EXTRAM
```

两个链接脚本(Debug LRUN、Release ROMxspi2_RAMxspi1)都做同样改动。

**改动 b — `BSP/SYS/lvgl_heap.c`** 注释订正:

文件头注释里有"linker exports `_lvgl_heap_start / _lvgl_heap_end` at the tail of `.EXTRAM`"——改成"at a dedicated 256 KiB section in internal RAM"。代码不变(链接符号语义不变)。

**改动 c — `Appli/Core/Src/main.c`** 加堆水位监测(必须):

每 1s 用 `lv_mem_monitor` 抓 `max_used`,写入一个全局变量,在调试器里通过 watch 窗口或断点观察。**不走 printf 路径**——`syscalls.c::_write` 是空 stub(见 CLAUDE.md "Off until UART/SWO retarget is wired up"),printf 不会输出,反而会误导调试。

监测代码:
```c
/* 调试器可读的堆水位快照 —— LVGL TLSF 在内部 RAM,256 KiB 上限,
 * 跑 5 分钟观察 g_lvgl_heap_max_used 不应超过 200 KiB.
 * 超过的话见设计文档 §2 风险 2 缓解步骤. */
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

/* 在 ui_kernel_init 之后:
   lv_timer_create(lvgl_heap_monitor_cb, 1000, NULL);
*/
```

变量声明 `volatile` 防止编译器优化掉(GDB 才看得到)。watch 三个变量即可。日后 USART/SWO 接通了再接打印。

**风险与缓解**:
- 风险 1:链接报错 —— RAM 不够。当前 `RAM = 2047 KiB`,`.text` + `.data` + `.bss` + 32 KiB stack + 75 KB ×2 partial buf 已经吃了相当一部分。+ 256 KiB heap 后如果超出,链接器报 `region 'RAM' overflowed` —— 此时把 heap 调成 192 KiB 或 128 KiB;实在不行回退到 EXTRAM(本设计的 fallback)。
- 风险 2:运行时 LVGL malloc 失败。`LV_USE_ASSERT_MALLOC = 1` 仍开,会 trip `lv_assert_failed()` → bkpt。监测要尽早发现峰值接近上限;触发时把 heap 上调或精简 widget。
- 风险 3:LVGL 堆里现在的对象在 EXTRAM(Non-Cacheable),搬到 RAM(Cacheable)后,如果某个对象**同时被 CPU 和 DMA2D 访问**,会出现一致性问题。审了一遍 LVGL 数据流:DMA2D 只读 partial buf(已经在内部 RAM)和写 framebuffer(在 EXTRAM Non-Cacheable),不会碰堆里的对象。**风险 3 不成立**。

**回退**:还原两个 `.ld`(把 `_lvgl_heap_start/_end` 放回 `.EXTRAM` 段末尾,删 `._lvgl_heap` 段),`lvgl_heap.c` 注释还原,删 `main.c` 监测 timer。

## 测试与验收

逐项做完后,按这个顺序确认:

1. **构建必须双 preset 都过**:
   ```powershell
   cmake --build --preset Debug
   cmake --build --preset Release
   ```
   特别留意 `region 'RAM' overflowed`(#2 风险 1)。链接器报 size 后看 `.map` 文件确认实际 LVGL heap 落在哪段。

2. **Debug 路径(SWD load-to-RAM)冒烟**:`STM32_Programmer_CLI -w ... -g 0x34000400`,屏幕应正常显示 UI、touchpad 响应触摸、cursor 可拖动。

3. **第 1 项的具体验证**:
   - DMA2D TC IRQ 每帧应 fire,在 `dma2d_xfer_complete_cb` 处下断点确认。
   - 调试观察 `s_flush_cnt` 与 TC 回调计数器对得上(注释里描述的"双计数器"自检手段)。
   - 视觉上拖动 cursor 应当比修复前明显顺畅。

4. **第 2 项的具体验证**:
   - 调试器 watch `g_lvgl_heap_max_used` / `g_lvgl_heap_used` / `g_lvgl_heap_free`,跑 5 分钟,确认 `g_lvgl_heap_max_used` < 200 KiB(206848 B)。
   - 如果 `g_lvgl_heap_max_used` > 200 KiB,把 heap 上调到 320 KiB(留 1.5× 余量)或精简 widget。
   - 如果 `g_lvgl_heap_max_used` 持续增长不收敛 → 内存泄漏,需要单独排查,不属本次 scope。

5. **回归验证**:启动时间不应变长(2026-05-31 那次优化的成果不能丢)。具体:从 BOOT 到首次屏幕可见 UI 的时间用秒表估,与改前一致。

## 失败兜底

如果某项改完触发了之前没考虑的副作用:
- #1 出问题 → 单独 revert disp_flush 那个文件,其他改动可独立留;
- #2 出问题(链接溢出 / max_used 超 256KB / 屏幕死)→ 把 `.lvgl_heap` 放回 `.EXTRAM` 末尾,链接脚本回滚;
- 其他项足够小,直接 git revert 单个 commit。

每项独立 commit,出问题方便定位。

## 不在范围内 / 后续课题

- HyperRAM 改 Cacheable WT-noWA(选项 B):风险高,留作后续课题。如果 #2 之后发现内部 RAM 紧张、又想要 HyperRAM 命中 cache,届时单独立项。
- cursor 单独开 lv_layer:#5 的"大改"方案,放弃,等 #1+#2 修完观察拖动是否仍卡再决定。
- ARM-2D async API:LVGL 当前用 `LV_USE_DRAW_ARM2D_SYNC = 1` 走同步路径。Arm-2D 还有 async API,理论上更快,但 LVGL 9.0 对接的是 SYNC,改 async 要动 LVGL 集成层,代价远超本次目标,放弃。
