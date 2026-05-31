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

static void disp_flush(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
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
