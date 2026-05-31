# 显示栈架构决策记录

记录 LVGL + LTDC + DMA2D + HyperRAM 这条显示栈在 2026-05-31 启动时间优化后的架构选择,
重点是**为什么不那么做**。修改这条链路前请先把这份文档读完。

## 当前栈一览

```
┌──────────────────────────────────────────────────────────────────┐
│ User_UI (LVGL widget tree, MVP architecture)                     │
└─────────────────────┬────────────────────────────────────────────┘
                      │  lv_timer_handler() invalidate → render
                      ▼
┌──────────────────────────────────────────────────────────────────┐
│ LVGL v9.0 software renderer + Helium MVE backend (via Arm-2D)    │
│   fill / blend / blit hot paths → arm-2d Helium kernels          │
│                                  → CMSIS-DSP arm_sin/cos/tables  │
└─────────────────────┬────────────────────────────────────────────┘
                      │  renders into 800×48 RGB565 partial buffer
                      ▼  (one of two ping-pong buffers in internal RAM)
┌──────────────────────────────────────────────────────────────────┐
│ Appli/UserLVGLPort/lv_port_disp.c::disp_flush                    │
│   1. SCB_CleanDCache_by_Addr(partial_buf)                        │
│   2. DMA2D M2M (partial_buf → g_ltdc_lcd_framebuf rect)          │
│   3. HAL_DMA2D_PollForTransfer                                   │
│   4. lv_display_flush_ready                                      │
└─────────────────────┬────────────────────────────────────────────┘
                      │  DMA2D writes to HyperRAM (Non-Cacheable)
                      ▼
┌──────────────────────────────────────────────────────────────────┐
│ g_ltdc_lcd_framebuf @ 0x90000000 (HyperRAM, 1280×800 RGB565)     │
└─────────────────────┬────────────────────────────────────────────┘
                      │  LTDC scans continuously, AXI burst reads
                      ▼
                  RGB LCD (800×480 ATK-MD0700R-800480, panel id 0x7084)
```

## 为什么这套

### 为什么 PARTIAL,不是 DIRECT

DIRECT 模式(LVGL 在两块全屏 framebuffer 中乒乓,flush_cb 切 LTDC 地址)有两个不可接受的代价:

- **CPU 写 HyperRAM 很慢**。每个 16-bit store 都要走 XSPI HyperBus,延迟比内部 SRAM 高一个量级。
- **LTDC 读 HyperRAM 同时进行,争用 XSPI 总线**。CPU 渲染期间 LTDC 仍在扫描显示当前帧,两个 master
  打架,实测启动期 UI 渲染卡顿数百 ms。

PARTIAL 模式让 CPU 只写**内部 RAM 的 partial buffer**(快、cacheable、不与 LTDC 抢总线),
DMA2D 在后台把 partial 拷到 HyperRAM。CPU 渲染下一块的同时 DMA2D 在搬运上一块,**两阶段并行**。

### 为什么 partial buffer 在内部 RAM,不是 EXTRAM

参见**陷阱**段:HyperRAM 不能 Cacheable,放在那里 CPU 写依然慢。内部 RAM 默认 Cacheable WB,
800×48×2 = 75 KB × 2 块 = 150 KB,内部 RAM 还剩 1.8+ MiB 余量。这个尺寸源于 LVGL 官方推荐的
"1/10 屏",实测对启动首帧 + 稳态 OSC 波形重绘场景都够用。

### 为什么 DMA2D M2M,不是 CPU memcpy

DMA2D M2M 模式批量搬运,带 `OutputOffset` 直接处理 stride 不同(partial buffer 紧凑、framebuffer
按 panel pwidth 排),省一行 row 计算。CPU memcpy 也能工作(调试期验证过),但
- 写 HyperRAM 比 DMA2D 慢
- 阻塞 CPU,无法与下一块渲染并行

### 为什么 LVGL Helium 后端走 Arm-2D + CMSIS-DSP,不是 GCC 自动向量化

GCC 14 在 cortex-m55 + 默认 FPU(无 `-mfpu=fpv5-d16`)下能做一些自动向量化,但**LVGL fill/blend
热点循环结构复杂**,GCC 通常向量化不到。Arm-2D 提供手写的 Helium 内核,LVGL `lv_blend_arm2d.h`
直接调过去,跳过自动向量化的猜测。CMSIS-DSP 是 Arm-2D 的硬依赖(transform 路径用到 sin/cos)。

代价:**vendor 体积 ~17 MB**(已剪枝过 Examples / Tests / F16),**Arm-2D 源码需要
`-flax-vector-conversions`**(GCC 14 严格 ACLE 拒绝某些隐式 MVE 类型转换)。这两个代价 plan
里都有评估,接受。

### 为什么 LVGL 堆在 HyperRAM(.EXTRAM 末段)

- 16 MiB EXTRAM 本来就要给 framebuffer + LVGL 堆共用,没别处放
- LVGL 堆访问以 `lv_malloc`/`lv_free` 配对小对象为主,实际命中频率不是热点
- 内部 RAM 留给 partial buffer + 未来 ADC/DDS 缓冲

### 为什么不在 lv_port_disp 里调 `HAL_LTDC_SetAddress`

PARTIAL 模式下 framebuffer 只有一个(`g_ltdc_lcd_framebuf`),LTDC 永远扫描它。flush_cb 不需要
切地址,DMA2D blit 完即生效。允许 tearing 是设计选择 — 静态 UI 几乎不可见,需要消除时再加 LTDC
行中断同步(目前不需要)。

## 性能预算(参考值,非测量)

| 场景 | 渲染时间 | 帧率上限 |
|---|---|---|
| 首帧全屏 800×480 | ~8 ms (CPU bound, Helium 后) | 一次性 |
| OSC 波形区局部刷新 (600×300) | ~4 ms | ~240 fps |
| 小 widget 局部刷新 (50×30) | ~90 µs | very high |

实际帧率受 LVGL refresh period(`LV_DEF_REFR_PERIOD = 16` ms,即 60 fps)上限。

## 改这条链路前的检查清单

修改前请先确认你不会撞上以下任何一条:

1. **EXTRAM 不能 Cacheable** — 见 `docs/BUILD_AND_FLASH.md` 陷阱 7。改 MPU 时 0x90000000 起
   region 的 attribute 必须是 `MPU_NOT_CACHEABLE`。
2. **`lv_port_disp.c` 在 `Appli/UserLVGLPort/`** — 不是 `lvgl-release-v9.0/examples/porting/`
   (那个是 LVGL 上游模板,被 .gitignore)。CMake 的 `LVGL_PORT_DIR` 指向新位置。
3. **partial buffer 必须在内部 RAM**(默认 .bss linkage)+ **32 字节对齐**(SCB_CleanDCache 操作整 cache line)。
4. **disp_flush 在 DMA2D 启动前必须 SCB_CleanDCache_by_Addr partial buffer** — 否则 DMA2D 看到的是
   D-cache 里没回写的旧数据,屏幕显示损坏。
5. **`-mfpu=fpv5-d16` 不要加回去** — cortex-m55 默认 MVE.fp + MVE.1,显式指定 fpv5-d16 会关掉 MVE,
   Arm-2D 的 Helium 路径整体失效(不会编译错,运行时变慢)。
6. **Arm-2D Source 的 `-flax-vector-conversions`** — `Appli/CMakeLists.txt` 里通过
   `set_source_files_properties` 加在 ARM2D_SOURCES。GCC 升级或换 toolchain 后需要重新验证。
7. **CMSIS-DSP 排除的源** — F16/vexp/vlog/vinverse/CommonTables.c/FastMathFunctions.c。
   修改 vendor 时不要把它们加回来,会引入未 vendor 的依赖或重复符号。

## 历史:试过但放弃的方案

### EXTRAM 改 Write-Back Cacheable + RW-Allocate

**目标**: CPU 访问 LVGL 堆走 D-cache 加速 5~10x。

**结果**: 实施后第一次进入 `lv_timer_handler()` BusFault(CFSR=0x8200, BFAR=0x1C)。
回退到 Non-Cacheable 后 UI 正常。

**根因**: STM32N6 XSPI memory-mapped HyperRAM region 不支持 D-cache eviction 时可能产生的某些
总线事务。

**结论**: **永久放弃**。EXTRAM 必须 Non-Cacheable。

参考: `BSP/SYS/sys.c::sys_mpu_config()` 注释、
`docs/superpowers/specs/2026-05-31-startup-time-optimization-design.md` 第 5 项、
git commit `9c6df51`。

### 推迟启动期非必要外设 init

**目标**: 把 SDMMC2 / SPI2-5 / USART2 / I2C2 的 `MX_*_Init` 挪到首帧之后调用。

**结果**: brainstorming 阶段评估后弃,收益小(每个 init 几 ms)、改动面广(BSP 结构改),
不值。

参考: `docs/superpowers/specs/2026-05-31-startup-time-optimization-design.md` "第 6 项放弃"。
