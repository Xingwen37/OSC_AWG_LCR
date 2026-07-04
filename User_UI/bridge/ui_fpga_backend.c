#include "bridge/ui_fpga_backend.h"

#include "ac7100b_ad_da_regs.h"
#include "ad9708.h"
#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "data/awg_data.h"
#include "data/osc_data.h"
#include "main.h"
#include <stdbool.h>
#include <string.h>

#define UI_FPGA_SCOPE_DEPTH          512UL
#define UI_FPGA_SCOPE_BLOCK_POINTS   128UL
#define UI_FPGA_SCOPE_BLOCK_RETRIES  3UL
#define UI_FPGA_SCOPE_DECIMATION_MIN 1UL
#define UI_FPGA_SCOPE_DECIMATION_MAX 65535UL
#define UI_FPGA_SCOPE_DEFAULT_TIME_SCALE 0.00001f
#define UI_FPGA_SCOPE_PRETRIGGER     0UL
#define UI_FPGA_SCOPE_TIMEOUT_MS     1000UL
#define UI_FPGA_RUN_TIMEOUT_MS       200UL
#define UI_FPGA_RUN_FRAME_PERIOD_MS  125UL
#define UI_FPGA_CMD_TIMEOUT_MS       60000UL
#define UI_FPGA_IDLE_SLEEP_TICKS     2UL
#define UI_FPGA_BUSY_SLEEP_TICKS     1UL
#define UI_FPGA_AWG_DEFAULT_FREQ_HZ  10000UL
#define UI_FPGA_AWG_AMPLITUDE_CODE   255U
#define UI_FPGA_AWG_OFFSET_CODE      128U
#define UI_FPGA_ADC_DEBUG_PHASE_A    1UL
#define UI_FPGA_ADC_DEBUG_PHASE_B    1UL

enum {
    UI_FPGA_ERR_NONE = 0,
    UI_FPGA_ERR_INIT_BUS = 0x1001,
    UI_FPGA_ERR_ID = 0x1002,
    UI_FPGA_ERR_VERSION = 0x1003,
    UI_FPGA_ERR_CLOCK = 0x1004,
    UI_FPGA_ERR_INVALID_CMD = 0x2001,
    UI_FPGA_ERR_INVALID_ARG = 0x2002,
    UI_FPGA_ERR_UNSUPPORTED = 0x2003,
    UI_FPGA_ERR_SPI = 0x3001,
    UI_FPGA_ERR_SCOPE_TIMEOUT = 0x4001,
    UI_FPGA_ERR_SCOPE_OVERFLOW = 0x4002,
    UI_FPGA_ERR_SCOPE_COUNT = 0x4003
};

typedef struct {
    ui_fpga_backend_config_t config;
    fpga_axil_channel_t awg_ch;
    fpga_axil_channel_t osc_ch;
    bool awg_ready;
    bool osc_ready;
    bool osc_run_enabled;
    uint32_t awg_freq_hz[UI_CH_COUNT];
    awg_wave_type_t awg_wave[UI_CH_COUNT];
    bool awg_enabled[UI_CH_COUNT];
    uint32_t osc_trigger_cfg;
    osc_trigger_source_t osc_trigger_source;
    osc_trigger_slope_t osc_trigger_slope;
    osc_coupling_t osc_coupling[UI_CH_COUNT];
    bool osc_x1_range[UI_CH_COUNT];
    float osc_time_scale;
    uint32_t osc_decimation;
} ui_fpga_backend_context_t;

volatile uint32_t g_ui_fpga_backend_ticks;
volatile uint32_t g_ui_fpga_backend_status;
volatile uint32_t g_ui_fpga_backend_last_error;
volatile uint32_t g_ui_fpga_backend_last_hal_status;
volatile uint32_t g_ui_fpga_backend_last_cmd_seq;
volatile uint32_t g_ui_fpga_backend_last_reject_seq;
volatile uint32_t g_ui_fpga_backend_last_reject_error;
volatile uint32_t g_ui_fpga_backend_last_reject_scope_status;
volatile uint32_t g_ui_fpga_backend_last_reject_scope_count;
volatile uint32_t g_ui_fpga_backend_last_reject_single_ms;
volatile uint32_t g_ui_fpga_backend_last_scope_status;
volatile uint32_t g_ui_fpga_backend_last_scope_count;
volatile int32_t g_ui_fpga_backend_last_a_min;
volatile int32_t g_ui_fpga_backend_last_a_max;
volatile int32_t g_ui_fpga_backend_last_b_min;
volatile int32_t g_ui_fpga_backend_last_b_max;
volatile uint32_t g_ui_fpga_backend_last_single_ms;
volatile uint32_t g_ui_fpga_backend_last_stats_a_raw;
volatile uint32_t g_ui_fpga_backend_last_stats_b_raw;
volatile int32_t g_ui_fpga_backend_last_stats_a_min;
volatile int32_t g_ui_fpga_backend_last_stats_a_max;
volatile int32_t g_ui_fpga_backend_last_stats_a_last;
volatile int32_t g_ui_fpga_backend_last_stats_b_min;
volatile int32_t g_ui_fpga_backend_last_stats_b_max;
volatile int32_t g_ui_fpga_backend_last_stats_b_last;

static ui_fpga_backend_context_t s_backend;

static void sleep_ticks(ULONG ticks)
{
    tx_thread_sleep(ticks);
}

void ui_fpga_backend_config_default(ui_fpga_backend_config_t *config)
{
    if (config == NULL) return;
    config->default_bus = FPGA_AXIL_BUS_SPI4;
    config->awg_bus = FPGA_AXIL_BUS_SPI4;
    config->osc_bus = FPGA_AXIL_BUS_SPI4;
}

void ui_fpga_backend_set_config(const ui_fpga_backend_config_t *config)
{
    if (config == NULL) return;
    s_backend.config = *config;
    s_backend.awg_ready = false;
    s_backend.osc_ready = false;
}

static HAL_StatusTypeDef read32(fpga_axil_channel_t *ch, uint32_t offset, uint32_t *value)
{
    return fpga_axil_read32(ch, AC7100B_AD_DA_ADDR(offset), value);
}

static HAL_StatusTypeDef write32(fpga_axil_channel_t *ch, uint32_t offset, uint32_t value)
{
    return fpga_axil_write32(ch, AC7100B_AD_DA_ADDR(offset), value, 0x0FU);
}

static uint32_t clamp_u32(uint32_t value, uint32_t min_value, uint32_t max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static HAL_StatusTypeDef verify_identity(fpga_axil_channel_t *ch)
{
    uint32_t value;

    if (read32(ch, AC7100B_AD_DA_REG_ID, &value) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_ID;
        return HAL_ERROR;
    }
    if (value != AC7100B_AD_DA_ID_VALUE)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_ID;
        return HAL_ERROR;
    }

    if (read32(ch, AC7100B_AD_DA_REG_VERSION, &value) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_VERSION;
        return HAL_ERROR;
    }
    if (value != AC7100B_AD_DA_VERSION_VALUE)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_VERSION;
        return HAL_ERROR;
    }

    if (read32(ch, AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ, &value) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_CLOCK;
        return HAL_ERROR;
    }
    if (value != AC7100B_AD_DA_SAMPLE_CLOCK_100M)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_CLOCK;
        return HAL_ERROR;
    }

    return HAL_OK;
}

static HAL_StatusTypeDef init_channel(fpga_axil_channel_t *ch, fpga_axil_bus_id_t bus)
{
    if (fpga_axil_channel_init_bus(ch, bus, &g_ui_fpga_backend_last_hal_status) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INIT_BUS;
        return HAL_ERROR;
    }
    return verify_identity(ch);
}

static HAL_StatusTypeDef ensure_awg_ready(void)
{
    if (s_backend.awg_ready) return HAL_OK;
    if (init_channel(&s_backend.awg_ch, s_backend.config.awg_bus) != HAL_OK) return HAL_ERROR;
    s_backend.awg_ready = true;
    return HAL_OK;
}

static HAL_StatusTypeDef ensure_osc_ready(void)
{
    if (s_backend.osc_ready) return HAL_OK;
    if (init_channel(&s_backend.osc_ch, s_backend.config.osc_bus) != HAL_OK) return HAL_ERROR;
    s_backend.osc_ready = true;
    return HAL_OK;
}

static ad9708_waveform_t map_awg_wave(awg_wave_type_t wave, bool *supported)
{
    *supported = true;
    switch (wave)
    {
    case AWG_WAVE_SINE: return AD9708_WAVE_SINE;
    case AWG_WAVE_SQUARE: return AD9708_WAVE_SQUARE;
    case AWG_WAVE_TRIANGLE: return AD9708_WAVE_SAW;
    case AWG_WAVE_PULSE: return AD9708_WAVE_PULSE;
    default:
        *supported = false;
        return AD9708_WAVE_SINE;
    }
}

static HAL_StatusTypeDef write_awg_channel(ui_channel_t ch)
{
    ad9708_bus_t bus;
    ad9708_channel_config_t config;
    bool supported;

    if (ch >= UI_CH_COUNT) return HAL_ERROR;
    if (ensure_awg_ready() != HAL_OK) return HAL_ERROR;

    memset(&bus, 0, sizeof(bus));
    bus.axil = s_backend.awg_ch;
    bus.point_count[AD9708_CH1] = AD9708_POINTS_1024;
    bus.point_count[AD9708_CH2] = AD9708_POINTS_1024;

    memset(&config, 0, sizeof(config));
    config.waveform = map_awg_wave(s_backend.awg_wave[ch], &supported);
    if (!supported)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_UNSUPPORTED;
        return HAL_ERROR;
    }
    config.point_count = AD9708_POINTS_1024;
    config.amplitude = UI_FPGA_AWG_AMPLITUDE_CODE;
    config.offset = UI_FPGA_AWG_OFFSET_CODE;
    config.phase_offset = 0U;
    config.step_q16 = s_backend.awg_freq_hz[ch] == 0UL ?
                      UI_FPGA_AWG_DEFAULT_FREQ_HZ : s_backend.awg_freq_hz[ch];

    if (ad9708_configure_channel(&bus,
                                 ch == UI_CH_1 ? AD9708_CH1 : AD9708_CH2,
                                 &config) != HAL_OK)
    {
        s_backend.awg_ch = bus.axil;
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    s_backend.awg_ch = bus.axil;

    if (!s_backend.awg_enabled[ch])
    {
        uint32_t cfg_addr = ch == UI_CH_1 ? AC7100B_AD_DA_REG_DAC1_CFG :
                                            AC7100B_AD_DA_REG_DAC2_CFG;
        if (write32(&s_backend.awg_ch, cfg_addr,
                    AC7100B_DAC_CFG_VALUE(0U, UI_FPGA_AWG_AMPLITUDE_CODE,
                                          UI_FPGA_AWG_OFFSET_CODE)) != HAL_OK)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
            return HAL_ERROR;
        }
    }

    if (write32(&s_backend.awg_ch, AC7100B_AD_DA_REG_MODE, AC7100B_MODE_AWG) != HAL_OK ||
        write32(&s_backend.awg_ch, AC7100B_AD_DA_REG_CONTROL, AC7100B_CONTROL_ENABLE) != HAL_OK ||
        write32(&s_backend.awg_ch, AC7100B_AD_DA_REG_AWG_CONTROL,
                AC7100B_AWG_CONTROL_SYNC_START) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }

    return HAL_OK;
}

static HAL_StatusTypeDef handle_awg_command(const ui_backend_cmd_t *cmd, float *actual)
{
    ui_channel_t ch = cmd->channel;
    if (actual != NULL) *actual = cmd->value_f32;
    if (ch >= UI_CH_COUNT)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
        return HAL_ERROR;
    }

    switch (cmd->type)
    {
    case UI_BACKEND_CMD_AWG_SET_PARAM:
        if (cmd->param_id == AWG_PARAM_FREQ)
        {
            float hz = cmd->value_f32;
            if (hz < 1.0f || hz > 50000000.0f)
            {
                g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
                return HAL_ERROR;
            }
            s_backend.awg_freq_hz[ch] = (uint32_t)(hz + 0.5f);
            return write_awg_channel(ch);
        }
        if (cmd->param_id == AWG_PARAM_VPP || cmd->param_id == AWG_PARAM_OFFSET)
        {
            return HAL_OK;
        }
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_UNSUPPORTED;
        return HAL_ERROR;

    case UI_BACKEND_CMD_AWG_SET_WAVE_TYPE:
        if ((awg_wave_type_t)cmd->value_u32 >= AWG_WAVE_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        s_backend.awg_wave[ch] = (awg_wave_type_t)cmd->value_u32;
        return write_awg_channel(ch);

    case UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED:
        s_backend.awg_enabled[ch] = cmd->value_u32 != 0UL;
        return write_awg_channel(ch);

    default:
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_CMD;
        return HAL_ERROR;
    }
}

static uint32_t trigger_source_bits(void)
{
    return s_backend.osc_trigger_source == OSC_TRIGGER_SOURCE_CH2 ?
           AC7100B_SCOPE_TRIGGER_SOURCE_B : AC7100B_SCOPE_TRIGGER_SOURCE_A;
}

static uint32_t trigger_edge_bits(void)
{
    return s_backend.osc_trigger_slope == OSC_TRIGGER_SLOPE_FALLING ?
           AC7100B_SCOPE_TRIGGER_EDGE_FALLING : AC7100B_SCOPE_TRIGGER_EDGE_RISING;
}

static int32_t clamp_adc_code(float value)
{
    if (value < -128.0f) return -128;
    if (value > 127.0f) return 127;
    return (int32_t)(value >= 0.0f ? value + 0.5f : value - 0.5f);
}

static float osc_input_full_scale_volts(ui_channel_t ch)
{
    if (ch >= UI_CH_COUNT)
    {
        return 5.12f;
    }
    return s_backend.osc_x1_range[ch] ? 0.512f : 5.12f;
}

static int32_t trigger_voltage_to_code(ui_channel_t ch, float voltage)
{
    float full_scale = osc_input_full_scale_volts(ch);
    float code = voltage * (128.0f / full_scale);
    return clamp_adc_code(code);
}

static uint32_t build_trigger_cfg(void)
{
    return trigger_source_bits() |
           trigger_edge_bits() |
           AC7100B_SCOPE_TRIGGER_A_MODE_RAW |
           AC7100B_SCOPE_TRIGGER_B_MODE_RAW;
}

static uint32_t build_single_trigger_cfg(void)
{
    return AC7100B_SCOPE_TRIGGER_SOURCE_IMMEDIATE |
           trigger_edge_bits() |
           AC7100B_SCOPE_TRIGGER_A_MODE_RAW |
           AC7100B_SCOPE_TRIGGER_B_MODE_RAW;
}

static uint32_t build_adc_frontend(void)
{
    uint32_t value = 0UL;

    for (uint32_t ch = 0; ch < UI_CH_COUNT; ++ch)
    {
        uint32_t shift = ch * 2UL;
        if (s_backend.osc_coupling[ch] == OSC_COUPLING_DC)
        {
            value |= 1UL << shift;
        }
        if (s_backend.osc_x1_range[ch])
        {
            value |= 1UL << (shift + 1UL);
        }
    }
    return value;
}

static uint32_t build_adc_debug(void)
{
    return (UI_FPGA_ADC_DEBUG_PHASE_A & 0x1UL) |
           ((UI_FPGA_ADC_DEBUG_PHASE_B & 0x1UL) << 1U);
}

static HAL_StatusTypeDef write_adc_debug(void)
{
    if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
    if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_ADC_DEBUG,
                build_adc_debug()) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    return HAL_OK;
}

static HAL_StatusTypeDef write_adc_frontend(void)
{
    if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
    if (write_adc_debug() != HAL_OK)
    {
        return HAL_ERROR;
    }
    if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_ADC_FRONTEND,
                build_adc_frontend()) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    return HAL_OK;
}

static uint32_t osc_decimation_from_time_scale(float time_scale)
{
    float decimation_f;
    uint32_t decimation;

    if (time_scale <= 0.0f)
    {
        time_scale = UI_FPGA_SCOPE_DEFAULT_TIME_SCALE;
    }

    decimation_f = time_scale *
                   (((float)AC7100B_AD_DA_SAMPLE_CLOCK_100M * 10.0f) /
                    (float)UI_FPGA_SCOPE_DEPTH);
    if (decimation_f < (float)UI_FPGA_SCOPE_DECIMATION_MIN)
    {
        decimation_f = (float)UI_FPGA_SCOPE_DECIMATION_MIN;
    }
    if (decimation_f > (float)UI_FPGA_SCOPE_DECIMATION_MAX)
    {
        decimation_f = (float)UI_FPGA_SCOPE_DECIMATION_MAX;
    }

    decimation = (uint32_t)(decimation_f + 0.5f);
    return clamp_u32(decimation,
                     UI_FPGA_SCOPE_DECIMATION_MIN,
                     UI_FPGA_SCOPE_DECIMATION_MAX);
}

static HAL_StatusTypeDef write_trigger_cfg(void)
{
    if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
    s_backend.osc_trigger_cfg = build_trigger_cfg();
    if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_TRIGGER_CFG,
                s_backend.osc_trigger_cfg) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    return HAL_OK;
}

static uint8_t scope_sample_to_pixel(uint8_t raw)
{
    int8_t sample = (int8_t)raw;
    return (uint8_t)((int32_t)sample + 128);
}

static int32_t scope_sample_to_signed(uint8_t raw)
{
    return (int32_t)(int8_t)raw;
}

static void decode_scope_stats(uint32_t raw, volatile int32_t *min_value,
                               volatile int32_t *max_value,
                               volatile int32_t *last_value)
{
    *min_value = (int32_t)(int8_t)(raw & 0xFFUL);
    *max_value = (int32_t)(int8_t)((raw >> 8) & 0xFFUL);
    *last_value = (int32_t)(int8_t)((raw >> 16) & 0xFFUL);
}

static HAL_StatusTypeDef read_scope_waveforms(uint32_t depth)
{
    uint8_t *back_a = ui_backend_data_osc_waveform_back_buffer(UI_CH_1);
    uint8_t *back_b = ui_backend_data_osc_waveform_back_buffer(UI_CH_2);
    int32_t a_min = 127;
    int32_t a_max = -128;
    int32_t b_min = 127;
    int32_t b_max = -128;

    if (back_a == NULL || back_b == NULL)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
        return HAL_ERROR;
    }

    for (uint32_t offset = 0; offset < depth; offset += UI_FPGA_SCOPE_BLOCK_POINTS)
    {
        uint32_t block_count = depth - offset;
        if (block_count > UI_FPGA_SCOPE_BLOCK_POINTS)
        {
            block_count = UI_FPGA_SCOPE_BLOCK_POINTS;
        }
        HAL_StatusTypeDef block_status = HAL_ERROR;
        for (uint32_t attempt = 0; attempt < UI_FPGA_SCOPE_BLOCK_RETRIES; ++attempt)
        {
            block_status = fpga_axil_scope_read_block(&s_backend.osc_ch,
                                                      AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_READ_ADDRESS),
                                                      AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_READ_DATA_A),
                                                      AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_SCOPE_READ_DATA_B),
                                                      offset,
                                                      block_count,
                                                      &back_a[offset],
                                                      &back_b[offset]);
            if (block_status == HAL_OK)
            {
                break;
            }
            sleep_ticks(UI_FPGA_BUSY_SLEEP_TICKS);
        }
        if (block_status != HAL_OK)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
            return HAL_ERROR;
        }
    }

    for (uint32_t i = 0; i < depth; i++)
    {
        uint8_t a_raw = back_a[i];
        uint8_t b_raw = back_b[i];
        int32_t a_sample = scope_sample_to_signed(a_raw);
        int32_t b_sample = scope_sample_to_signed(b_raw);
        if (a_sample < a_min) a_min = a_sample;
        if (a_sample > a_max) a_max = a_sample;
        if (b_sample < b_min) b_min = b_sample;
        if (b_sample > b_max) b_max = b_sample;
        back_a[i] = scope_sample_to_pixel(a_raw);
        back_b[i] = scope_sample_to_pixel(b_raw);
    }

    g_ui_fpga_backend_last_a_min = a_min;
    g_ui_fpga_backend_last_a_max = a_max;
    g_ui_fpga_backend_last_b_min = b_min;
    g_ui_fpga_backend_last_b_max = b_max;

    ui_backend_data_osc_waveform_commit(UI_CH_1, depth);
    ui_backend_data_osc_waveform_commit(UI_CH_2, depth);
    return HAL_OK;
}

static HAL_StatusTypeDef run_scope_capture(bool force_trigger, uint32_t timeout_ms)
{
    uint32_t start;
    uint32_t single_start;
    uint32_t status = 0UL;
    uint32_t count;
    int32_t trig_a = trigger_voltage_to_code(UI_CH_1,
                                             osc_data_get_trigger_level(UI_CH_1));
    int32_t trig_b = trigger_voltage_to_code(UI_CH_2,
                                             osc_data_get_trigger_level(UI_CH_2));

    if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
    single_start = HAL_GetTick();

    if (write_adc_debug() != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_ADC_FRONTEND,
                build_adc_frontend()) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_MODE, AC7100B_MODE_AWG) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_CONTROL, AC7100B_CONTROL_ENABLE) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CONTROL, AC7100B_SCOPE_CONTROL_CLEAR) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_A_DECIMATION, s_backend.osc_decimation) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_B_DECIMATION, s_backend.osc_decimation) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_TRIGGER_CFG,
                force_trigger ? build_single_trigger_cfg() : build_trigger_cfg()) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_A_TRIGGER_LEVEL, (uint32_t)trig_a) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_B_TRIGGER_LEVEL, (uint32_t)trig_b) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_PRETRIGGER, UI_FPGA_SCOPE_PRETRIGGER) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CAPTURE_DEPTH, UI_FPGA_SCOPE_DEPTH) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CONTROL,
                AC7100B_SCOPE_CONTROL_SINGLE |
                (force_trigger ? AC7100B_SCOPE_CONTROL_FORCE_TRIGGER : 0UL)) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }

    start = HAL_GetTick();
    do
    {
        if (read32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_STATUS, &status) != HAL_OK)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
            return HAL_ERROR;
        }
        if ((status & AC7100B_SCOPE_STATUS_DONE) != 0UL) break;
        sleep_ticks(UI_FPGA_BUSY_SLEEP_TICKS);
    } while ((HAL_GetTick() - start) < timeout_ms);

    g_ui_fpga_backend_last_scope_status = status;

    if ((status & AC7100B_SCOPE_STATUS_DONE) == 0UL)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SCOPE_TIMEOUT;
        return HAL_TIMEOUT;
    }
    if ((status & AC7100B_SCOPE_STATUS_OVERFLOW) != 0UL)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SCOPE_OVERFLOW;
        return HAL_ERROR;
    }

    count = AC7100B_SCOPE_STATUS_WRITE_COUNT(status);
    g_ui_fpga_backend_last_scope_count = count;
    if (count < UI_FPGA_SCOPE_DEPTH)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SCOPE_COUNT;
        return HAL_ERROR;
    }

    if (read32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_STATS_A,
               (uint32_t *)&g_ui_fpga_backend_last_stats_a_raw) != HAL_OK ||
        read32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_STATS_B,
               (uint32_t *)&g_ui_fpga_backend_last_stats_b_raw) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    decode_scope_stats(g_ui_fpga_backend_last_stats_a_raw,
                       &g_ui_fpga_backend_last_stats_a_min,
                       &g_ui_fpga_backend_last_stats_a_max,
                       &g_ui_fpga_backend_last_stats_a_last);
    decode_scope_stats(g_ui_fpga_backend_last_stats_b_raw,
                       &g_ui_fpga_backend_last_stats_b_min,
                       &g_ui_fpga_backend_last_stats_b_max,
                       &g_ui_fpga_backend_last_stats_b_last);

    if (read_scope_waveforms(UI_FPGA_SCOPE_DEPTH) != HAL_OK)
    {
        return HAL_ERROR;
    }

    g_ui_fpga_backend_last_single_ms = HAL_GetTick() - single_start;
    return HAL_OK;
}

static HAL_StatusTypeDef run_scope_single(void)
{
    return run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS);
}

static HAL_StatusTypeDef run_scope_continuous_frame(void)
{
    return run_scope_capture(false, UI_FPGA_RUN_TIMEOUT_MS);
}

static HAL_StatusTypeDef clear_scope(void)
{
    uint8_t *back_a;
    uint8_t *back_b;

    s_backend.osc_run_enabled = false;
    ui_backend_data_set_osc_running(false);
    if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
    if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CONTROL,
                AC7100B_SCOPE_CONTROL_CLEAR) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }

    back_a = ui_backend_data_osc_waveform_back_buffer(UI_CH_1);
    back_b = ui_backend_data_osc_waveform_back_buffer(UI_CH_2);
    if (back_a != NULL && back_b != NULL)
    {
        memset(back_a, 128, UI_FPGA_SCOPE_DEPTH);
        memset(back_b, 128, UI_FPGA_SCOPE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_1, UI_FPGA_SCOPE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_2, UI_FPGA_SCOPE_DEPTH);
    }
    ui_backend_data_set_osc_running(false);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
    return HAL_OK;
}

static void stop_scope_run(void)
{
    s_backend.osc_run_enabled = false;
    ui_backend_data_set_osc_running(false);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
    if (s_backend.osc_ready)
    {
        if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CONTROL,
                    AC7100B_SCOPE_CONTROL_STOP) != HAL_OK)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
            s_backend.osc_ready = false;
        }
    }
}

static HAL_StatusTypeDef handle_osc_command(const ui_backend_cmd_t *cmd, float *actual)
{
    if (actual != NULL) *actual = cmd->value_f32;

    switch (cmd->type)
    {
    case UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE:
        if (cmd->value_u32 >= OSC_TRIGGER_SOURCE_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        s_backend.osc_trigger_source = (osc_trigger_source_t)cmd->value_u32;
        return write_trigger_cfg();

    case UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE:
        if (cmd->value_u32 >= OSC_TRIGGER_SLOPE_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        s_backend.osc_trigger_slope = (osc_trigger_slope_t)cmd->value_u32;
        return write_trigger_cfg();

    case UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL:
        if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
        if (cmd->channel == UI_CH_2)
        {
            int32_t code_b = trigger_voltage_to_code(UI_CH_2, cmd->value_f32);
            if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_B_TRIGGER_LEVEL,
                        (uint32_t)code_b) != HAL_OK)
            {
                g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
                return HAL_ERROR;
            }
        }
        else
        {
            int32_t code_a = trigger_voltage_to_code(UI_CH_1, cmd->value_f32);
            if (write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_A_TRIGGER_LEVEL,
                        (uint32_t)code_a) != HAL_OK)
            {
                g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
                return HAL_ERROR;
            }
        }
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_SET_COUPLING:
        if (cmd->channel >= UI_CH_COUNT || cmd->value_u32 > OSC_COUPLING_AC)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_UNSUPPORTED;
            return HAL_ERROR;
        }
        s_backend.osc_coupling[cmd->channel] = (osc_coupling_t)cmd->value_u32;
        return write_adc_frontend();

    case UI_BACKEND_CMD_OSC_SET_INPUT_RANGE:
        if (cmd->channel >= UI_CH_COUNT ||
            (cmd->value_u32 != 1UL && cmd->value_u32 != 10UL))
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        s_backend.osc_x1_range[cmd->channel] = cmd->value_u32 == 1UL;
        return write_adc_frontend();

    case UI_BACKEND_CMD_OSC_SET_TIME_SCALE:
        if (cmd->value_f32 <= 0.0f)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        s_backend.osc_time_scale = cmd->value_f32;
        s_backend.osc_decimation = osc_decimation_from_time_scale(cmd->value_f32);
        ui_backend_data_set_osc_time_scale(s_backend.osc_time_scale);
        if (actual != NULL) *actual = s_backend.osc_time_scale;
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_SINGLE:
        if (s_backend.osc_run_enabled)
        {
            stop_scope_run();
        }
        ui_backend_data_set_osc_running(true);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        if (run_scope_single() != HAL_OK)
        {
            ui_backend_data_set_osc_running(false);
            ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
            return HAL_ERROR;
        }
        ui_backend_data_set_osc_running(false);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_CLEAR:
        return clear_scope();

    case UI_BACKEND_CMD_OSC_SET_RUNNING:
        if (cmd->value_u32 != 0UL)
        {
            if (ensure_osc_ready() != HAL_OK) return HAL_ERROR;
            s_backend.osc_run_enabled = true;
            ui_backend_data_set_osc_running(true);
            ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        }
        else
        {
            stop_scope_run();
        }
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_AUTO:
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_DEFAULT:
        stop_scope_run();
        return HAL_OK;

    case UI_BACKEND_CMD_OSC_SET_TIME_OFFSET:
    case UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE:
    case UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET:
    case UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED:
    case UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED:
    case UI_BACKEND_CMD_OSC_SET_ACQUIRE_MODE:
    case UI_BACKEND_CMD_OSC_SET_MEAS_TYPES:
    case UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE:
        return HAL_OK;

    default:
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_CMD;
        return HAL_ERROR;
    }
}

static void process_command(const ui_backend_cmd_t *cmd)
{
    HAL_StatusTypeDef st;
    float actual = cmd->value_f32;
    g_ui_fpga_backend_last_cmd_seq = cmd->seq;
    g_ui_fpga_backend_last_error = UI_FPGA_ERR_NONE;

    if (cmd->domain == UI_BACKEND_DOMAIN_AWG)
    {
        st = handle_awg_command(cmd, &actual);
    }
    else if (cmd->domain == UI_BACKEND_DOMAIN_OSC)
    {
        st = handle_osc_command(cmd, &actual);
    }
    else
    {
        st = HAL_ERROR;
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_CMD;
    }

    if (st == HAL_OK)
    {
        (void)ui_backend_cmd_ack(cmd->seq, actual, (int32_t)g_ui_fpga_backend_last_error);
    }
    else
    {
        ui_backend_result_t reason = st == HAL_TIMEOUT ? UI_BACKEND_ERR_TIMEOUT :
                                     UI_BACKEND_ERR_REJECTED;
        g_ui_fpga_backend_last_reject_seq = cmd->seq;
        g_ui_fpga_backend_last_reject_error = g_ui_fpga_backend_last_error;
        g_ui_fpga_backend_last_reject_scope_status = g_ui_fpga_backend_last_scope_status;
        g_ui_fpga_backend_last_reject_scope_count = g_ui_fpga_backend_last_scope_count;
        g_ui_fpga_backend_last_reject_single_ms = g_ui_fpga_backend_last_single_ms;
        (void)ui_backend_cmd_reject(cmd->seq, reason,
                                    (int32_t)g_ui_fpga_backend_last_error);
        s_backend.awg_ready = false;
        s_backend.osc_ready = false;
    }
}

static void sleep_run_remainder(uint32_t frame_start)
{
    while (s_backend.osc_run_enabled &&
           ui_backend_cmd_pending_count() == 0U &&
           (HAL_GetTick() - frame_start) < UI_FPGA_RUN_FRAME_PERIOD_MS)
    {
        sleep_ticks(UI_FPGA_BUSY_SLEEP_TICKS);
    }
}

static void service_scope_run(void)
{
    uint32_t frame_start;
    HAL_StatusTypeDef st;

    if (!s_backend.osc_run_enabled)
    {
        return;
    }

    frame_start = HAL_GetTick();
    g_ui_fpga_backend_last_error = UI_FPGA_ERR_NONE;
    ui_backend_data_set_osc_running(true);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);

    st = run_scope_continuous_frame();
    if (!s_backend.osc_run_enabled)
    {
        return;
    }

    if (st == HAL_OK)
    {
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        sleep_run_remainder(frame_start);
    }
    else if (st == HAL_TIMEOUT)
    {
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_WAITING);
        sleep_run_remainder(frame_start);
    }
    else
    {
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
        if (g_ui_fpga_backend_last_error == UI_FPGA_ERR_SPI)
        {
            s_backend.osc_ready = false;
        }
        sleep_ticks(UI_FPGA_BUSY_SLEEP_TICKS);
    }
}

static void init_backend_state(void)
{
    memset(&s_backend, 0, sizeof(s_backend));
    ui_fpga_backend_config_default(&s_backend.config);
    for (uint32_t ch = 0; ch < UI_CH_COUNT; ch++)
    {
        s_backend.awg_freq_hz[ch] = UI_FPGA_AWG_DEFAULT_FREQ_HZ;
        s_backend.awg_wave[ch] = AWG_WAVE_SINE;
        s_backend.awg_enabled[ch] = true;
    }
    s_backend.osc_trigger_cfg = build_trigger_cfg();
    s_backend.osc_trigger_source = OSC_TRIGGER_SOURCE_CH1;
    s_backend.osc_trigger_slope = OSC_TRIGGER_SLOPE_RISING;
    s_backend.osc_time_scale = UI_FPGA_SCOPE_DEFAULT_TIME_SCALE;
    s_backend.osc_decimation = osc_decimation_from_time_scale(s_backend.osc_time_scale);
    for (uint32_t ch = 0; ch < UI_CH_COUNT; ++ch)
    {
        s_backend.osc_coupling[ch] = OSC_COUPLING_DC;
        s_backend.osc_x1_range[ch] = true;
    }
}

void ui_fpga_backend_thread_entry(ULONG id)
{
    ui_backend_cmd_t cmd;
    TX_PARAMETER_NOT_USED(id);

    init_backend_state();
    g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_INIT;
    if (ensure_awg_ready() == HAL_OK && ensure_osc_ready() == HAL_OK)
    {
        g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_READY;
    }
    else
    {
        g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_ERROR;
    }

    while (1)
    {
        g_ui_fpga_backend_ticks++;
        (void)ui_backend_cmd_mark_timeouts(HAL_GetTick(), UI_FPGA_CMD_TIMEOUT_MS);

        if (ui_backend_cmd_pop(&cmd))
        {
            process_command(&cmd);
            sleep_ticks(UI_FPGA_BUSY_SLEEP_TICKS);
        }
        else if (s_backend.osc_run_enabled)
        {
            service_scope_run();
        }
        else
        {
            sleep_ticks(UI_FPGA_IDLE_SLEEP_TICKS);
        }
    }
}
