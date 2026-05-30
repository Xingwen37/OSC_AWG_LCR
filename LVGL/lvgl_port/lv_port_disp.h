/**
 * @file lv_port_disp.h
 *
 * LVGL display porting layer for the ATK-CNN647B board's RGB LCD path:
 * LTDC layer 0 → RGB565 framebuffer in HyperRAM (.EXTRAM at 0x90000000).
 *
 * Call AFTER rgblcd_init() — we read rgblcddev.pwidth/pheight, which the
 * BSP probes from the panel ID at runtime.
 */

#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#ifdef __cplusplus
extern "C" {
#endif

void lv_port_disp_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LV_PORT_DISP_H */
