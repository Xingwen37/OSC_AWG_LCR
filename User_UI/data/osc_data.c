#include "data/osc_data.h"
#include "data/ui_sync.h"

static osc_state_t s_state;
static bool        s_inited = false;

/* 字段分组版本号。view 端按相关组订阅，避免无关字段变化触发全员重算。
 * osc_state_t.version 字段保留但不再维护，以保持快照结构体内存布局不变。 */
static uint32_t s_group_version[OSC_GROUP_COUNT] = {0};

/* 波形 SPSC 双缓冲：生产者写 back，commit 时与 front 换页；消费者读 front。 */
static uint8_t  s_wave_buf_a[UI_CH_COUNT][OSC_TEST_DATA_LEN];
static uint8_t  s_wave_buf_b[UI_CH_COUNT][OSC_TEST_DATA_LEN];
static uint8_t *s_wave_back[UI_CH_COUNT];
static uint8_t *s_wave_front[UI_CH_COUNT];
static uint32_t s_wave_front_len[UI_CH_COUNT];
static uint32_t s_wave_version = 0;

void osc_data_init_once(void)
{
    if (s_inited) return;
    s_inited = true;

    /* 套用原 init_osc_helper() 的默认值 */
    s_state.time_scale  = 1.0f;
    s_state.time_offset = 0.0f;
    s_state.display_window_enabled = false;
    s_state.display_window_start = 0U;
    s_state.display_window_len = 0U;
    s_state.display_window_time_scale = s_state.time_scale;
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        s_state.voltage_scale[ch]  = 1.0f;
        s_state.voltage_offset[ch] = 0.0f;
        s_state.waveform_enabled[ch] = true;
        s_state.coupling[ch] = OSC_COUPLING_DC;
        s_state.probe_x10[ch] = false;
        s_state.trigger_level[ch] = 0.0f;
    }
    s_state.selected_channel = UI_CH_1;
    s_state.is_running = false;
    s_state.acq_status = OSC_ACQ_STATUS_READY;
    s_state.acquire_mode = OSC_ACQUIRE_NORMAL;
    s_state.trigger_mode = OSC_TRIGGER_MODE_AUTO;
    s_state.trigger_source = OSC_TRIGGER_SOURCE_CH1;
    s_state.trigger_slope = OSC_TRIGGER_SLOPE_RISING;
    s_state.version = 1;

    for (int g = 0; g < OSC_GROUP_COUNT; g++) s_group_version[g] = 1;

    /* 双缓冲初始指向 */
    for (int ch = 0; ch < UI_CH_COUNT; ch++) {
        s_wave_back[ch]      = s_wave_buf_a[ch];
        s_wave_front[ch]     = s_wave_buf_b[ch];
        s_wave_front_len[ch] = 0;
    }
}

void osc_data_snapshot(osc_state_t *out)
{
    UI_LOCK();
    *out = s_state;
    UI_UNLOCK();
}

uint32_t osc_data_get_group_version(osc_group_t group)
{
    if (group >= OSC_GROUP_COUNT) return 0;
    return UI_ATOMIC_LOAD(&s_group_version[group]);
}

/* ---------- 标量 getter（单字段，短锁读，越界返回安全默认） ---------- */
ui_channel_t osc_data_get_selected_channel(void)
{
    ui_channel_t v; UI_LOCK(); v = s_state.selected_channel; UI_UNLOCK(); return v;
}

float osc_data_get_meas_value(ui_channel_t ch, int data_index)
{
    if (ch >= UI_CH_COUNT || data_index >= OSC_MEAS_BTN_COUNT) return 0.0f;
    float v; UI_LOCK(); v = s_state.meas_value[ch][data_index]; UI_UNLOCK(); return v;
}

uint16_t osc_data_get_meas_types(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return 0;
    uint16_t v; UI_LOCK(); v = s_state.meas_types[ch]; UI_UNLOCK(); return v;
}

bool osc_data_get_ch_enabled(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return false;
    bool v; UI_LOCK(); v = s_state.ch_enabled[ch]; UI_UNLOCK(); return v;
}

bool osc_data_get_meas_modal_enabled(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return false;
    bool v; UI_LOCK(); v = s_state.meas_modal_enabled[ch]; UI_UNLOCK(); return v;
}

float osc_data_get_cursor_value(ui_channel_t ch, osc_cursor_data_t index)
{
    if (ch >= UI_CH_COUNT || index >= OSC_CURSOR_DATA_COUNT) return 0.0f;
    float v; UI_LOCK(); v = s_state.cursor_value[ch][index]; UI_UNLOCK(); return v;
}

bool osc_data_get_cursor_enabled(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return false;
    bool v; UI_LOCK(); v = s_state.cursor_enabled[ch]; UI_UNLOCK(); return v;
}

osc_axis_t osc_data_get_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index)
{
    if (ch >= UI_CH_COUNT || cursor_index >= OSC_CURSOR_COUNT) return OSC_AXIS_X;
    osc_axis_t v; UI_LOCK(); v = s_state.cursor_axis[ch][cursor_index]; UI_UNLOCK(); return v;
}

float osc_data_get_time_scale(void)
{
    float v; UI_LOCK(); v = s_state.time_scale; UI_UNLOCK(); return v;
}

float osc_data_get_time_offset(void)
{
    float v; UI_LOCK(); v = s_state.time_offset; UI_UNLOCK(); return v;
}

float osc_data_get_voltage_scale(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return 1.0f;
    float v; UI_LOCK(); v = s_state.voltage_scale[ch]; UI_UNLOCK(); return v;
}

float osc_data_get_voltage_offset(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return 0.0f;
    float v; UI_LOCK(); v = s_state.voltage_offset[ch]; UI_UNLOCK(); return v;
}

bool osc_data_get_waveform_enabled(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return false;
    bool v; UI_LOCK(); v = s_state.waveform_enabled[ch]; UI_UNLOCK(); return v;
}

bool osc_data_get_running(void)
{
    bool v; UI_LOCK(); v = s_state.is_running; UI_UNLOCK(); return v;
}

osc_acq_status_t osc_data_get_acq_status(void)
{
    osc_acq_status_t v; UI_LOCK(); v = s_state.acq_status; UI_UNLOCK(); return v;
}

osc_coupling_t osc_data_get_coupling(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return OSC_COUPLING_DC;
    osc_coupling_t v; UI_LOCK(); v = s_state.coupling[ch]; UI_UNLOCK(); return v;
}

bool osc_data_get_probe_x10(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return false;
    bool v; UI_LOCK(); v = s_state.probe_x10[ch]; UI_UNLOCK(); return v;
}

osc_acquire_mode_t osc_data_get_acquire_mode(void)
{
    osc_acquire_mode_t v; UI_LOCK(); v = s_state.acquire_mode; UI_UNLOCK(); return v;
}

osc_trigger_mode_t osc_data_get_trigger_mode(void)
{
    osc_trigger_mode_t v; UI_LOCK(); v = s_state.trigger_mode; UI_UNLOCK(); return v;
}

osc_trigger_source_t osc_data_get_trigger_source(void)
{
    osc_trigger_source_t v; UI_LOCK(); v = s_state.trigger_source; UI_UNLOCK(); return v;
}

osc_trigger_slope_t osc_data_get_trigger_slope(void)
{
    osc_trigger_slope_t v; UI_LOCK(); v = s_state.trigger_slope; UI_UNLOCK(); return v;
}

float osc_data_get_trigger_level(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return 0.0f;
    float v; UI_LOCK(); v = s_state.trigger_level[ch]; UI_UNLOCK(); return v;
}

/* ---------- 测量栏 setter ---------- */
void osc_data_set_meas_value(ui_channel_t ch, int data_index, float value)
{
    if (ch >= UI_CH_COUNT || data_index >= OSC_MEAS_BTN_COUNT) return;
    UI_LOCK();
    if (s_state.meas_value[ch][data_index] == value) { UI_UNLOCK(); return; }
    s_state.meas_value[ch][data_index] = value;
    s_group_version[OSC_GROUP_MEAS]++;
    UI_UNLOCK();
}

void osc_data_set_meas_types(ui_channel_t ch, uint16_t meas_types)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.meas_types[ch] == meas_types) { UI_UNLOCK(); return; }
    s_state.meas_types[ch] = meas_types;
    s_group_version[OSC_GROUP_MEAS]++;
    UI_UNLOCK();
}

void osc_data_set_ch_enabled(ui_channel_t ch, bool enabled)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.ch_enabled[ch] == enabled) { UI_UNLOCK(); return; }
    s_state.ch_enabled[ch] = enabled;
    s_group_version[OSC_GROUP_MEAS]++;
    UI_UNLOCK();
}

void osc_data_set_meas_modal_enabled(ui_channel_t ch, bool enabled)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.meas_modal_enabled[ch] == enabled) { UI_UNLOCK(); return; }
    s_state.meas_modal_enabled[ch] = enabled;
    s_group_version[OSC_GROUP_MEAS]++;
    UI_UNLOCK();
}

/* ---------- 光标 setter ---------- */
void osc_data_set_cursor_value(ui_channel_t ch, osc_cursor_data_t index, float value)
{
    if (ch >= UI_CH_COUNT || index >= OSC_CURSOR_DATA_COUNT) return;
    UI_LOCK();
    if (s_state.cursor_value[ch][index] == value) { UI_UNLOCK(); return; }
    s_state.cursor_value[ch][index] = value;
    s_group_version[OSC_GROUP_CURSOR]++;
    UI_UNLOCK();
}

void osc_data_set_cursor_axis(ui_channel_t ch, osc_cursor_t cursor_index, osc_axis_t axis)
{
    if (ch >= UI_CH_COUNT || cursor_index >= OSC_CURSOR_COUNT) return;
    UI_LOCK();
    if (s_state.cursor_axis[ch][cursor_index] == axis) { UI_UNLOCK(); return; }
    s_state.cursor_axis[ch][cursor_index] = axis;
    s_group_version[OSC_GROUP_CURSOR]++;
    UI_UNLOCK();
}

void osc_data_set_cursor_enabled(ui_channel_t ch, bool enabled)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.cursor_enabled[ch] == enabled) { UI_UNLOCK(); return; }
    s_state.cursor_enabled[ch] = enabled;
    s_group_version[OSC_GROUP_CURSOR]++;
    UI_UNLOCK();
}

/* ---------- 波形标量参数 setter ---------- */
void osc_data_set_time_scale(float scale)
{
    UI_LOCK();
    if (s_state.time_scale == scale &&
        (!s_state.display_window_enabled || s_state.display_window_time_scale == scale))
    {
        UI_UNLOCK();
        return;
    }
    s_state.time_scale = scale;
    s_state.display_window_time_scale = scale;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_time_offset(float offset)
{
    UI_LOCK();
    if (s_state.time_offset == offset) { UI_UNLOCK(); return; }
    s_state.time_offset = offset;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_voltage_scale(ui_channel_t ch, float scale)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.voltage_scale[ch] == scale) { UI_UNLOCK(); return; }
    s_state.voltage_scale[ch] = scale;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_voltage_offset(ui_channel_t ch, float offset)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.voltage_offset[ch] == offset) { UI_UNLOCK(); return; }
    s_state.voltage_offset[ch] = offset;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_waveform_enabled(ui_channel_t ch, bool enabled)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.waveform_enabled[ch] == enabled) { UI_UNLOCK(); return; }
    s_state.waveform_enabled[ch] = enabled;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_running(bool running)
{
    UI_LOCK();
    if (s_state.is_running == running) { UI_UNLOCK(); return; }
    s_state.is_running = running;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_display_window(uint32_t start, uint32_t len, float time_scale)
{
    UI_LOCK();
    s_state.display_window_enabled = len > 1U;
    s_state.display_window_start = start;
    s_state.display_window_len = len;
    s_state.display_window_time_scale = time_scale;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_clear_display_window(void)
{
    UI_LOCK();
    if (!s_state.display_window_enabled) { UI_UNLOCK(); return; }
    s_state.display_window_enabled = false;
    s_state.display_window_start = 0U;
    s_state.display_window_len = 0U;
    s_state.display_window_time_scale = s_state.time_scale;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    UI_UNLOCK();
}

void osc_data_set_acq_status(osc_acq_status_t status)
{
    if (status > OSC_ACQ_STATUS_FAILED) return;
    UI_LOCK();
    if (s_state.acq_status == status) { UI_UNLOCK(); return; }
    s_state.acq_status = status;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_coupling(ui_channel_t ch, osc_coupling_t coupling)
{
    if (ch >= UI_CH_COUNT || coupling >= OSC_COUPLING_COUNT) return;
    UI_LOCK();
    if (s_state.coupling[ch] == coupling) { UI_UNLOCK(); return; }
    s_state.coupling[ch] = coupling;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_probe_x10(ui_channel_t ch, bool x10)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.probe_x10[ch] == x10) { UI_UNLOCK(); return; }
    s_state.probe_x10[ch] = x10;
    s_group_version[OSC_GROUP_WAVE_PARAM]++;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_acquire_mode(osc_acquire_mode_t mode)
{
    if (mode >= OSC_ACQUIRE_COUNT) return;
    UI_LOCK();
    if (s_state.acquire_mode == mode) { UI_UNLOCK(); return; }
    s_state.acquire_mode = mode;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_trigger_mode(osc_trigger_mode_t mode)
{
    if (mode >= OSC_TRIGGER_MODE_COUNT) return;
    UI_LOCK();
    if (s_state.trigger_mode == mode) { UI_UNLOCK(); return; }
    s_state.trigger_mode = mode;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_trigger_source(osc_trigger_source_t source)
{
    if (source >= OSC_TRIGGER_SOURCE_COUNT) return;
    UI_LOCK();
    if (s_state.trigger_source == source) { UI_UNLOCK(); return; }
    s_state.trigger_source = source;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_trigger_slope(osc_trigger_slope_t slope)
{
    if (slope >= OSC_TRIGGER_SLOPE_COUNT) return;
    UI_LOCK();
    if (s_state.trigger_slope == slope) { UI_UNLOCK(); return; }
    s_state.trigger_slope = slope;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

void osc_data_set_trigger_level(ui_channel_t ch, float level)
{
    if (ch >= UI_CH_COUNT) return;
    UI_LOCK();
    if (s_state.trigger_level[ch] == level) { UI_UNLOCK(); return; }
    s_state.trigger_level[ch] = level;
    s_group_version[OSC_GROUP_TOOLBAR]++;
    UI_UNLOCK();
}

/* ---------- 通道选择 setter ---------- */
void osc_data_set_selected_channel(ui_channel_t channel)
{
    UI_LOCK();
    if (s_state.selected_channel == channel) { UI_UNLOCK(); return; }
    s_state.selected_channel = channel;
    s_group_version[OSC_GROUP_SELECTION]++;
    UI_UNLOCK();
}

/* ---------- 波形双缓冲（SPSC） ---------- */
uint8_t *osc_data_waveform_back_buffer(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT) return NULL;
    return s_wave_back[ch];  /* 生产者独占，无需锁 */
}

void osc_data_waveform_commit(ui_channel_t ch, uint32_t len)
{
    if (ch >= UI_CH_COUNT) return;
    if (len > OSC_TEST_DATA_LEN) len = OSC_TEST_DATA_LEN;

    UI_LOCK();
    uint8_t *tmp        = s_wave_front[ch];
    s_wave_front[ch]    = s_wave_back[ch];
    s_wave_back[ch]     = tmp;
    s_wave_front_len[ch] = len;
    UI_UNLOCK();

    UI_ATOMIC_ADD(&s_wave_version, 1);
}

void osc_data_waveform_acquire(ui_channel_t ch, const uint8_t **out, uint32_t *out_len)
{
    if (ch >= UI_CH_COUNT) { *out = NULL; *out_len = 0; return; }
    UI_LOCK();
    *out     = s_wave_front[ch];
    *out_len = s_wave_front_len[ch];
    UI_UNLOCK();
}

uint32_t osc_data_waveform_version(void)
{
    return UI_ATOMIC_LOAD(&s_wave_version);
}


