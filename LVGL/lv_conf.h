/**
 * @file lv_conf.h
 *
 * LVGL v9.0 configuration for STM32N647 (ATK-CNN647B) — RGB565 1280x800 panel
 * scanned out of LTDC, framebuffer in HyperRAM (.EXTRAM at 0x90000000).
 *
 * Lives next to the lvgl/ folder. The compiler search path adds Middlewares/
 * so LVGL's __has_include("lv_conf.h") finds this file.
 */

#ifndef LV_CONF_H
#define LV_CONF_H

/*====================
   COLOR SETTINGS
 *====================*/

/* RGB565 — matches BSP/RGBLCD/rgblcd.h framebuffer (uint16_t per pixel). */
#define LV_COLOR_DEPTH 16

/*=========================
   STDLIB WRAPPER SETTINGS
 *=========================*/

/* CUSTOM mode — lv_malloc_core / lv_free_core / lv_realloc_core /
 * lv_mem_init / lv_mem_deinit / lv_mem_monitor_core / lv_mem_test_core
 * are implemented in BSP/SYS/lvgl_heap.c. The TLSF pool there fills the
 * tail of .EXTRAM (delimited by linker symbols _lvgl_heap_start /
 * _lvgl_heap_end), so we don't need LV_MEM_SIZE here.
 *
 * lv_tlsf.c is gated `#if LV_USE_STDLIB_MALLOC == LV_STDLIB_BUILTIN`, so
 * its functions would normally be compiled out. We still want to reuse the
 * TLSF allocator from lvgl_heap.c, so the Appli CMakeLists.txt overrides
 * LV_USE_STDLIB_MALLOC for that one source file via a per-file -D. The
 * #ifndef wrapper here is what lets the override survive — without it,
 * this lv_conf.h #define would clobber the command-line value. */
#ifndef LV_USE_STDLIB_MALLOC
    #define LV_USE_STDLIB_MALLOC    LV_STDLIB_CUSTOM
#endif
#define LV_USE_STDLIB_STRING    LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF   LV_STDLIB_BUILTIN

/* TLSF FL bitmap upper bound. Used by lv_tlsf.c (compiled in BUILTIN-override
 * mode for that single TU) at compile time as `FL_INDEX_MAX = log2(LV_MEM_SIZE
 * + LV_MEM_POOL_EXPAND_SIZE)` — i.e. it determines the largest block the TLSF
 * free-list can index. NO static array is allocated for this size: in CUSTOM
 * mode the BUILTIN gate `#if LV_USE_STDLIB_MALLOC == LV_STDLIB_BUILTIN` in
 * lv_mem_core_builtin.c is false, so work_mem_int[LV_MEM_SIZE] is not emitted.
 * Set to 16 MiB so any pool we feed (currently ~11.85 MiB from .EXTRAM tail)
 * fits inside the indexed range. */
#define LV_MEM_SIZE             (16 * 1024 * 1024U)
#define LV_MEM_POOL_EXPAND_SIZE 0

#if LV_USE_STDLIB_MALLOC == LV_STDLIB_BUILTIN
    /* Stale BUILTIN-mode block — kept compile-safe but unused now that we
     * run in CUSTOM mode (see allocator wiring at the top of this section).
     * lv_tlsf.c still gets compiled with a per-file -DLV_USE_STDLIB_MALLOC=
     * LV_STDLIB_BUILTIN, but it picks up LV_MEM_SIZE from the unconditional
     * #define above this block (16 MiB), not from here. lv_mem_core_builtin.c
     * stays gated out, so work_mem_int[] is never emitted. */
    #define LV_MEM_ADR 0
    #if LV_MEM_ADR == 0
        #undef LV_MEM_POOL_INCLUDE
        #undef LV_MEM_POOL_ALLOC
    #endif
#endif

/*====================
   HAL SETTINGS
 *====================*/

/* 16 ms ≈ 60 FPS target — instrument UI feels smoother than 30 FPS default. */
#define LV_DEF_REFR_PERIOD  16

#define LV_DPI_DEF 130

/*=================
 * OPERATING SYSTEM
 *=================*/

/* Bare-metal: lv_timer_handler() called from main loop, lv_tick provided by
 * HAL_GetTick() via lv_tick_set_cb(HAL_GetTick) at init time. */
#define LV_USE_OS   LV_OS_NONE

/*========================
 * RENDERING CONFIGURATION
 *========================*/

#define LV_DRAW_BUF_STRIDE_ALIGN                1
#define LV_DRAW_BUF_ALIGN                       4

#define LV_USE_DRAW_SW 1
#if LV_USE_DRAW_SW == 1
    #define LV_DRAW_SW_DRAW_UNIT_CNT    1
    #define LV_DRAW_SW_LAYER_SIMPLE_BUF_SIZE    (24 * 1024)
    #define LV_DRAW_SW_COMPLEX          1

    #if LV_DRAW_SW_COMPLEX == 1
        #define LV_DRAW_SW_SHADOW_CACHE_SIZE 0
        #define LV_DRAW_SW_CIRCLE_CACHE_SIZE 4
    #endif

    #define LV_USE_DRAW_SW_ASM     LV_DRAW_SW_ASM_HELIUM
    /* Use Arm-2D as the Helium backend implementation. The LVGL header
     * lv_blend_helium.h pulls in lv_blend_arm2d.h, which only activates
     * its Helium codepaths when this is set to 1 AND __ARM_FEATURE_MVE
     * is defined by the compiler (see Appli/CMakeLists.txt — removing
     * -mfpu=fpv5-d16 is what enables that feature macro on cortex-m55). */
    #define LV_USE_DRAW_ARM2D_SYNC 1
#endif

/* All vendor GPU draw units off — files were trimmed from src/draw/. */
#define LV_USE_DRAW_VGLITE  0
#define LV_USE_DRAW_PXP     0
#define LV_USE_DRAW_DAVE2D  0
#define LV_USE_DRAW_SDL     0
#define LV_USE_DRAW_VG_LITE 0

/*=======================
 * FEATURE CONFIGURATION
 *=======================*/

/*-------------
 * Logging
 *-----------*/

/* Off until UART/SWO retarget is wired up — _write() in syscalls.c is a stub. */
#define LV_USE_LOG 0

/*-------------
 * Asserts
 *-----------*/

#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
/* MEM_INTEGRITY 在每次 malloc/free 都跑 lv_tlsf_check 走整个空闲链;
 * ASSERT_OBJ 在几乎每个公共 LVGL API 入口验证对象,走父链.
 * 两者 O(N) 遍历,LVGL 一帧操作上千次堆访问 → Debug 编译大杀手.
 * 关掉,排查疑似堆/对象损坏 bug 时再临时打开. */
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

/* Custom assert handler — calls lv_assert_failed() in main.c which captures
 * file/line and triggers a software breakpoint so the debugger stops there.
 * Without this, LV_ASSERT silently spins in `while(1);` and we lose context. */
#define LV_ASSERT_HANDLER_INCLUDE "main.h"
extern void lv_assert_failed(void);
#define LV_ASSERT_HANDLER  lv_assert_failed();

/*-------------
 * Debug
 *-----------*/

#define LV_USE_REFR_DEBUG 0
#define LV_USE_LAYER_DEBUG 0
#define LV_USE_PARALLEL_DRAW_DEBUG 0

/*-------------
 * Others
 *-----------*/

#define LV_ENABLE_GLOBAL_CUSTOM 0

#define LV_CACHE_DEF_SIZE       0
#define LV_IMAGE_HEADER_CACHE_DEF_CNT 0
#define LV_GRADIENT_MAX_STOPS   2
#define LV_COLOR_MIX_ROUND_OFS  0
#define LV_OBJ_STYLE_CACHE      0
#define LV_USE_OBJ_ID           0
#define LV_USE_OBJ_ID_BUILTIN   0
#define LV_USE_OBJ_PROPERTY     0
#define LV_USE_VG_LITE_THORVG   0

/*=====================
 *  COMPILER SETTINGS
 *====================*/

#define LV_BIG_ENDIAN_SYSTEM 0

#define LV_ATTRIBUTE_TICK_INC
#define LV_ATTRIBUTE_TIMER_HANDLER
#define LV_ATTRIBUTE_FLUSH_READY

#define LV_ATTRIBUTE_MEM_ALIGN_SIZE 4
/* User_UI/views/view_osc_wave_display.c 用此宏装饰 grid canvas buffer
 * (590×352 RGB565 ≈ 415 KB)。原本还装饰一个 ARGB8888 的 wave canvas
 * (~830 KB)，两个加起来 1.2 MB 装不下内部 RAM，需要 section(".EXTRAM")。
 * wave canvas 已被改造成 lv_line widget（不再吃像素 buffer），现在仅剩
 * 415 KB 的 grid canvas，内部 RAM 容得下。让它落到默认 .bss 区域 →
 * 在内部 RAM、且 D-cache 可用，LVGL 合成读 grid 时是 cache 命中而不是
 * HyperBus 抢线。 */
#define LV_ATTRIBUTE_MEM_ALIGN      __attribute__((aligned(4)))

#define LV_ATTRIBUTE_LARGE_CONST

/* Place LVGL's internal heap (work_mem_int[LV_MEM_SIZE]) and any other large
 * RAM arrays into HyperRAM. Without this, 4 MiB of internal SRAM gets eaten. */
#define LV_ATTRIBUTE_LARGE_RAM_ARRAY __attribute__((section(".EXTRAM")))

#define LV_ATTRIBUTE_FAST_MEM

#define LV_EXPORT_CONST_INT(int_value) struct _silence_gcc_warning

#define LV_ATTRIBUTE_EXTERN_DATA

#define LV_USE_FLOAT 0

/*==================
 *   FONT USAGE
 *===================*/

/* ASCII-only Montserrat. CJK to be added later via lv_font_conv-generated
 * subsets — see CLAUDE.md/docs roadmap. */
#define LV_FONT_MONTSERRAT_8  0
#define LV_FONT_MONTSERRAT_10 0
#define LV_FONT_MONTSERRAT_12 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 0
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_22 0
#define LV_FONT_MONTSERRAT_24 0
#define LV_FONT_MONTSERRAT_26 0
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_30 0
#define LV_FONT_MONTSERRAT_32 0
#define LV_FONT_MONTSERRAT_34 0
#define LV_FONT_MONTSERRAT_36 0
#define LV_FONT_MONTSERRAT_38 0
#define LV_FONT_MONTSERRAT_40 0
#define LV_FONT_MONTSERRAT_42 0
#define LV_FONT_MONTSERRAT_44 0
#define LV_FONT_MONTSERRAT_46 0
#define LV_FONT_MONTSERRAT_48 0

#define LV_FONT_MONTSERRAT_28_COMPRESSED 0
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW 0
#define LV_FONT_SIMSUN_16_CJK            0

#define LV_FONT_UNSCII_8  0
#define LV_FONT_UNSCII_16 0

#define LV_FONT_CUSTOM_DECLARE

#define LV_FONT_DEFAULT &lv_font_montserrat_14

#define LV_FONT_FMT_TXT_LARGE 0
#define LV_USE_FONT_COMPRESSED 0
#define LV_USE_FONT_PLACEHOLDER 1

/*=================
 *  TEXT SETTINGS
 *=================*/

#define LV_TXT_ENC LV_TXT_ENC_UTF8
#define LV_TXT_BREAK_CHARS " ,.;:-_)]}"
#define LV_TXT_LINE_BREAK_LONG_LEN 0
#define LV_TXT_LINE_BREAK_LONG_PRE_MIN_LEN 3
#define LV_TXT_LINE_BREAK_LONG_POST_MIN_LEN 3

#define LV_USE_BIDI 0
#define LV_USE_ARABIC_PERSIAN_CHARS 0

/*==================
 * WIDGETS
 *================*/

#define LV_WIDGETS_HAS_DEFAULT_VALUE  1

#define LV_USE_ANIMIMG       1
#define LV_USE_ARC           1
#define LV_USE_BAR           1
#define LV_USE_BUTTON        1
#define LV_USE_BUTTONMATRIX  1

#define LV_USE_CALENDAR      1
#if LV_USE_CALENDAR
    #define LV_CALENDAR_WEEK_STARTS_MONDAY 0
    #if LV_CALENDAR_WEEK_STARTS_MONDAY
        #define LV_CALENDAR_DEFAULT_DAY_NAMES {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"}
    #else
        #define LV_CALENDAR_DEFAULT_DAY_NAMES {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"}
    #endif
    #define LV_CALENDAR_DEFAULT_MONTH_NAMES {"January", "February", "March",  "April", "May",  "June", "July", "August", "September", "October", "November", "December"}
    #define LV_USE_CALENDAR_HEADER_ARROW 1
    #define LV_USE_CALENDAR_HEADER_DROPDOWN 1
#endif

#define LV_USE_CANVAS    1
#define LV_USE_CHART     1
#define LV_USE_CHECKBOX  1
#define LV_USE_DROPDOWN  1
#define LV_USE_IMAGE     1
#define LV_USE_IMAGEBUTTON 1
#define LV_USE_KEYBOARD  1

#define LV_USE_LABEL     1
#if LV_USE_LABEL
    #define LV_LABEL_TEXT_SELECTION 1
    #define LV_LABEL_LONG_TXT_HINT 1
    #define LV_LABEL_WAIT_CHAR_COUNT 3
#endif

#define LV_USE_LED       1
#define LV_USE_LINE      1
#define LV_USE_LIST      1
#define LV_USE_MENU      1
#define LV_USE_MSGBOX    1
#define LV_USE_ROLLER    1
#define LV_USE_SCALE     1
#define LV_USE_SLIDER    1

#define LV_USE_SPAN      1
#if LV_USE_SPAN
    #define LV_SPAN_SNIPPET_STACK_SIZE 64
#endif

#define LV_USE_SPINBOX   1
#define LV_USE_SPINNER   1
#define LV_USE_SWITCH    1

#define LV_USE_TEXTAREA  1
#if LV_USE_TEXTAREA != 0
    #define LV_TEXTAREA_DEF_PWD_SHOW_TIME 1500
#endif

#define LV_USE_TABLE     1
#define LV_USE_TABVIEW   1
#define LV_USE_TILEVIEW  1
#define LV_USE_WIN       1

/*==================
 * THEMES
 *==================*/

#define LV_USE_THEME_DEFAULT 1
#if LV_USE_THEME_DEFAULT
    #define LV_THEME_DEFAULT_DARK 0
    #define LV_THEME_DEFAULT_GROW 1
    #define LV_THEME_DEFAULT_TRANSITION_TIME 80
#endif

#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO   0

/*==================
 * LAYOUTS
 *==================*/

#define LV_USE_FLEX 1
#define LV_USE_GRID 1

/*====================
 * 3RD PARTS LIBRARIES
 *====================*/

/* All FS backends off — no SD asset loading wired yet (SDMMC2 is up but
 * FATFS layer not integrated). Re-enable LV_USE_FS_FATFS when needed. */
#define LV_USE_FS_STDIO 0
#define LV_USE_FS_POSIX 0
#define LV_USE_FS_WIN32 0
#define LV_USE_FS_FATFS 0
#define LV_USE_FS_MEMFS 0

/* All decoders off — keep flash small until features need them. */
#define LV_USE_LODEPNG       0
#define LV_USE_LIBPNG        0
#define LV_USE_BMP           0
#define LV_USE_TJPGD         0
#define LV_USE_LIBJPEG_TURBO 0
#define LV_USE_GIF           0
#define LV_BIN_DECODER_RAM_LOAD 0
#define LV_USE_RLE           0
#define LV_USE_QRCODE        0
#define LV_USE_BARCODE       0
#define LV_USE_FREETYPE      0
#define LV_USE_TINY_TTF      0
#define LV_USE_RLOTTIE       0

#define LV_USE_VECTOR_GRAPHIC  0
#define LV_USE_THORVG_INTERNAL 0
#define LV_USE_THORVG_EXTERNAL 0

#define LV_USE_LZ4          0
#define LV_USE_LZ4_INTERNAL 0
#define LV_USE_LZ4_EXTERNAL 0

#define LV_USE_FFMPEG 0

/*==================
 * OTHERS
 *==================*/

#define LV_USE_SNAPSHOT 0

#define LV_USE_SYSMON   1
#if LV_USE_SYSMON
    #define LV_SYSMON_GET_IDLE lv_timer_get_idle
    /* 屏幕角落 FPS / CPU% overlay,优化期对比改动效果用.合 main 之前关回 0. */
    #define LV_USE_PERF_MONITOR 1
    #define LV_USE_MEM_MONITOR  0
#endif

#define LV_USE_PROFILER 0

#define LV_USE_MONKEY      0
#define LV_USE_GRIDNAV     0
#define LV_USE_FRAGMENT    0
#define LV_USE_IMGFONT     0

/* User_UI uses the observer pattern (see views/data/ui_sync.h). */
#define LV_USE_OBSERVER    1

#define LV_USE_IME_PINYIN  0
#define LV_USE_FILE_EXPLORER 0

/*==================
 * DEVICES
 *==================*/

/* All host/desktop backends off — files were trimmed from src/drivers/. */
#define LV_USE_SDL          0
#define LV_USE_X11          0
#define LV_USE_LINUX_FBDEV  0
#define LV_USE_NUTTX        0
#define LV_USE_LINUX_DRM    0
#define LV_USE_TFT_ESPI     0
#define LV_USE_EVDEV        0
#define LV_USE_ST7735       0
#define LV_USE_ST7789       0
#define LV_USE_ST7796       0
#define LV_USE_ILI9341      0
#define LV_USE_GENERIC_MIPI (LV_USE_ST7735 | LV_USE_ST7789 | LV_USE_ST7796 | LV_USE_ILI9341)
#define LV_USE_WINDOWS      0

/*==================
* EXAMPLES / DEMOS
*==================*/

/* demos/ and examples/ trees were removed during the LVGL trim. */
#define LV_BUILD_EXAMPLES 0

#define LV_USE_DEMO_WIDGETS            0
#define LV_USE_DEMO_KEYPAD_AND_ENCODER 0
#define LV_USE_DEMO_BENCHMARK          0
#define LV_USE_DEMO_RENDER             0
#define LV_USE_DEMO_STRESS             0
#define LV_USE_DEMO_MUSIC              0
#define LV_USE_DEMO_FLEX_LAYOUT        0
#define LV_USE_DEMO_MULTILANG          0
#define LV_USE_DEMO_TRANSFORM          0
#define LV_USE_DEMO_SCROLL             0
#define LV_USE_DEMO_VECTOR_GRAPHIC     0

#endif /*LV_CONF_H*/
