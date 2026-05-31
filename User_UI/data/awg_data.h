#ifndef AWG_DATA_H
#define AWG_DATA_H

/* AWG 标量数据层：snapshot + version + lock。模式套用 osc_data。
 * 数据层不依赖 LVGL；枚举/常量沿用 common/ui_awg_helper.h（commit 12 前 helper
 * 仍是定义来源）。 */
#include "common/ui_awg_meta.h"
#include <stdint.h>
#include <stdbool.h>

/* AWG 标量状态快照 */
typedef struct {
    float              data[2][AWG_PARAM_COUNT];   /* freq/Vpp/offset */
    awg_wave_type_t wave_type[2];
    bool               ch_enabled[2];
    ui_channel_t    selected_channel;
    uint32_t           version;
} awg_state_t;

/* ---------- 生命周期与快照 ---------- */
void     awg_data_init_once(void);
void     awg_data_snapshot(awg_state_t *out);
uint32_t awg_data_get_version(void);

/* ---------- 标量 getter ---------- */
ui_channel_t    awg_data_get_selected_channel(void);
float              awg_data_get_data(ui_channel_t ch, awg_param_t idx);
awg_wave_type_t awg_data_get_wave_type(ui_channel_t ch);
bool               awg_data_get_ch_enabled(ui_channel_t ch);

/* ---------- setter（每次调用版本号自增） ---------- */
void awg_data_set_data(ui_channel_t ch, awg_param_t idx, float value);
void awg_data_set_wave_type(ui_channel_t ch, awg_wave_type_t wave_type);
void awg_data_set_ch_enabled(ui_channel_t ch, bool enabled);
void awg_data_set_selected_channel(ui_channel_t ch);

#endif /* AWG_DATA_H */
