/**
 * @file lv_port_disp.h
 *
 * Project's LVGL display port. Bridges LVGL to the LTDC + DMA2D + HyperRAM
 * panel pipeline (see lv_port_disp.c).
 */
#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

/* Initialize the LVGL display driver. Call after rgblcd_init() and lv_init(). */
void lv_port_disp_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /* LV_PORT_DISP_H */
