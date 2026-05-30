#ifndef UI_GEOMETRY_H
#define UI_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

/* 像素↔物理量换算：纯算术，不依赖 lvgl。 */
float ui_geom_px_to_time(int slider_px, float time_scale, float time_offset);
float ui_geom_px_to_voltage(int slider_px, float v_scale, float v_offset);
float ui_geom_dx_to_freq(float dx_ms);

#ifdef __cplusplus
}
#endif

#endif /* UI_GEOMETRY_H */
