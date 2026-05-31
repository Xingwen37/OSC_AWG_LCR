# 启动时间优化设计文档

**日期**: 2026-05-31
**目标**: 缩短 Release 模式下从复位到首帧 UI 显示的时间,消除可见的"白屏期"。

## 背景

当前 Release 路径(BOOT0=BOOT1=GND,FSBL → Appli)上电后,屏幕进入数百 ms 量级的可见白屏,然后才出现 UI。原因不是单一瓶颈,而是多段串行延迟叠加:

- `rgblcd_init` 内部读 LCD ID 时硬等 100 ms
- `rgblcd_init` 末尾把整张 1280×800 framebuffer 在 HyperRAM 上 DMA2D 刷成纯白(~30~50 ms),并打开背光 → 白屏可见时刻起算
- `tp_init`(触摸 IC 初始化)阻塞等待 70~200 ms 复位上电时序
- `ui_app_init` 创建数十个 widget 时主题 apply / 字体 cache 处理
- 第一帧 LVGL 渲染走 DIRECT 模式直接写 HyperRAM,慢且与 LTDC 扫描争用 XSPI 总线
- LVGL 软件渲染未启用 Cortex-M55 Helium MVE,纯标量执行

烧录到 Flash 后无法用 SWD 单步,定位需要从静态分析推断。

## 范围

七项改动,按依赖顺序排列:

| # | 改动 | 风险 | 预期收益 |
|---|------|------|----------|
| 2 | `rgblcd_panelid_read` 短路返回 0x7084 | 极低 | -100 ms |
| 7 | `rgblcd_init` 末尾清屏色改主题背景色 | 极低 | 体感消除白屏 |
| 3 | 触摸 IC 复位提前 + 与其他 init 并行 | 低 | -100~150 ms |
| 4 | LVGL DIRECT → PARTIAL,partial buffer 移内部 RAM | 中 | 首帧 -100 ms,稳态 5~10x |
| 5 | HyperRAM MPU Non-Cacheable → Cacheable WB+WA | 中 | LVGL 堆/EXTRAM 操作显著加速 |
| 1 | 引入 arm-2d + 启用 LVGL Helium 后端,去掉 `-mfpu=fpv5-d16` | 中 | 渲染热点 2~4x |

第 6 项(推迟非启动期外设 init)经讨论放弃 — 收益与改动不成比例。

不在范围内:任何 ADC/DDS 信号路径相关代码(目前还是空架子)、CubeMX `.ioc` 改动(不需要)、linker script 改动(不需要)。

## 详细改动

### 第 2 项 — `rgblcd_panelid_read` 短路

**目标**: 删去 LCD ID 探测的 `HAL_Delay(100)` + GPIO 三脚切换。

**改动**:
- 文件: `BSP/RGBLCD/rgblcd.c`
- `rgblcd_panelid_read()` 函数体替换为 `return 0x7084;`,保留函数签名以最小化外部影响。
- 函数内部原本会复用 LTDC_R7/G7/B7 三个引脚做 GPIO 输入读 ID,改后这些引脚保持 LTDC AF 状态不被触动。

**反向回退**: 如果将来换屏需要重新探测,把函数体恢复即可,函数签名未变。

### 第 7 项 — 清屏色改主题背景

**目标**: 视觉上让"白屏期"等价于"背景已就绪等待 UI",消除高对比度白色冲击。

**改动**:
- 文件: `User_UI/common/ui_conf.h`
- 在 `UI_COLOR_BG_MAIN` 同处新增 RGB565 编码版本宏(BSP 用):
  ```c
  /* RGB565 编码,供 BSP 调用 rgblcd_clear 使用。
   * UI_COLOR_BG_MAIN = 0x0A0A10 → R=0x0A, G=0x0A, B=0x10
   * RGB565: (R>>3)<<11 | (G>>2)<<5 | (B>>3)
   *       = (1<<11) | (2<<5) | 2  = 0x0842 (深灰带蓝) */
  #define UI_COLOR_BG_MAIN_RGB565     0x0842
  ```
- 文件: `BSP/RGBLCD/rgblcd.c`
- `rgblcd_init` 末尾的 `rgblcd_clear(0xFFFF)` → `rgblcd_clear(UI_COLOR_BG_MAIN_RGB565)`
- BSP 引入 `User_UI/common/ui_conf.h` 头文件路径(`Appli/CMakeLists.txt` 已经在 include path 里有 `User_UI/`,只需 `#include "common/ui_conf.h"`)。
- 注: 保留这一行清屏调用是有意的,FSBL 跳到 Appli 后 HyperRAM 内容未定义,LTDC 第一次扫描会看到残留;LVGL 第一帧未必能在 16 ms 内完成全屏渲染。

**反向回退**: 直接改回 `0xFFFF`。

### 第 3 项 — 触摸 IC 并行复位

**目标**: 把 `tp_init` 内部 70~200 ms 复位等待与其他 init 并行,启动期净开销降到 ~0。

**改动**:
- 文件新增: `BSP/TOUCH/tp_reset.c` + `tp_reset.h`
  ```c
  void tp_reset_pulse_begin(void);   // 拉低/释放 RST,记录释放 tick
  void tp_reset_pulse_wait(void);    // 等到 RST 释放后 100ms,不够则补足 HAL_Delay
  ```
  - `tp_reset_pulse_begin()` 内部完成:打开 GT9XXX_RST 和 FT5206_RST 的 GPIO 时钟、配 RST 输出、INT 输入、依次操作 `GT9XXX_RST` 和 `FT5206_RST` 两个 GPIO 宏定义把 RST 拉低,记下 `g_tp_rst_release_tick = HAL_GetTick()` 后再依次释放(板上若是同一物理引脚,写两次 GPIO 无副作用)。
  - `tp_reset_pulse_wait()` 内部:`elapsed = HAL_GetTick() - g_tp_rst_release_tick`,如果 `elapsed < 100` 则 `HAL_Delay(100 - elapsed)`,否则立即返回。
- 文件改: `BSP/TOUCH/ft5206.c`,`ft5206_init()` 内的 `FT5206_RST(0); HAL_Delay(20); FT5206_RST(1); HAL_Delay(50);` 改为 `tp_reset_pulse_wait();`。后续的 I2C 读版本号/写配置寄存器逻辑不变。
- 文件改: `BSP/TOUCH/gt9xxx.c`,`gt9xxx_init()` 内的 `GT9XXX_RST(0); HAL_Delay(10); GT9XXX_RST(1); HAL_Delay(10); ... HAL_Delay(100);` 全部替换为 `tp_reset_pulse_wait();`。后续的 INT 模式切换 + I2C 读 PID + 软复位逻辑不变。
- 文件改: `Appli/Core/Src/main.c`,在 `MX_GPIO_Init()` 之后立刻插入:
  ```c
  /* USER CODE BEGIN tp_reset */
  tp_reset_pulse_begin();
  /* USER CODE END tp_reset */
  ```
  - 该 user 代码块要新加,放在 `/* Initialize all configured peripherals */` 之后、`MX_LTDC_Init()` 之前。

**约束**: 实际硬件上若 GT9XXX_RST 和 FT5206_RST 是不同引脚,复位脉冲必须同时操作两路;若是同一引脚,写两次 GPIO 无副作用。`tp_reset_pulse_begin()` 按"两路独立"实现,既适配双引脚也适配单引脚。

**反向回退**: 移除 `tp_reset_pulse_begin()` 调用,把 ft5206/gt9xxx 内的 `tp_reset_pulse_wait()` 还原成原始 `HAL_Delay` 序列。

### 第 4 项 — LVGL PARTIAL 模式

**目标**: LVGL 渲染走小 partial buffer + DMA2D blit,首帧渲染降一个量级,稳态运行帧率显著提高。

**架构**:
- 保留 `g_ltdc_lcd_framebuf`(`BSP/RGBLCD/rgblcd.c`,1280×800,在 HyperRAM `.EXTRAM`),作为 LTDC 唯一扫描源。
- 删除 `lvgl_back_fb`(目前 800×480 在 HyperRAM `.EXTRAM`)。释放出的 ~750KB EXTRAM 自动归还 LVGL 堆(因为 `_lvgl_heap_start` 是动态计算的)。
- 新增两个 partial buffer 在内部 RAM:
  ```c
  /* 1/10 屏 partial buffers,LVGL 双缓冲乒乓使用。32 字节对齐供
   * D-cache clean 操作整 cache line。默认 .bss/.data,在内部 RAM。 */
  #define LVGL_PARTIAL_HEIGHT  48
  #define LVGL_PARTIAL_PIXELS  (800u * LVGL_PARTIAL_HEIGHT)
  static uint16_t partial_buf_a[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));
  static uint16_t partial_buf_b[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));
  ```
  - 单块 75 KB,合计 150 KB。当前内部 RAM 余量 ~1980 KiB(详见早先内存占用分析),完全装得下。

- `lv_port_disp_init()` 改:
  ```c
  lv_display_set_buffers(disp,
                         partial_buf_a,
                         partial_buf_b,
                         sizeof(partial_buf_a),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  ```

- `disp_flush_cb()` 重写,职责变为"把 px_map(指向当前 partial buffer)对应 area 的内容用 DMA2D blit 到 g_ltdc_lcd_framebuf 的同一矩形":
  ```c
  static void disp_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
  {
      uint32_t w = area->x2 - area->x1 + 1;
      uint32_t h = area->y2 - area->y1 + 1;
      uint32_t fb_offset_pixels = area->y1 * rgblcddev.pwidth + area->x1;

      /* partial buffer 在内部 RAM,cacheable;DMA2D 是 AXI master 不经 cache,
       * 必须 clean 以便 DMA2D 看到最新像素。 */
      SCB_CleanDCache_by_Addr((uint32_t *)px_map, (int32_t)(w * h * sizeof(uint16_t)));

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
  ```
  - 不再调用 `HAL_LTDC_SetAddress`(没有 buffer swap)。
  - 不再判断 `lv_display_flush_is_last`(每块都立即 blit;LVGL 双缓冲会让下一块的 CPU 渲染与本块的 DMA2D blit 自动并行)。

**撕裂取舍**: 已选"允许撕裂"(决策见 brainstorming 记录)。LTDC 在扫描 `g_ltdc_lcd_framebuf` 的同一矩形时若 DMA2D 正写入,可能看到部分新部分旧。静态 UI 几乎不可见,波形高频更新区可能可见。需要消除时再加行中断同步。

**反向回退**: 复原 `lvgl_back_fb` + `LV_DISPLAY_RENDER_MODE_DIRECT` + 旧 flush_cb。

### 第 5 项 — HyperRAM Cacheable + 一致性维护 (FAILED — 已撤销)

**目标**: 让 CPU 访问 HyperRAM(LVGL 堆/EXTRAM 上的对象)不再每次 store/load 走 XSPI。

**结果**: 实施后烧录,在第一次进入 `lv_timer_handler()` 时 BusFault。调试器读 CFSR=0x8200(PRECISERR + BFARVALID)、BFAR=0x1C。回退到 NOT_CACHEABLE 后一切正常。

**根因**: STM32N6 的 XSPI memory-mapped HyperRAM region 不支持 M55 D-cache eviction 时可能产生的某些总线事务(推测是 partial-line write burst)。这块 region 必须保持 Non-Cacheable。

**保留状态**: `sys_mpu_config()` 维持 `MPU_NOT_CACHEABLE`,`rgblcd_fill / rgblcd_color_fill` 没有 `SCB_InvalidateDCache_by_Addr` 调用。注释里记录了这个尝试,避免后续重蹈。

**目标**: 让 CPU 访问 HyperRAM(LVGL 堆/EXTRAM 上的对象)不再每次 store/load 走 XSPI。

**改动**:
- 文件: `BSP/SYS/sys.c::sys_mpu_config()`
  ```c
  /* Attribute 0: Normal Inner+Outer Write-Back, Read+Write Allocate. */
  attr.Number     = MPU_ATTRIBUTES_NUMBER0;
  attr.Attributes = INNER_OUTER(MPU_WRITE_BACK_TRANSIENT_RW_ALLOCATE);
  /* 实际宏名以 stm32n6xx_hal_cortex.h 为准,等价含义即可 */
  ```
  顶部注释同步更新,说明 cacheable 模式 + 软件维护一致性的策略。

- 文件: `BSP/RGBLCD/rgblcd.c::rgblcd_fill / rgblcd_color_fill`(目前 `rgblcd_clear` 用)
  - DMA2D `HAL_DMA2D_PollForTransfer` 完成后加:
    ```c
    SCB_InvalidateDCache_by_Addr(
        (uint32_t *)&g_ltdc_lcd_framebuf[psy * rgblcddev.pwidth + psx],
        (int32_t)((pey - psy + 1) * rgblcddev.pwidth * 2));
    ```
  - 解释:DMA2D 写过 HyperRAM 后,CPU 后续如果读这一区会拿到 cache 旧数据。LTDC 自己走 AXI 不过 cache,但 CPU 软件路径(LVGL 内部某些查询、调试代码)若读 framebuffer,会拿错。invalidate 是保险。

- `LVGL/port/lv_port_disp.c::disp_flush_cb` 在第 4 项已经写了 clean partial buffer。本项要决定的是是否在 DMA2D 写完后 invalidate `g_ltdc_lcd_framebuf` 的目标区。
  - 在 PARTIAL 模式下,LVGL 不会回读 `g_ltdc_lcd_framebuf`,LTDC 走 AXI 不过 cache,理论上**可以省去这次 invalidate**。
  - 防御性写法(可选,需要时再加):
    ```c
    HAL_DMA2D_PollForTransfer(&hdma2d, 50);
    SCB_InvalidateDCache_by_Addr(
        (uint32_t *)&g_ltdc_lcd_framebuf[fb_offset_pixels],
        (int32_t)(h * rgblcddev.pwidth * 2));
    lv_display_flush_ready(disp);
    ```
  - 实施基线:**不加**这次 invalidate。仅在出现"波形花屏"等可疑症状时加上验证。

**风险点**: 若有遗漏的 DMA → HyperRAM 路径未配套 invalidate,CPU 读到旧 cache 数据。当前确认的 DMA → HyperRAM 入口只有上述几处。未来加 ADC DMA 写 HyperRAM 必须配套 invalidate。

**反向回退**: 把 `sys_mpu_config()` 的 attr 还原成 `INNER_OUTER(MPU_NOT_CACHEABLE)`,删除新加的 invalidate 调用。

### 第 1 项 — Helium MVE / arm-2d

**目标**: 启用 Cortex-M55 Helium SIMD,LVGL 渲染热点(blend/fill/blit)走矢量化路径。

**改动**:

1. **MCU flag 调整**(让 GCC 14 自动向量化)
   - 文件: `Appli/CMakeLists.txt:26`
   - 当前:
     ```cmake
     set(STM32_MCU_FLAGS "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse")
     ```
   - 改为:
     ```cmake
     set(STM32_MCU_FLAGS "-mcpu=cortex-m55 -mfloat-abi=hard -mcmse")
     ```
   - 删掉 `-mfpu=fpv5-d16`,让 cortex-m55 默认启用 MVE.fp + MVE.1。GCC 14 在 `-Os` 下也会对部分循环做向量化。
   - 风险:中断保存/恢复栈帧增大(8 个 128-bit MVE 寄存器)。`_Min_Stack_Size 0x8000`(32 KiB)对此完全够用。

2. **arm-2d 库引入**
   - 来源: `https://github.com/ARM-software/Arm-2D` 取最新稳定 release。
   - 放置位置: `vendor/Arm-2D/`(与 LVGL 同级,新建 vendor/ 目录承载第三方库,后续若引入更多第三方代码统一在此)。
   - 实际版本号在实施时确认(写入实施 plan)。

3. **CMake 集成**
   - `Appli/CMakeLists.txt` 加 arm-2d 源码 glob:
     ```cmake
     # arm-2d — Helium SIMD 加速后端,被 LVGL 的 LV_USE_DRAW_ARM2D_SYNC 引用。
     file(GLOB_RECURSE ARM2D_SOURCES CONFIGURE_DEPENDS
          "${CMAKE_SOURCE_DIR}/vendor/Arm-2D/Library/Source/*.c")
     # 只编 Helium 路径,排除 ACI / 其他平台:
     list(FILTER ARM2D_SOURCES EXCLUDE REGEX "/aci/")
     # 加 include path:
     target_include_directories(... "${CMAKE_SOURCE_DIR}/vendor/Arm-2D/Library/Include")
     ```
   - 具体 FILTER 规则在拿到实际目录树后细化。

4. **LVGL 配置打开**
   - 文件: `LVGL/lv_conf.h`
   - 改:
     ```c
     #define LV_USE_DRAW_SW_ASM     LV_DRAW_SW_ASM_HELIUM
     #define LV_USE_DRAW_ARM2D_SYNC 1
     ```
   - LVGL 的 `lv_blend_arm2d.h` 会通过 `__ARM_FEATURE_MVE` 宏自动启用 Helium 路径(改完 MCU flag 后会自动定义)。

5. **验证**
   - 编译应有显著的 .text 体积变化(arm-2d 加进来)和 LVGL 内的循环替换。
   - 运行前调用一次 `lv_label_create` + `lv_obj_invalidate` 强制全屏刷新看视觉效果。

**反向回退**: 还原 `STM32_MCU_FLAGS`、`lv_conf.h`、把 arm-2d 从 CMake 移除。

## 实施顺序(强制)

按风险递增、依赖关系排:

1. 第 2 项 — `rgblcd_panelid_read` 硬编码
2. 第 7 项 — 清屏色改主题色(需要先在 ui_conf.h 暴露 RGB565 宏)
3. 第 3 项 — 触摸 IC 并行复位
4. 第 4 项 — LVGL PARTIAL 模式
5. 第 5 项 — HyperRAM Cacheable
6. 第 1 项 — arm-2d / Helium MVE

每项做完后:
- 完整 `cmake --build --preset Release` 必须通过
- 烧录 + 上电观察启动行为是否正常
- 确认无新问题再进下一项

## 验收标准

- 烧录到 Flash 后,从复位到 UI 第一帧出现:**主观无明显白屏过渡**
- 触摸响应正常(校准已存 EEPROM 的情况下,上电后立刻能用)
- LVGL 稳态运行无视觉异常(撕裂/花屏/对象错位)
- LVGL 堆容量回到 ~15 MB 量级(EXTRAM 释放出 lvgl_back_fb 的 768 KB)
- 编译产物大小在合理范围(`.text` 增加 < 200 KB,主要来自 arm-2d)
- Debug 路径(`Run from RAM (Debug)` 任务)同样正常

## 不在范围

- 任何 ADC/DDS 信号路径代码
- `.ioc` 改动
- linker script 改动
- 推迟外设 init(讨论后放弃)
- 量化打点(讨论后放弃,失败时再加)
- 撕裂消除(允许撕裂决策已记录,需要时再加行中断同步)

## 决策记录

- 七项中第 6 项推迟外设 init 放弃 — 收益与改动不成比例
- 第 4 项选 PARTIAL 模式允许撕裂 — 性能优先,撕裂在静态 UI 几乎不可见
- 第 4 项 partial buffer 选 1/10 屏(2 × 75 KB)— 留出内部 RAM 给未来 ADC buffer
- 第 5 项选 Cacheable + 人工维护一致性 — 接受 invalidate 维护成本换 LVGL 堆访问加速
- 不预先量化打点 — 直接按估算改,失败时再加点
- 第 1 项选引入 arm-2d 库 — 比 GCC 自动向量化收益更高,接受工程复杂度
