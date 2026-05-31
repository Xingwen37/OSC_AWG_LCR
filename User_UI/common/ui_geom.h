#ifndef UI_GEOM_H
#define UI_GEOM_H

/* 几何换算：像素 ↔ 物理量。无状态、纯算术，不依赖 LVGL。
 * 所有依赖（时基/电压档/偏置）通过参数传入，便于单测与跨层复用。 */

/* 滑块像素 → 时间（ms）：以波形区中心为 0，左右各 5 格 */
float ui_geom_px_to_time(int slider_px, float time_scale, float time_offset);

/* 滑块像素 → 电压（V）：以波形区中心为 0，上下各 5 格 */
float ui_geom_px_to_voltage(int slider_px, float v_scale, float v_offset);

/* 时间差 dX（ms） → 频率（Hz） */
float ui_geom_dx_to_freq(float dx_ms);

#endif /* UI_GEOM_H */
