#ifndef DWM_DATA_H
#define DWM_DATA_H

/* DWM（数字万用表）标量数据层：snapshot + version + lock。
 * 枚举/META 表沿用 common/ui_dwm_helper.h（commit 12 前 helper 仍是定义来源）。 */
#include "common/ui_dwm_meta.h"
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    float             data[DWM_MEAS_COUNT];
    dwm_meas_type_t type;
    bool              is_enabled;
    uint32_t          version;
} dwm_state_t;

void     dwm_data_init_once(void);
void     dwm_data_snapshot(dwm_state_t *out);
uint32_t dwm_data_get_version(void);

void dwm_data_set_value(dwm_meas_type_t type, float value);
void dwm_data_set_type(dwm_meas_type_t type);
void dwm_data_set_enabled(bool enabled);

#endif /* DWM_DATA_H */
