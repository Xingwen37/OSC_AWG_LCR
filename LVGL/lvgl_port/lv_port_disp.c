/**
 * @file lv_port_disp.c
 *
 * Direct-render double-buffered display driver. LVGL renders into one of two
 * full-screen RGB565 buffers in HyperRAM; flush_cb swaps the LTDC scan-out to
 * the freshly rendered buffer at the next vertical blanking interval.
 *
 * Buffer A is the BSP's existing g_ltdc_lcd_framebuf (sized 1280x800 — the
 * largest panel the BSP supports). Buffer B is allocated here, sized to the
 * actual panel on this board (800x480). Both are touched at stride =
 * rgblcddev.pwidth, so the spare cells in A are unused but harmless.
 */

#include "lv_port_disp.h"

#include "main.h"          /* CMSIS core (SCB_CleanDCache_by_Addr) + HAL types */
#include "ltdc.h"          /* extern hltdc */
#include "rgblcd.h"        /* rgblcddev, g_ltdc_lcd_framebuf */
#include "lvgl/lvgl.h"

/* Panel size on this board (Alientek ATK-MD0700R-800480 / ATK-MD0430R-800480).
 * Bump if a larger panel is installed — also re-check that the LV_MEM_SIZE
 * heap and the BSP's 1280x800 g_ltdc_lcd_framebuf still fit the use case. */
#define LVGL_PORT_FB_PIXELS  (800u * 480u)
#define LVGL_PORT_FB_BYTES   (LVGL_PORT_FB_PIXELS * sizeof(uint16_t))

/* Second framebuffer for double-buffered direct mode. 32-byte aligned so the
 * D-cache clean in disp_flush_cb operates on whole cache lines. */
static uint16_t lvgl_back_fb[LVGL_PORT_FB_PIXELS]
    __attribute__((section(".EXTRAM"), aligned(32)));

static void disp_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    (void)area;

    /* DIAGNOSTIC: toggle LED1 (PE10) every flush_cb so we can tell from
     * outside whether the LVGL render pipeline actually fires. Remove once
     * the bring-up bug is found. */
    HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_10);

    /* Direct mode: LVGL may invoke flush_cb several times per frame, once per
     * dirty rectangle. Defer the LTDC layer swap until the last call so the
     * panel sees a fully composited frame. */
    if (lv_display_flush_is_last(disp)) {
        /* HyperRAM is Normal Non-cacheable in the M55 default attribute map,
         * so this clean is usually a no-op — but keep it: if someone later
         * adds an MPU region that marks .EXTRAM cacheable for performance,
         * LTDC will otherwise scan stale memory and we'd see torn pixels. */
        SCB_CleanDCache_by_Addr((uint32_t *)px_map, (int32_t)LVGL_PORT_FB_BYTES);

        /* HAL_LTDC_SetAddress writes the layer's CFBAR and triggers a vertical-
         * blank reload (LTDC_SRCR_VBR), so the swap is tear-free. */
        HAL_LTDC_SetAddress(&hltdc, (uint32_t)px_map, 0);
    }

    lv_display_flush_ready(disp);
}

void lv_port_disp_init(void)
{
    /* Resolution comes from the panel detected by rgblcd_init(). The two
     * framebuffers are statically sized for 800x480; lv_display_create with
     * a smaller panel would still work (LVGL just renders within the active
     * area), but a larger panel would overrun lvgl_back_fb. */
    lv_display_t * disp = lv_display_create(rgblcddev.pwidth, rgblcddev.pheight);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);

    lv_display_set_buffers(disp,
                           g_ltdc_lcd_framebuf,
                           lvgl_back_fb,
                           LVGL_PORT_FB_BYTES,
                           LV_DISPLAY_RENDER_MODE_DIRECT);

    lv_display_set_flush_cb(disp, disp_flush_cb);
}
