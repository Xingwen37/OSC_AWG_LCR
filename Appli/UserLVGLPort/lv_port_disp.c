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
#define LVGL_PARTIAL_HEIGHT  160u
#define LVGL_PARTIAL_PIXELS  (800u * LVGL_PARTIAL_HEIGHT)
#define LVGL_PARTIAL_BYTES   (LVGL_PARTIAL_PIXELS * sizeof(uint16_t))

static uint16_t partial_buf_a[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));
static uint16_t partial_buf_b[LVGL_PARTIAL_PIXELS] __attribute__((aligned(32)));

volatile uint32_t g_lvgl_flush_count;
volatile uint32_t g_lvgl_frame_count;
volatile uint32_t g_lvgl_last_fps;
volatile uint32_t g_lvgl_last_flushes_per_s;
volatile uint32_t g_lvgl_last_pixels_per_s;

/* 当前正在 flush 的 disp,TC 回调用它调 lv_display_flush_ready.
 * LVGL 一次只对一个 disp 走 flush_cb,且 LVGL 等 flush_ready 才发下一片,
 * 所以单变量足够,无需队列. */
static lv_display_t * s_active_disp;

static void perf_note_flush(lv_display_t * disp, uint32_t pixels)
{
    static uint32_t s_window_start_ms;
    static uint32_t s_window_frames;
    static uint32_t s_window_flushes;
    static uint32_t s_window_pixels;

    uint32_t now = lv_tick_get();
    if (s_window_start_ms == 0U) {
        s_window_start_ms = now;
    }

    g_lvgl_flush_count++;
    s_window_flushes++;
    s_window_pixels += pixels;

    if (lv_display_flush_is_last(disp)) {
        g_lvgl_frame_count++;
        s_window_frames++;
    }

    uint32_t elapsed = now - s_window_start_ms;
    if (elapsed >= 1000U) {
        g_lvgl_last_fps = (s_window_frames * 1000U) / elapsed;
        g_lvgl_last_flushes_per_s = (s_window_flushes * 1000U) / elapsed;
        g_lvgl_last_pixels_per_s = (s_window_pixels * 1000U) / elapsed;
        s_window_start_ms = now;
        s_window_frames = 0U;
        s_window_flushes = 0U;
        s_window_pixels = 0U;
    }
}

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

    perf_note_flush(disp, w * h);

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
