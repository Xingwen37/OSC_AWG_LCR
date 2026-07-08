#include "bridge/ui_fpga_backend.h"

#include "ac7100b_ad_da_regs.h"
#include "ad9708.h"
#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "common/osc_voltage_map.h"
#include "data/awg_data.h"
#include "data/osc_data.h"
#include "dac8562_test.h"
#include "fpga_fft.h"
#include "main.h"
#include <stdbool.h>
#include <string.h>

#define UI_FPGA_SCOPE_CAPTURE_DEPTH  4096UL
#define UI_FPGA_SCOPE_DISPLAY_POINTS 512UL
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
#define UI_FPGA_IDENTITY_RETRY_MS    1000UL
#define UI_FPGA_AWG_DEFAULT_FREQ_HZ  10000UL
#define UI_FPGA_AWG_AMPLITUDE_CODE   255U
#define UI_FPGA_AWG_OFFSET_CODE      128U
#define UI_FPGA_AWG_CH1_VPP_GAIN     0.000322699129f
#define UI_FPGA_AWG_CH1_VPP_OFFSET   1.77675133f
#define UI_FPGA_AWG_CH1_CODE_MIN     4096U
#define UI_FPGA_AWG_CH1_CODE_MAX     53247U
#define UI_FPGA_AWG_CH2_VPP_GAIN     0.000162340454f
#define UI_FPGA_AWG_CH2_VPP_OFFSET   0.853436938f
#define UI_FPGA_AWG_CH2_CODE_MIN     4096U
#define UI_FPGA_AWG_CH2_CODE_MAX     53247U
#define UI_FPGA_ADC_DEBUG_PHASE_A    1UL
#define UI_FPGA_ADC_DEBUG_PHASE_B    1UL
#define UI_FPGA_AUTO_TARGET_CYCLES   2.5f
#define UI_FPGA_AUTO_TARGET_FULL_CYCLES \
    (UI_FPGA_AUTO_TARGET_CYCLES * ((float)UI_FPGA_SCOPE_CAPTURE_DEPTH / (float)UI_FPGA_SCOPE_DISPLAY_POINTS))
#define UI_FPGA_AUTO_MIN_VPP_CODE    8U
#define UI_FPGA_AUTO_FFT_TIMEOUT_MS  1000UL
#define UI_FPGA_AUTO_FFT_FIRST_BIN   1U
#define UI_FPGA_AUTO_FFT_LAST_BIN    511U
#define UI_FPGA_AUTO_FFT_SNR_X8      8UL
#define UI_FPGA_AUTO_VERTICAL_TARGET_DIVS 6.0f
#define UI_FPGA_AUTO_X1_CLIP_MIN_CODE (-128)
#define UI_FPGA_AUTO_X1_CLIP_MAX_CODE 127
#define UI_FPGA_AUTO_X1_TO_X10_MIN_HITS 64UL
#define UI_FPGA_AUTO_X1_TO_X10_HIT_PER_MILLE 50UL
#define UI_FPGA_AUTO_X1_TO_X10_MIN_RUN 12UL
#define UI_FPGA_AUTO_X10_TO_X1_TRY_MAX_CODE 132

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
    UI_FPGA_ERR_SCOPE_COUNT = 0x4003,
    UI_FPGA_ERR_AUTO_NO_SIGNAL = 0x5001,
    UI_FPGA_ERR_AUTO_NO_PERIOD = 0x5002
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
    uint16_t awg_vpp_code[UI_CH_COUNT];
    float awg_vpp_actual[UI_CH_COUNT];
    bool awg_vpp_muted[UI_CH_COUNT];
    uint32_t osc_trigger_cfg;
    osc_trigger_source_t osc_trigger_source;
    osc_trigger_slope_t osc_trigger_slope;
    osc_coupling_t osc_coupling[UI_CH_COUNT];
    bool osc_x1_range[UI_CH_COUNT];
    float osc_time_scale;
    uint32_t osc_decimation;
    uint32_t osc_pretrigger;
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
volatile uint32_t g_ui_fpga_backend_fpga_id;
volatile uint32_t g_ui_fpga_backend_fpga_id_valid;
volatile uint32_t g_ui_fpga_backend_fpga_version;
volatile uint32_t g_ui_fpga_backend_fpga_version_valid;
volatile uint32_t g_ui_fpga_backend_selected_bus;
volatile uint32_t g_ui_fpga_backend_probe_bus;
volatile uint32_t g_ui_fpga_backend_probe_attempts;
volatile uint32_t g_ui_fpga_backend_probe_debug[12];
volatile uint32_t g_ui_fpga_backend_sample_clock_hz;
volatile uint32_t g_ui_fpga_backend_sample_clock_valid;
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
extern volatile uint32_t g_fpga_axil_error_debug[8];

static void stop_scope_run(void);
static void set_center_display_window(uint32_t capture_depth, uint32_t display_points,
                                      float time_scale);

static const float s_auto_time_scales[] = {
    0.000001f, 0.000002f, 0.000005f, 0.00001f,
    0.00002f, 0.00005f, 0.0001f, 0.0002f,
    0.0005f, 0.001f, 0.002f, 0.005f,
    0.01f, 0.02f
};

static const float s_auto_voltage_scales[] = {
    0.01f, 0.02f, 0.05f, 0.1f, 0.2f,
    0.5f, 1.0f, 2.0f, 5.0f
};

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
    /* 2026-07-08: DAC8562 traffic moved off SPI2 - the SPI2 link started
     * failing (frame-level SPI errors) after the AWG-to-AD9288 rewiring;
     * every SPI host reaches the same CSR window, so SPI4 works fine.
     * Restore SPI2 once the physical link is verified. */
    config->dac_bus = FPGA_AXIL_BUS_SPI4;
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

static bool cache_fpga_identity_from_axil_debug(void)
{
    bool found_id = false;

    for (uint32_t i = 0; i < 8U; ++i)
    {
        if (g_fpga_axil_error_debug[i] == AC7100B_AD_DA_ID_VALUE)
        {
            found_id = true;
            g_ui_fpga_backend_fpga_id = AC7100B_AD_DA_ID_VALUE;
            g_ui_fpga_backend_fpga_id_valid = 1U;
            break;
        }
    }

    if (!found_id) return false;

    for (uint32_t i = 0; i < 8U; ++i)
    {
        uint32_t value = g_fpga_axil_error_debug[i];
        if ((value >= 0x00010000UL) &&
            (value != 0xFFFFFFFFUL) &&
            (value != AC7100B_AD_DA_ID_VALUE))
        {
            g_ui_fpga_backend_fpga_version = value;
            g_ui_fpga_backend_fpga_version_valid = 1U;
            return true;
        }
    }

    return false;
}

static uint32_t clamp_u32(uint32_t value, uint32_t min_value, uint32_t max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static HAL_StatusTypeDef verify_identity(fpga_axil_channel_t *ch)
{
    uint32_t id = 0U;
    uint32_t version = 0U;
    uint32_t clock_hz;
    HAL_StatusTypeDef id_status = HAL_ERROR;
    HAL_StatusTypeDef version_status = HAL_ERROR;

    /* Re-init runs right after a rejected command, i.e. exactly when the
     * link just glitched - a single failed read here used to escalate one
     * transient error into a sticky ERR_ID. Give the pair a few tries on
     * top of the fpga_axil transaction retry. */
    for (uint32_t attempt = 0U; attempt < 3U; ++attempt)
    {
        id_status = read32(ch, AC7100B_AD_DA_REG_ID, &id);
        if (id_status != HAL_OK)
        {
            continue;
        }
        version_status = read32(ch, AC7100B_AD_DA_REG_VERSION, &version);
        if (version_status == HAL_OK)
        {
            break;
        }
    }

    if (id_status != HAL_OK)
    {
        g_ui_fpga_backend_fpga_id_valid = 0U;
        (void)cache_fpga_identity_from_axil_debug();
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_ID;
        return HAL_ERROR;
    }
    g_ui_fpga_backend_fpga_id = id;
    g_ui_fpga_backend_fpga_id_valid = 1U;

    if (version_status != HAL_OK)
    {
        g_ui_fpga_backend_fpga_version_valid = 0U;
        (void)cache_fpga_identity_from_axil_debug();
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_VERSION;
        return HAL_ERROR;
    }
    g_ui_fpga_backend_fpga_version = version;
    g_ui_fpga_backend_fpga_version_valid = 1U;

    if (id != AC7100B_AD_DA_ID_VALUE)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_ID;
        return HAL_ERROR;
    }
    if (version != AC7100B_AD_DA_VERSION_VALUE)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_VERSION;
        return HAL_ERROR;
    }

    if (read32(ch, AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ, &clock_hz) == HAL_OK)
    {
        g_ui_fpga_backend_sample_clock_hz = clock_hz;
        g_ui_fpga_backend_sample_clock_valid =
            (clock_hz == AC7100B_AD_DA_SAMPLE_CLOCK_100M) ? 1U : 0U;
    }
    else
    {
        g_ui_fpga_backend_sample_clock_hz = 0U;
        g_ui_fpga_backend_sample_clock_valid = 0U;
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

static HAL_StatusTypeDef select_available_backend_bus(void)
{
    static const fpga_axil_bus_id_t fallback_buses[] = {
        FPGA_AXIL_BUS_SPI4,
        FPGA_AXIL_BUS_SPI3,
        FPGA_AXIL_BUS_SPI2,
    };
    fpga_axil_channel_t probe;

    for (uint32_t i = 0; i < sizeof(fallback_buses) / sizeof(fallback_buses[0]); ++i)
    {
        fpga_axil_bus_id_t bus = fallback_buses[i];
        uint32_t debug_base = i * 4U;
        g_ui_fpga_backend_probe_bus = (uint32_t)bus;
        g_ui_fpga_backend_probe_attempts++;
        if (init_channel(&probe, bus) != HAL_OK)
        {
            g_ui_fpga_backend_probe_debug[debug_base + 0U] = (uint32_t)bus;
            g_ui_fpga_backend_probe_debug[debug_base + 1U] = g_ui_fpga_backend_last_error;
            g_ui_fpga_backend_probe_debug[debug_base + 2U] = g_fpga_axil_error_debug[2];
            g_ui_fpga_backend_probe_debug[debug_base + 3U] = g_fpga_axil_error_debug[4];
            continue;
        }

        s_backend.config.awg_bus = bus;
        s_backend.config.osc_bus = bus;
        s_backend.awg_ch = probe;
        s_backend.awg_ready = true;
        s_backend.osc_ready = false;
        g_ui_fpga_backend_selected_bus = (uint32_t)bus;
        g_ui_fpga_backend_probe_debug[debug_base + 0U] = (uint32_t)bus;
        g_ui_fpga_backend_probe_debug[debug_base + 1U] = UI_FPGA_ERR_NONE;
        g_ui_fpga_backend_probe_debug[debug_base + 2U] = g_ui_fpga_backend_fpga_id;
        g_ui_fpga_backend_probe_debug[debug_base + 3U] = g_ui_fpga_backend_fpga_version;
        return HAL_OK;
    }

    return HAL_ERROR;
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

static float awg_vpp_gain(ui_channel_t ch)
{
    return ch == UI_CH_1 ? UI_FPGA_AWG_CH1_VPP_GAIN :
                           UI_FPGA_AWG_CH2_VPP_GAIN;
}

static float awg_vpp_offset(ui_channel_t ch)
{
    return ch == UI_CH_1 ? UI_FPGA_AWG_CH1_VPP_OFFSET :
                           UI_FPGA_AWG_CH2_VPP_OFFSET;
}

static uint16_t awg_vpp_code_min(ui_channel_t ch)
{
    return ch == UI_CH_1 ? UI_FPGA_AWG_CH1_CODE_MIN :
                           UI_FPGA_AWG_CH2_CODE_MIN;
}

static uint16_t awg_vpp_code_max(ui_channel_t ch)
{
    return ch == UI_CH_1 ? UI_FPGA_AWG_CH1_CODE_MAX :
                           UI_FPGA_AWG_CH2_CODE_MAX;
}

static float awg_vpp_from_code(ui_channel_t ch, uint16_t code)
{
    return awg_vpp_gain(ch) * (float)code + awg_vpp_offset(ch);
}

static uint16_t awg_vpp_to_code(ui_channel_t ch, float vpp)
{
    float code_f;
    uint32_t code;
    uint16_t min_code = awg_vpp_code_min(ch);
    uint16_t max_code = awg_vpp_code_max(ch);

    code_f = (vpp - awg_vpp_offset(ch)) / awg_vpp_gain(ch);
    if (code_f < (float)min_code) return min_code;
    if (code_f > (float)max_code) return max_code;

    code = (uint32_t)(code_f + 0.5f);
    if (code < min_code) code = min_code;
    if (code > max_code) code = max_code;
    return (uint16_t)code;
}

static bool awg_channel_effectively_enabled(ui_channel_t ch)
{
    return s_backend.awg_enabled[ch] && !s_backend.awg_vpp_muted[ch];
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

    if (!awg_channel_effectively_enabled(ch))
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

static HAL_StatusTypeDef write_awg_vpp(ui_channel_t ch, float requested_vpp, float *actual)
{
    uint16_t code;
    uint16_t next_code[UI_CH_COUNT];
    bool old_muted;
    float old_actual;
    HAL_StatusTypeDef status;

    if (requested_vpp <= 0.0f)
    {
        old_muted = s_backend.awg_vpp_muted[ch];
        old_actual = s_backend.awg_vpp_actual[ch];
        s_backend.awg_vpp_muted[ch] = true;
        s_backend.awg_vpp_actual[ch] = 0.0f;
        status = write_awg_channel(ch);
        if (status != HAL_OK)
        {
            s_backend.awg_vpp_muted[ch] = old_muted;
            s_backend.awg_vpp_actual[ch] = old_actual;
            return status;
        }
        if (actual != NULL) *actual = 0.0f;
        ui_backend_data_set_awg_param(ch, AWG_PARAM_VPP, 0.0f);
        return HAL_OK;
    }

    code = awg_vpp_to_code(ch, requested_vpp);
    next_code[UI_CH_1] = s_backend.awg_vpp_code[UI_CH_1];
    next_code[UI_CH_2] = s_backend.awg_vpp_code[UI_CH_2];
    next_code[ch] = code;

    status = dac8562_set_codes_bus(s_backend.config.dac_bus,
                                   next_code[UI_CH_1],
                                   next_code[UI_CH_2]);
    if (status != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return status;
    }

    s_backend.awg_vpp_code[ch] = code;
    s_backend.awg_vpp_actual[ch] = awg_vpp_from_code(ch, code);
    s_backend.awg_vpp_muted[ch] = false;

    if (write_awg_channel(ch) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (actual != NULL) *actual = s_backend.awg_vpp_actual[ch];
    ui_backend_data_set_awg_param(ch, AWG_PARAM_VPP, s_backend.awg_vpp_actual[ch]);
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
            HAL_StatusTypeDef status;
            if (hz < 1.0f || hz > 50000000.0f)
            {
                g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
                return HAL_ERROR;
            }
            s_backend.awg_freq_hz[ch] = (uint32_t)(hz + 0.5f);
            status = write_awg_channel(ch);
            if (status == HAL_OK)
            {
                float actual_hz = (float)s_backend.awg_freq_hz[ch];
                if (actual != NULL) *actual = actual_hz;
                ui_backend_data_set_awg_param(ch, AWG_PARAM_FREQ, actual_hz);
            }
            return status;
        }
        if (cmd->param_id == AWG_PARAM_VPP)
        {
            return write_awg_vpp(ch, cmd->value_f32, actual);
        }
        if (cmd->param_id == AWG_PARAM_OFFSET)
        {
            ui_backend_data_set_awg_param(ch, AWG_PARAM_OFFSET, cmd->value_f32);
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
        {
            HAL_StatusTypeDef status = write_awg_channel(ch);
            if (status == HAL_OK)
            {
                ui_backend_data_set_awg_wave_type(ch, s_backend.awg_wave[ch]);
            }
            return status;
        }

    case UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED:
        s_backend.awg_enabled[ch] = cmd->value_u32 != 0UL;
        {
            HAL_StatusTypeDef status = write_awg_channel(ch);
            if (status == HAL_OK)
            {
                ui_backend_data_set_awg_channel_enabled(ch, s_backend.awg_enabled[ch]);
            }
            return status;
        }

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

static float input_code_to_voltage(ui_channel_t ch, int32_t code)
{
    return osc_voltage_code_to_volts(ch, code, !s_backend.osc_x1_range[ch]);
}

static int32_t input_voltage_to_code(ui_channel_t ch, float voltage)
{
    return osc_voltage_volts_to_code(ch, voltage, !s_backend.osc_x1_range[ch]);
}

static int32_t trigger_voltage_to_code(ui_channel_t ch, float voltage)
{
    return input_voltage_to_code(ch, voltage);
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
                    (float)UI_FPGA_SCOPE_DISPLAY_POINTS);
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

static HAL_StatusTypeDef run_scope_capture(bool force_trigger, uint32_t timeout_ms,
                                           uint32_t capture_depth,
                                           uint32_t display_points)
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
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_PRETRIGGER, s_backend.osc_pretrigger) != HAL_OK ||
        write32(&s_backend.osc_ch, AC7100B_AD_DA_REG_SCOPE_CAPTURE_DEPTH, capture_depth) != HAL_OK ||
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
    if (count < capture_depth)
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

    if (read_scope_waveforms(capture_depth) != HAL_OK)
    {
        return HAL_ERROR;
    }

    set_center_display_window(capture_depth, display_points, s_backend.osc_time_scale);

    g_ui_fpga_backend_last_single_ms = HAL_GetTick() - single_start;
    return HAL_OK;
}

static HAL_StatusTypeDef run_scope_single(void)
{
    s_backend.osc_pretrigger = UI_FPGA_SCOPE_PRETRIGGER;
    return run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS,
                             UI_FPGA_SCOPE_CAPTURE_DEPTH,
                             UI_FPGA_SCOPE_DISPLAY_POINTS);
}

static HAL_StatusTypeDef run_scope_continuous_frame(void)
{
    s_backend.osc_pretrigger = UI_FPGA_SCOPE_PRETRIGGER;
    return run_scope_capture(false, UI_FPGA_RUN_TIMEOUT_MS,
                             UI_FPGA_SCOPE_CAPTURE_DEPTH,
                             UI_FPGA_SCOPE_DISPLAY_POINTS);
}

static uint32_t osc_effective_decimation(uint32_t decimation_reg)
{
    if (decimation_reg <= 1UL) return 1UL;
    return decimation_reg;
}

static float osc_display_time_scale_from_decimation(uint32_t decimation_reg)
{
    return ((float)UI_FPGA_SCOPE_DISPLAY_POINTS *
            (float)osc_effective_decimation(decimation_reg)) /
           ((float)AC7100B_AD_DA_SAMPLE_CLOCK_100M * 10.0f);
}

static float clamp_auto_time_scale(float time_scale)
{
    const float min_scale = s_auto_time_scales[0];
    const float max_scale = s_auto_time_scales[
        (sizeof(s_auto_time_scales) / sizeof(s_auto_time_scales[0])) - 1U];

    if (time_scale < min_scale) return min_scale;
    if (time_scale > max_scale) return max_scale;
    return time_scale;
}

static float clamp_float_local(float value, float min_value, float max_value)
{
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static float choose_auto_voltage_scale(float vpp_volts)
{
    float target = vpp_volts / UI_FPGA_AUTO_VERTICAL_TARGET_DIVS;
    uint32_t count = sizeof(s_auto_voltage_scales) / sizeof(s_auto_voltage_scales[0]);

    if (target <= s_auto_voltage_scales[0]) return s_auto_voltage_scales[0];
    for (uint32_t i = 0U; i < count; i++)
    {
        if (s_auto_voltage_scales[i] >= target)
        {
            return s_auto_voltage_scales[i];
        }
    }
    return s_auto_voltage_scales[count - 1U];
}

static void auto_channel_stats(ui_channel_t ch, int32_t *min_code, int32_t *max_code)
{
    if (ch == UI_CH_2)
    {
        *min_code = g_ui_fpga_backend_last_b_min;
        *max_code = g_ui_fpga_backend_last_b_max;
    }
    else
    {
        *min_code = g_ui_fpga_backend_last_a_min;
        *max_code = g_ui_fpga_backend_last_a_max;
    }
}

static bool auto_waveform_has_saturation(ui_channel_t ch)
{
    const uint8_t *data = NULL;
    uint32_t len = 0U;
    uint32_t low_hit_count = 0U;
    uint32_t high_hit_count = 0U;
    uint32_t low_run = 0U;
    uint32_t high_run = 0U;
    uint32_t max_low_run = 0U;
    uint32_t max_high_run = 0U;
    uint32_t required_hits;

    osc_data_waveform_acquire(ch, &data, &len);
    if (data == NULL || len == 0U)
    {
        return false;
    }

    required_hits = (len * UI_FPGA_AUTO_X1_TO_X10_HIT_PER_MILLE + 999UL) / 1000UL;
    if (required_hits < UI_FPGA_AUTO_X1_TO_X10_MIN_HITS)
    {
        required_hits = UI_FPGA_AUTO_X1_TO_X10_MIN_HITS;
    }

    for (uint32_t i = 0U; i < len; i++)
    {
        int32_t code = (int32_t)data[i] - 128;
        if (code <= UI_FPGA_AUTO_X1_CLIP_MIN_CODE)
        {
            low_hit_count++;
            low_run++;
            high_run = 0U;
            if (low_run > max_low_run) max_low_run = low_run;
        }
        else if (code >= UI_FPGA_AUTO_X1_CLIP_MAX_CODE)
        {
            high_hit_count++;
            high_run++;
            low_run = 0U;
            if (high_run > max_high_run) max_high_run = high_run;
        }
        else
        {
            low_run = 0U;
            high_run = 0U;
        }
    }

    return (low_hit_count >= required_hits && max_low_run >= UI_FPGA_AUTO_X1_TO_X10_MIN_RUN) ||
           (high_hit_count >= required_hits && max_high_run >= UI_FPGA_AUTO_X1_TO_X10_MIN_RUN);
}

static bool auto_should_switch_range(ui_channel_t ch)
{
    int32_t min_code;
    int32_t max_code;
    uint32_t vpp_code;
    float predict_min_code;
    float predict_max_code;

    auto_channel_stats(ch, &min_code, &max_code);
    vpp_code = max_code > min_code ? (uint32_t)(max_code - min_code) : 0U;
    if (vpp_code < UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        return false;
    }

    if (s_backend.osc_x1_range[ch])
    {
        return auto_waveform_has_saturation(ch);
    }

    predict_min_code = input_code_to_voltage(ch, min_code) *
                       (128.0f / OSC_VOLTAGE_X1_FULL_SCALE_VOLTS);
    predict_max_code = input_code_to_voltage(ch, max_code) *
                       (128.0f / OSC_VOLTAGE_X1_FULL_SCALE_VOLTS);

    return predict_min_code >= -UI_FPGA_AUTO_X10_TO_X1_TRY_MAX_CODE &&
           predict_max_code <= UI_FPGA_AUTO_X10_TO_X1_TRY_MAX_CODE;
}

static bool auto_apply_input_ranges(uint32_t *x10_to_x1_mask)
{
    bool changed = false;

    if (x10_to_x1_mask != NULL)
    {
        *x10_to_x1_mask = 0U;
    }

    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++)
    {
        ui_channel_t channel = (ui_channel_t)ch;
        if (!osc_data_get_ch_enabled(channel))
        {
            continue;
        }
        if (!auto_should_switch_range(channel))
        {
            continue;
        }

        bool was_x1 = s_backend.osc_x1_range[channel];
        s_backend.osc_x1_range[channel] = !s_backend.osc_x1_range[channel];
        if (!was_x1 && s_backend.osc_x1_range[channel] && x10_to_x1_mask != NULL)
        {
            *x10_to_x1_mask |= (1UL << ch);
        }
        ui_backend_data_set_osc_probe_x10(channel, !s_backend.osc_x1_range[channel]);
        changed = true;
    }

    return changed;
}

static bool auto_revert_clipped_x1_ranges(uint32_t x10_to_x1_mask)
{
    bool changed = false;

    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++)
    {
        ui_channel_t channel = (ui_channel_t)ch;
        if ((x10_to_x1_mask & (1UL << ch)) == 0U)
        {
            continue;
        }
        if (!s_backend.osc_x1_range[channel] || !auto_waveform_has_saturation(channel))
        {
            continue;
        }

        s_backend.osc_x1_range[channel] = false;
        ui_backend_data_set_osc_probe_x10(channel, true);
        changed = true;
    }

    return changed;
}

static void auto_apply_vertical_scale_offset(void)
{
    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++)
    {
        ui_channel_t channel = (ui_channel_t)ch;
        int32_t min_code;
        int32_t max_code;
        uint32_t vpp_code;
        float min_volts;
        float max_volts;
        float center_volts;
        float vpp_volts;
        float voltage_scale;
        float voltage_offset;

        if (!osc_data_get_ch_enabled(channel))
        {
            continue;
        }

        auto_channel_stats(channel, &min_code, &max_code);
        vpp_code = max_code > min_code ? (uint32_t)(max_code - min_code) : 0U;
        if (vpp_code < UI_FPGA_AUTO_MIN_VPP_CODE)
        {
            continue;
        }

        min_volts = input_code_to_voltage(channel, min_code);
        max_volts = input_code_to_voltage(channel, max_code);
        center_volts = (min_volts + max_volts) * 0.5f;
        vpp_volts = max_volts - min_volts;
        if (vpp_volts < 0.0f)
        {
            vpp_volts = -vpp_volts;
        }

        voltage_scale = choose_auto_voltage_scale(vpp_volts);
        voltage_offset = clamp_float_local(-center_volts,
                                           -5.0f * voltage_scale,
                                           5.0f * voltage_scale);
        ui_backend_data_set_osc_voltage_scale(channel, voltage_scale);
        ui_backend_data_set_osc_voltage_offset(channel, voltage_offset);
    }
}

static uint32_t auto_channel_vpp_code(ui_channel_t ch)
{
    int32_t min_code;
    int32_t max_code;

    auto_channel_stats(ch, &min_code, &max_code);
    return max_code > min_code ? (uint32_t)(max_code - min_code) : 0U;
}

static bool auto_select_trigger_channel(ui_channel_t preferred, ui_channel_t *selected)
{
    if (selected == NULL)
    {
        return false;
    }

    if (preferred < UI_CH_COUNT &&
        osc_data_get_ch_enabled(preferred) &&
        auto_channel_vpp_code(preferred) >= UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        *selected = preferred;
        return true;
    }

    for (uint32_t ch = 0U; ch < UI_CH_COUNT; ch++)
    {
        ui_channel_t candidate = (ui_channel_t)ch;
        if (candidate == preferred)
        {
            continue;
        }
        if (osc_data_get_ch_enabled(candidate) &&
            auto_channel_vpp_code(candidate) >= UI_FPGA_AUTO_MIN_VPP_CODE)
        {
            *selected = candidate;
            return true;
        }
    }

    return false;
}

static uint8_t histogram_percentile(const uint32_t hist[256], uint32_t len, uint32_t percentile)
{
    uint32_t target = (len * percentile) / 100U;
    uint32_t accum = 0U;

    if (target >= len)
    {
        target = len > 0U ? len - 1U : 0U;
    }

    for (uint32_t i = 0U; i < 256U; i++)
    {
        accum += hist[i];
        if (accum > target)
        {
            return (uint8_t)i;
        }
    }

    return 255U;
}

static bool auto_trigger_level_from_waveform(ui_channel_t ch, float *level)
{
    const uint8_t *data = NULL;
    uint32_t len = 0U;
    uint32_t hist[256] = {0U};
    uint8_t low_sample;
    uint8_t high_sample;
    int32_t low_code;
    int32_t high_code;
    float low_volts;
    float high_volts;

    if (level == NULL)
    {
        return false;
    }

    osc_data_waveform_acquire(ch, &data, &len);
    if (data == NULL || len == 0U)
    {
        return false;
    }

    for (uint32_t i = 0U; i < len; i++)
    {
        hist[data[i]]++;
    }

    low_sample = histogram_percentile(hist, len, 5U);
    high_sample = histogram_percentile(hist, len, 95U);
    if ((uint32_t)high_sample <= (uint32_t)low_sample + UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        return false;
    }

    low_code = (int32_t)low_sample - 128;
    high_code = (int32_t)high_sample - 128;
    low_volts = input_code_to_voltage(ch, low_code);
    high_volts = input_code_to_voltage(ch, high_code);
    *level = (low_volts + high_volts) * 0.5f;
    return true;
}

static HAL_StatusTypeDef write_trigger_level(ui_channel_t ch, float level)
{
    int32_t code;
    uint32_t reg;

    if (ch >= UI_CH_COUNT)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
        return HAL_ERROR;
    }

    code = trigger_voltage_to_code(ch, level);
    reg = ch == UI_CH_2 ? AC7100B_AD_DA_REG_SCOPE_B_TRIGGER_LEVEL :
                          AC7100B_AD_DA_REG_SCOPE_A_TRIGGER_LEVEL;
    if (write32(&s_backend.osc_ch, reg, (uint32_t)code) != HAL_OK)
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_SPI;
        return HAL_ERROR;
    }
    return HAL_OK;
}

static HAL_StatusTypeDef auto_apply_trigger(ui_channel_t preferred)
{
    ui_channel_t trigger_ch;
    float level;

    if (!auto_select_trigger_channel(preferred, &trigger_ch) ||
        !auto_trigger_level_from_waveform(trigger_ch, &level))
    {
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_AUTO_NO_PERIOD;
        return HAL_ERROR;
    }

    s_backend.osc_trigger_source = trigger_ch == UI_CH_2 ?
                                   OSC_TRIGGER_SOURCE_CH2 :
                                   OSC_TRIGGER_SOURCE_CH1;
    s_backend.osc_trigger_slope = OSC_TRIGGER_SLOPE_RISING;

    ui_backend_data_set_osc_trigger_mode(OSC_TRIGGER_MODE_AUTO);
    ui_backend_data_set_osc_trigger_source(s_backend.osc_trigger_source);
    ui_backend_data_set_osc_trigger_slope(s_backend.osc_trigger_slope);
    ui_backend_data_set_osc_trigger_level(trigger_ch, level);

    if (write_trigger_cfg() != HAL_OK)
    {
        return HAL_ERROR;
    }
    return write_trigger_level(trigger_ch, level);
}

static uint32_t centered_display_start(uint32_t capture_depth, uint32_t display_points)
{
    if (display_points >= capture_depth) return 0UL;
    return (capture_depth - display_points) / 2UL;
}

static void set_center_display_window(uint32_t capture_depth, uint32_t display_points,
                                      float time_scale)
{
    if (display_points > capture_depth) display_points = capture_depth;
    ui_backend_data_set_osc_display_window(centered_display_start(capture_depth, display_points),
                                           display_points,
                                           time_scale);
}

static bool waveform_minmax(const uint8_t *data, uint32_t len,
                            uint8_t *min_value, uint8_t *max_value)
{
    uint8_t min_sample = 255U;
    uint8_t max_sample = 0U;

    if (data == NULL || len == 0U || min_value == NULL || max_value == NULL)
    {
        return false;
    }

    for (uint32_t i = 0U; i < len; i++)
    {
        if (data[i] < min_sample) min_sample = data[i];
        if (data[i] > max_sample) max_sample = data[i];
    }

    *min_value = min_sample;
    *max_value = max_sample;
    return true;
}

static bool estimate_visible_cycles_time_domain(const uint8_t *data,
                                                uint32_t len,
                                                float *visible_cycles)
{
    uint8_t min_sample;
    uint8_t max_sample;
    float center;
    float prev_cross = 0.0f;
    float half_period_sum = 0.0f;
    uint32_t cross_count = 0U;

    if (visible_cycles == NULL ||
        !waveform_minmax(data, len, &min_sample, &max_sample))
    {
        return false;
    }

    if ((uint32_t)max_sample <= (uint32_t)min_sample + UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        return false;
    }

    center = ((float)min_sample + (float)max_sample) * 0.5f;
    for (uint32_t i = 1U; i < len; i++)
    {
        float prev = (float)data[i - 1U];
        float cur = (float)data[i];
        bool rising = prev < center && cur >= center && cur > prev;
        bool falling = prev > center && cur <= center && cur < prev;

        if (rising || falling)
        {
            float delta = cur - prev;
            float t;
            float cross;

            if (delta == 0.0f) continue;
            t = (center - prev) / delta;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            cross = (float)(i - 1U) + t;

            if (cross_count != 0U)
            {
                half_period_sum += cross - prev_cross;
            }
            prev_cross = cross;
            cross_count++;
        }
    }

    if (cross_count < 2U) return false;

    {
        float period_samples = 2.0f * (half_period_sum / (float)(cross_count - 1U));
        if (period_samples <= 1.0f) return false;
        *visible_cycles = ((float)(len - 1U)) / period_samples;
    }

    return true;
}

static bool estimate_visible_cycles_fft(ui_channel_t ch, float *visible_cycles)
{
    fpga_fft_result_t result;
    fpga_fft_input_t input = ch == UI_CH_2 ? FPGA_FFT_INPUT_ADC_B :
                                            FPGA_FFT_INPUT_ADC_A;
    uint32_t peak_power = 0U;
    uint32_t peak_bin = 0U;
    uint64_t background_sum = 0ULL;
    uint32_t background_count = 0U;
    uint32_t background_avg;
    uint32_t min_fft_hz;
    float freq_hz;
    float window_seconds;

    if (visible_cycles == NULL) return false;
    if (fpga_ui_fft_run_ex(&s_backend.osc_ch, input,
                           UI_FPGA_AUTO_FFT_TIMEOUT_MS, &result) != HAL_OK)
    {
        return false;
    }

    peak_bin = result.peak_bin;
    peak_power = result.peak_power;
    if (peak_bin < UI_FPGA_AUTO_FFT_FIRST_BIN ||
        peak_bin > UI_FPGA_AUTO_FFT_LAST_BIN ||
        peak_power == 0U)
    {
        return false;
    }

    for (uint16_t bin = UI_FPGA_AUTO_FFT_FIRST_BIN;
         bin <= UI_FPGA_AUTO_FFT_LAST_BIN;
         bin++)
    {
        uint32_t power;
        if ((uint32_t)bin == peak_bin) continue;
        if (fpga_ui_fft_read_power(&s_backend.osc_ch, bin, &power) != HAL_OK)
        {
            return false;
        }
        background_sum += power;
        background_count++;
    }

    if (background_count == 0U) return false;
    background_avg = (uint32_t)(background_sum / background_count);
    if (background_avg != 0U &&
        (uint64_t)peak_power < ((uint64_t)background_avg * UI_FPGA_AUTO_FFT_SNR_X8))
    {
        return false;
    }

    min_fft_hz = (uint32_t)AC7100B_FFT_BIN_TO_HZ(1U, AC7100B_AD_DA_SAMPLE_CLOCK_100M);
    freq_hz = (float)AC7100B_FFT_BIN_TO_HZ(peak_bin, AC7100B_AD_DA_SAMPLE_CLOCK_100M);
    if (freq_hz < (float)min_fft_hz) return false;

    window_seconds = ((float)UI_FPGA_SCOPE_CAPTURE_DEPTH *
                      (float)osc_effective_decimation(s_backend.osc_decimation)) /
                     (float)AC7100B_AD_DA_SAMPLE_CLOCK_100M;
    *visible_cycles = freq_hz * window_seconds;
    return true;
}

static HAL_StatusTypeDef run_scope_auto_timebase(ui_channel_t requested_channel)
{
    ui_channel_t ch = requested_channel < UI_CH_COUNT ? requested_channel : UI_CH_1;
    const uint8_t *data = NULL;
    uint32_t len = 0U;
    float visible_cycles = 0.0f;
    float original_time_scale;
    uint32_t original_decimation;
    float raw_time_scale;
    float target_time_scale;
    float actual_time_scale;
    uint32_t vpp_a;
    uint32_t vpp_b;
    HAL_StatusTypeDef st;
    bool estimated = false;
    uint32_t x10_to_x1_mask = 0U;

    if (s_backend.osc_run_enabled)
    {
        stop_scope_run();
    }

    original_time_scale = s_backend.osc_time_scale > 0.0f ?
                          s_backend.osc_time_scale :
                          UI_FPGA_SCOPE_DEFAULT_TIME_SCALE;
    original_decimation = s_backend.osc_decimation;
    ui_backend_data_set_osc_running(true);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
    s_backend.osc_pretrigger = UI_FPGA_SCOPE_PRETRIGGER;

    st = run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS,
                           UI_FPGA_SCOPE_CAPTURE_DEPTH,
                           UI_FPGA_SCOPE_DISPLAY_POINTS);
    if (st != HAL_OK)
    {
        ui_backend_data_set_osc_running(false);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
        return st;
    }

    if (auto_apply_input_ranges(&x10_to_x1_mask))
    {
        if (write_adc_frontend() != HAL_OK)
        {
            ui_backend_data_set_osc_running(false);
            ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
            return HAL_ERROR;
        }
        st = run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS,
                               UI_FPGA_SCOPE_CAPTURE_DEPTH,
                               UI_FPGA_SCOPE_DISPLAY_POINTS);
        if (st != HAL_OK)
        {
            ui_backend_data_set_osc_running(false);
            ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
            return st;
        }

        if (auto_revert_clipped_x1_ranges(x10_to_x1_mask))
        {
            if (write_adc_frontend() != HAL_OK)
            {
                ui_backend_data_set_osc_running(false);
                ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
                return HAL_ERROR;
            }
            st = run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS,
                                   UI_FPGA_SCOPE_CAPTURE_DEPTH,
                                   UI_FPGA_SCOPE_DISPLAY_POINTS);
            if (st != HAL_OK)
            {
                ui_backend_data_set_osc_running(false);
                ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
                return st;
            }
        }
    }

    vpp_a = g_ui_fpga_backend_last_a_max > g_ui_fpga_backend_last_a_min ?
            (uint32_t)(g_ui_fpga_backend_last_a_max - g_ui_fpga_backend_last_a_min) : 0U;
    vpp_b = g_ui_fpga_backend_last_b_max > g_ui_fpga_backend_last_b_min ?
            (uint32_t)(g_ui_fpga_backend_last_b_max - g_ui_fpga_backend_last_b_min) : 0U;

    if (ch == UI_CH_1 && vpp_a < UI_FPGA_AUTO_MIN_VPP_CODE &&
        vpp_b >= UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        ch = UI_CH_2;
    }
    else if (ch == UI_CH_2 && vpp_b < UI_FPGA_AUTO_MIN_VPP_CODE &&
             vpp_a >= UI_FPGA_AUTO_MIN_VPP_CODE)
    {
        ch = UI_CH_1;
    }

    osc_data_waveform_acquire(ch, &data, &len);
    estimated = estimate_visible_cycles_time_domain(data, len, &visible_cycles) ||
                estimate_visible_cycles_fft(ch, &visible_cycles);

    if (!estimated || visible_cycles <= 0.0f)
    {
        s_backend.osc_time_scale = original_time_scale;
        s_backend.osc_decimation = original_decimation;
        ui_backend_data_set_osc_time_scale(original_time_scale);
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_AUTO_NO_PERIOD;
        ui_backend_data_set_osc_running(false);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_FAILED);
        return HAL_ERROR;
    }

    raw_time_scale = s_backend.osc_time_scale *
                     (UI_FPGA_AUTO_TARGET_FULL_CYCLES / visible_cycles);
    target_time_scale = clamp_auto_time_scale(raw_time_scale);
    s_backend.osc_time_scale = target_time_scale;
    s_backend.osc_decimation = osc_decimation_from_time_scale(target_time_scale);
    actual_time_scale = osc_display_time_scale_from_decimation(s_backend.osc_decimation);
    s_backend.osc_time_scale = actual_time_scale;
    ui_backend_data_set_osc_time_scale(actual_time_scale);

    st = run_scope_capture(true, UI_FPGA_SCOPE_TIMEOUT_MS,
                           UI_FPGA_SCOPE_CAPTURE_DEPTH,
                           UI_FPGA_SCOPE_DISPLAY_POINTS);
    if (st == HAL_OK)
    {
        set_center_display_window(UI_FPGA_SCOPE_CAPTURE_DEPTH,
                                  UI_FPGA_SCOPE_DISPLAY_POINTS,
                                  actual_time_scale);
        auto_apply_vertical_scale_offset();
        st = auto_apply_trigger(ch);
        if (st == HAL_OK)
        {
            st = run_scope_capture(false, UI_FPGA_SCOPE_TIMEOUT_MS,
                                   UI_FPGA_SCOPE_CAPTURE_DEPTH,
                                   UI_FPGA_SCOPE_DISPLAY_POINTS);
        }
        if (st == HAL_OK)
        {
            ui_backend_data_set_osc_display_window(0U,
                                                   UI_FPGA_SCOPE_DISPLAY_POINTS,
                                                   actual_time_scale);
        }
    }
    ui_backend_data_set_osc_running(false);
    ui_backend_data_set_osc_acq_status(st == HAL_OK ?
                                       OSC_ACQ_STATUS_READY :
                                       OSC_ACQ_STATUS_FAILED);
    return st;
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
        memset(back_a, 128, UI_FPGA_SCOPE_CAPTURE_DEPTH);
        memset(back_b, 128, UI_FPGA_SCOPE_CAPTURE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_1, UI_FPGA_SCOPE_CAPTURE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_2, UI_FPGA_SCOPE_CAPTURE_DEPTH);
        set_center_display_window(UI_FPGA_SCOPE_CAPTURE_DEPTH,
                                  UI_FPGA_SCOPE_DISPLAY_POINTS,
                                  s_backend.osc_time_scale);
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
        ui_backend_data_set_osc_probe_x10(cmd->channel, cmd->value_u32 == 10UL);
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
        return run_scope_auto_timebase(cmd->channel);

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

static HAL_StatusTypeDef handle_lcr_command(const ui_backend_cmd_t *cmd, float *actual)
{
    if (actual != NULL) *actual = cmd->value_f32;

    switch (cmd->type)
    {
    case UI_BACKEND_CMD_LCR_SET_PRIMARY:
        if (cmd->value_u32 >= LCR_PRIMARY_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_primary((lcr_primary_t)cmd->value_u32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_TEST_FREQ:
        if (cmd->value_f32 <= 0.0f)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_test_freq(cmd->value_f32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_TEST_LEVEL:
        if (cmd->value_f32 <= 0.0f)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_test_level(cmd->value_f32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_EQUIV:
        if (cmd->value_u32 >= LCR_EQ_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_equiv((lcr_equiv_t)cmd->value_u32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_CONDITION_MODE:
        if (cmd->value_u32 >= LCR_COND_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_condition_mode((lcr_condition_mode_t)cmd->value_u32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_RANGE_MODE:
        if (cmd->value_u32 >= LCR_RANGE_COUNT)
        {
            g_ui_fpga_backend_last_error = UI_FPGA_ERR_INVALID_ARG;
            return HAL_ERROR;
        }
        ui_backend_data_set_lcr_range_mode((lcr_range_mode_t)cmd->value_u32);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_SET_ENABLED:
        ui_backend_data_set_lcr_enabled(cmd->value_u32 != 0UL);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_DEFAULT:
        ui_backend_data_set_lcr_primary(LCR_PRIMARY_C);
        ui_backend_data_set_lcr_equiv(LCR_EQ_SERIES);
        ui_backend_data_set_lcr_condition_mode(LCR_COND_AUTO);
        ui_backend_data_set_lcr_range_mode(LCR_RANGE_AUTO);
        ui_backend_data_set_lcr_enabled(true);
        return HAL_OK;

    case UI_BACKEND_CMD_LCR_OPEN_CAL:
    case UI_BACKEND_CMD_LCR_SHORT_CAL:
        g_ui_fpga_backend_last_error = UI_FPGA_ERR_UNSUPPORTED;
        return HAL_ERROR;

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
    else if (cmd->domain == UI_BACKEND_DOMAIN_LCR)
    {
        st = handle_lcr_command(cmd, &actual);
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
        if (cmd->domain == UI_BACKEND_DOMAIN_AWG)
        {
            s_backend.awg_ready = false;
        }
        else if (cmd->domain == UI_BACKEND_DOMAIN_OSC)
        {
            s_backend.osc_ready = false;
        }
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
        s_backend.awg_vpp_code[ch] = awg_vpp_code_min((ui_channel_t)ch);
        s_backend.awg_vpp_actual[ch] = 0.0f;
        s_backend.awg_vpp_muted[ch] = true;
    }
    s_backend.osc_trigger_cfg = build_trigger_cfg();
    s_backend.osc_trigger_source = OSC_TRIGGER_SOURCE_CH1;
    s_backend.osc_trigger_slope = OSC_TRIGGER_SLOPE_RISING;
    s_backend.osc_time_scale = UI_FPGA_SCOPE_DEFAULT_TIME_SCALE;
    s_backend.osc_decimation = osc_decimation_from_time_scale(s_backend.osc_time_scale);
    s_backend.osc_pretrigger = UI_FPGA_SCOPE_PRETRIGGER;
    for (uint32_t ch = 0; ch < UI_CH_COUNT; ++ch)
    {
        s_backend.osc_coupling[ch] = OSC_COUPLING_DC;
        s_backend.osc_x1_range[ch] = true;
    }
}

static void retry_backend_identity_if_needed(void)
{
    static uint32_t s_last_retry_ms;
    uint32_t now;

    if (g_ui_fpga_backend_status == UI_FPGA_BACKEND_STATUS_READY) return;

    now = HAL_GetTick();
    if (s_last_retry_ms != 0U && (now - s_last_retry_ms) < UI_FPGA_IDENTITY_RETRY_MS) {
        return;
    }
    s_last_retry_ms = now;

    g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_INIT;
    if (((ensure_awg_ready() == HAL_OK) || (select_available_backend_bus() == HAL_OK)) &&
        ensure_osc_ready() == HAL_OK)
    {
        g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_READY;
    }
    else
    {
        g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_ERROR;
    }
}

void ui_fpga_backend_thread_entry(ULONG id)
{
    ui_backend_cmd_t cmd;
    TX_PARAMETER_NOT_USED(id);

    init_backend_state();
    g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_INIT;
    if (((ensure_awg_ready() == HAL_OK) || (select_available_backend_bus() == HAL_OK)) &&
        ensure_osc_ready() == HAL_OK)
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
            retry_backend_identity_if_needed();
            sleep_ticks(UI_FPGA_IDLE_SLEEP_TICKS);
        }
    }
}
