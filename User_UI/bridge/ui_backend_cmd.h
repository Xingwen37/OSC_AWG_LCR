#ifndef UI_BACKEND_CMD_H
#define UI_BACKEND_CMD_H

#include "bridge/ui_backend_status.h"
#include "common/ui_conf.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    UI_BACKEND_DOMAIN_NONE = 0,
    UI_BACKEND_DOMAIN_OSC,
    UI_BACKEND_DOMAIN_AWG,
    UI_BACKEND_DOMAIN_LCR
} ui_backend_domain_t;

typedef enum {
    UI_BACKEND_CMD_NONE = 0,

    UI_BACKEND_CMD_OSC_SET_RUNNING,
    UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE,
    UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE,
    UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE,
    UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL,
    UI_BACKEND_CMD_OSC_SET_TIME_SCALE,
    UI_BACKEND_CMD_OSC_SET_TIME_OFFSET,
    UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE,
    UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET,
    UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED,
    UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED,
    UI_BACKEND_CMD_OSC_SET_COUPLING,
    UI_BACKEND_CMD_OSC_SET_INPUT_RANGE,
    UI_BACKEND_CMD_OSC_SET_ACQUIRE_MODE,
    UI_BACKEND_CMD_OSC_SET_MEAS_TYPES,
    UI_BACKEND_CMD_OSC_SINGLE,
    UI_BACKEND_CMD_OSC_AUTO,
    UI_BACKEND_CMD_OSC_DEFAULT,
    UI_BACKEND_CMD_OSC_CLEAR,

    UI_BACKEND_CMD_AWG_SET_PARAM,
    UI_BACKEND_CMD_AWG_SET_WAVE_TYPE,
    UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED,

    UI_BACKEND_CMD_LCR_SET_PRIMARY,
    UI_BACKEND_CMD_LCR_SET_TEST_FREQ,
    UI_BACKEND_CMD_LCR_SET_TEST_LEVEL,
    UI_BACKEND_CMD_LCR_SET_EQUIV,
    UI_BACKEND_CMD_LCR_SET_CONDITION_MODE,
    UI_BACKEND_CMD_LCR_SET_RANGE_MODE,
    UI_BACKEND_CMD_LCR_SET_ENABLED,
    UI_BACKEND_CMD_LCR_DEFAULT,
    UI_BACKEND_CMD_LCR_OPEN_CAL,
    UI_BACKEND_CMD_LCR_SHORT_CAL
} ui_backend_cmd_type_t;

typedef struct {
    uint32_t seq;
    ui_backend_domain_t domain;
    ui_backend_cmd_type_t type;
    ui_channel_t channel;
    uint16_t param_id;
    int32_t value_i32;
    uint32_t value_u32;
    float value_f32;
    uint32_t timestamp_ms;
} ui_backend_cmd_t;

void ui_backend_cmd_init(void);
ui_backend_result_t ui_backend_cmd_submit(ui_backend_cmd_t *cmd);
bool ui_backend_cmd_pop(ui_backend_cmd_t *out);
uint32_t ui_backend_cmd_pending_count(void);
uint32_t ui_backend_cmd_dropped_count(void);

ui_backend_result_t ui_backend_cmd_ack(uint32_t seq, float actual_value, int32_t backend_code);
ui_backend_result_t ui_backend_cmd_reject(uint32_t seq, ui_backend_result_t reason, int32_t backend_code);
uint32_t ui_backend_cmd_mark_timeouts(uint32_t now_ms, uint32_t timeout_ms);
bool ui_backend_cmd_discard_queued(uint32_t seq);
bool ui_backend_cmd_status(uint32_t seq, ui_backend_cmd_status_t *out);
bool ui_backend_cmd_latest_status(ui_backend_domain_t domain,
                                  ui_backend_cmd_type_t type,
                                  ui_channel_t channel,
                                  uint16_t param_id,
                                  ui_backend_cmd_status_t *out);

ui_backend_result_t ui_backend_cmd_submit_value(ui_backend_domain_t domain,
                                                ui_backend_cmd_type_t type,
                                                ui_channel_t channel,
                                                uint16_t param_id,
                                                float value_f32,
                                                int32_t value_i32,
                                                uint32_t value_u32);
ui_backend_result_t ui_backend_cmd_submit_value_tracked(ui_backend_domain_t domain,
                                                        ui_backend_cmd_type_t type,
                                                        ui_channel_t channel,
                                                        uint16_t param_id,
                                                        float value_f32,
                                                        int32_t value_i32,
                                                        uint32_t value_u32,
                                                        uint32_t *seq_out);

#endif /* UI_BACKEND_CMD_H */
