/**
 * @file ui_mock_backend.c
 *
 * Simulated instrument backend for the PC build. Mirrors the command
 * semantics of bridge/ui_fpga_backend.c (ack/reject + ui_backend_data
 * writeback) without any hardware:
 *
 *   - OSC:  Run/Stop/Single/Auto/Clear generate synthetic waveform frames
 *           (phase-scrolling sine on CH1, square on CH2) committed through
 *           the same osc_data double buffer the FPGA path uses. Run mode
 *           re-generates a frame every ~33 ms so the trace visibly scrolls.
 *   - AWG:  parameter/wave-type/enable commands are validated and echoed
 *           back into awg_data, like the hardware path does after a
 *           successful FPGA write.
 *   - LCR:  identical writeback logic to handle_lcr_command() on the MCU,
 *           plus slowly-drifting fake measurement values while enabled.
 *
 * Also defines the g_ui_fpga_backend_* status globals that
 * views/view_osc_wave_display.c reads (FPGA version label shows a fake
 * "SIM" identity).
 *
 * Future MCU-sync hook: mock_process_command() is the single dispatch point
 * for every UI command. Forwarding each popped command over TCP/WiFi to the
 * real instrument is a one-line insertion there.
 */

#include "ui_mock_backend.h"

#include "lcr_inject.h"
#include "remote_backend.h"

#include "bridge/ui_fpga_backend.h"
#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_backend_data.h"
#include "common/ui_osc_meta.h"
#include "lvgl.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

/* ---- Status globals declared in bridge/ui_fpga_backend.h ---------------- */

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

/* Declared by compat/aiwb2_lua_service.h — no WiFi on PC, stays empty so the
 * wave-area status label omits the IP. */
volatile char g_aiwb2_lua_service_sta_ip[16];

/* ---- Tuning (mirrors the UI_FPGA_* constants in ui_fpga_backend.c) ------ */

#define MOCK_SCOPE_CAPTURE_DEPTH     4096U
#define MOCK_SCOPE_DISPLAY_POINTS    512U
#define MOCK_SCOPE_DEFAULT_TIME_SCALE 0.00001f
#define MOCK_CMD_TIMEOUT_MS          60000U
#define MOCK_RUN_FRAME_PERIOD_MS     33U
#define MOCK_LCR_MEAS_PERIOD_MS      200U
#define MOCK_TIMER_PERIOD_MS         5U

/* Fake identity shown by the wave-area perf label ("FPGA v0x..."). */
#define MOCK_FPGA_ID       0x53494D30UL /* "SIM0" */
#define MOCK_FPGA_VERSION  0x53494D00UL /* "SIM\0" */

/* Mock backend error codes (reported through ui_backend_cmd_reject). */
#define MOCK_ERR_NONE         0U
#define MOCK_ERR_INVALID_ARG  1U
#define MOCK_ERR_UNSUPPORTED  2U
#define MOCK_ERR_INVALID_CMD  3U

typedef struct {
    bool  osc_run_enabled;
    float osc_time_scale;
    float osc_phase;          /* radians, advanced每帧 → 波形滚动 */
    uint32_t last_frame_ms;
    uint32_t last_lcr_ms;

    /* LCR state tracked so fake measurements match the selected function */
    lcr_primary_t lcr_primary;
    bool lcr_enabled;
    float lcr_wobble;         /* slow drift phase for fake readings */
    uint32_t last_inject_dirty; /* last consumed lcr_inject_dirty() value */
} mock_state_t;

static mock_state_t s_mock;

/* ---- Synthetic waveform generation -------------------------------------- */

/* One capture frame: CH1 = two-tone sine (same shape family as the TEST LUT
 * in osc_wave_source.c) with a moving phase, CH2 = square wave, also phase
 * shifted. 8-bit unsigned samples, mid-scale 128 — the format the FPGA path
 * commits. */
static void mock_generate_frame(void)
{
    uint8_t *back1 = ui_backend_data_osc_waveform_back_buffer(UI_CH_1);
    uint8_t *back2 = ui_backend_data_osc_waveform_back_buffer(UI_CH_2);
    if (back1 == NULL || back2 == NULL) return;

    const float two_pi = 6.2831853f;
    const float cycles = 5.0f;   /* cycles across one display window */
    const float pts_per_cycle = (float)MOCK_SCOPE_DISPLAY_POINTS / cycles;

    for (uint32_t i = 0; i < MOCK_SCOPE_CAPTURE_DEPTH; i++) {
        float t = (float)i / pts_per_cycle;
        float angle = two_pi * t + s_mock.osc_phase;

        float v = 0.80f * sinf(angle) + 0.20f * sinf(4.0f * angle);
        back1[i] = (uint8_t)(128.0f + 100.0f * v);

        float frac = angle / two_pi;
        frac -= floorf(frac);
        back2[i] = (frac < 0.5f) ? 208U : 48U;
    }

    ui_backend_data_osc_waveform_commit(UI_CH_1, MOCK_SCOPE_CAPTURE_DEPTH);
    ui_backend_data_osc_waveform_commit(UI_CH_2, MOCK_SCOPE_CAPTURE_DEPTH);

    /* Same centered display window the FPGA backend publishes after a
     * capture (set_center_display_window). */
    ui_backend_data_set_osc_display_window(
        (MOCK_SCOPE_CAPTURE_DEPTH - MOCK_SCOPE_DISPLAY_POINTS) / 2U,
        MOCK_SCOPE_DISPLAY_POINTS,
        s_mock.osc_time_scale);

    s_mock.osc_phase += 0.35f;
    if (s_mock.osc_phase > two_pi) s_mock.osc_phase -= two_pi;
}

static void mock_clear_scope(void)
{
    uint8_t *back1 = ui_backend_data_osc_waveform_back_buffer(UI_CH_1);
    uint8_t *back2 = ui_backend_data_osc_waveform_back_buffer(UI_CH_2);

    s_mock.osc_run_enabled = false;
    if (back1 != NULL && back2 != NULL) {
        memset(back1, 128, MOCK_SCOPE_CAPTURE_DEPTH);
        memset(back2, 128, MOCK_SCOPE_CAPTURE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_1, MOCK_SCOPE_CAPTURE_DEPTH);
        ui_backend_data_osc_waveform_commit(UI_CH_2, MOCK_SCOPE_CAPTURE_DEPTH);
        ui_backend_data_set_osc_display_window(
            (MOCK_SCOPE_CAPTURE_DEPTH - MOCK_SCOPE_DISPLAY_POINTS) / 2U,
            MOCK_SCOPE_DISPLAY_POINTS,
            s_mock.osc_time_scale);
    }
    ui_backend_data_set_osc_running(false);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
}

static void mock_stop_scope_run(void)
{
    s_mock.osc_run_enabled = false;
    ui_backend_data_set_osc_running(false);
    ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
}

/* ---- Command handlers (same validation/writeback as ui_fpga_backend.c) -- */

static bool mock_handle_osc(const ui_backend_cmd_t *cmd, float *actual)
{
    switch (cmd->type)
    {
    case UI_BACKEND_CMD_OSC_SET_TRIGGER_SOURCE:
        if (cmd->value_u32 >= OSC_TRIGGER_SOURCE_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        return true;

    case UI_BACKEND_CMD_OSC_SET_TRIGGER_SLOPE:
        if (cmd->value_u32 >= OSC_TRIGGER_SLOPE_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        return true;

    case UI_BACKEND_CMD_OSC_SET_COUPLING:
        if (cmd->channel >= UI_CH_COUNT || cmd->value_u32 > OSC_COUPLING_AC) {
            g_ui_fpga_backend_last_error = MOCK_ERR_UNSUPPORTED;
            return false;
        }
        return true;

    case UI_BACKEND_CMD_OSC_SET_INPUT_RANGE:
        if (cmd->channel >= UI_CH_COUNT ||
            (cmd->value_u32 != 1UL && cmd->value_u32 != 10UL)) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_osc_probe_x10(cmd->channel, cmd->value_u32 == 10UL);
        return true;

    case UI_BACKEND_CMD_OSC_SET_TIME_SCALE:
        if (cmd->value_f32 <= 0.0f) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        s_mock.osc_time_scale = cmd->value_f32;
        ui_backend_data_set_osc_time_scale(s_mock.osc_time_scale);
        if (actual != NULL) *actual = s_mock.osc_time_scale;
        return true;

    case UI_BACKEND_CMD_OSC_SINGLE:
        mock_stop_scope_run();
        ui_backend_data_set_osc_running(true);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        mock_generate_frame();
        ui_backend_data_set_osc_running(false);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
        return true;

    case UI_BACKEND_CMD_OSC_AUTO:
        /* No real signal to measure — behave like a successful auto-set on
         * the current timebase: one fresh capture, status READY. */
        mock_stop_scope_run();
        ui_backend_data_set_osc_time_scale(s_mock.osc_time_scale);
        mock_generate_frame();
        ui_backend_data_set_osc_running(false);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_READY);
        return true;

    case UI_BACKEND_CMD_OSC_CLEAR:
        mock_clear_scope();
        return true;

    case UI_BACKEND_CMD_OSC_SET_RUNNING:
        if (cmd->value_u32 != 0UL) {
            s_mock.osc_run_enabled = true;
            ui_backend_data_set_osc_running(true);
            ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        } else {
            mock_stop_scope_run();
        }
        return true;

    case UI_BACKEND_CMD_OSC_DEFAULT:
        mock_stop_scope_run();
        return true;

    case UI_BACKEND_CMD_OSC_SET_TRIGGER_LEVEL:
    case UI_BACKEND_CMD_OSC_SET_TIME_OFFSET:
    case UI_BACKEND_CMD_OSC_SET_VOLTAGE_SCALE:
    case UI_BACKEND_CMD_OSC_SET_VOLTAGE_OFFSET:
    case UI_BACKEND_CMD_OSC_SET_CHANNEL_ENABLED:
    case UI_BACKEND_CMD_OSC_SET_WAVEFORM_ENABLED:
    case UI_BACKEND_CMD_OSC_SET_ACQUIRE_MODE:
    case UI_BACKEND_CMD_OSC_SET_MEAS_TYPES:
    case UI_BACKEND_CMD_OSC_SET_TRIGGER_MODE:
        return true;

    default:
        g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_CMD;
        return false;
    }
}

static bool mock_handle_awg(const ui_backend_cmd_t *cmd, float *actual)
{
    ui_channel_t ch = cmd->channel;
    if (ch >= UI_CH_COUNT) {
        g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
        return false;
    }

    switch (cmd->type)
    {
    case UI_BACKEND_CMD_AWG_SET_PARAM:
        if (cmd->param_id == AWG_PARAM_FREQ) {
            float hz = cmd->value_f32;
            if (hz < 1.0f || hz > 50000000.0f) {
                g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
                return false;
            }
            /* Hardware rounds to integer Hz — do the same so the displayed
             * "actual" matches MCU behaviour. */
            float actual_hz = (float)((uint32_t)(hz + 0.5f));
            if (actual != NULL) *actual = actual_hz;
            ui_backend_data_set_awg_param(ch, AWG_PARAM_FREQ, actual_hz);
            return true;
        }
        if (cmd->param_id == AWG_PARAM_VPP) {
            if (cmd->value_f32 < 0.0f) {
                g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
                return false;
            }
            ui_backend_data_set_awg_param(ch, AWG_PARAM_VPP, cmd->value_f32);
            return true;
        }
        if (cmd->param_id == AWG_PARAM_OFFSET) {
            ui_backend_data_set_awg_param(ch, AWG_PARAM_OFFSET, cmd->value_f32);
            return true;
        }
        g_ui_fpga_backend_last_error = MOCK_ERR_UNSUPPORTED;
        return false;

    case UI_BACKEND_CMD_AWG_SET_WAVE_TYPE:
        if ((awg_wave_type_t)cmd->value_u32 >= AWG_WAVE_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_awg_wave_type(ch, (awg_wave_type_t)cmd->value_u32);
        return true;

    case UI_BACKEND_CMD_AWG_SET_CHANNEL_ENABLED:
        ui_backend_data_set_awg_channel_enabled(ch, cmd->value_u32 != 0UL);
        return true;

    default:
        g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_CMD;
        return false;
    }
}

static bool mock_handle_lcr(const ui_backend_cmd_t *cmd)
{
    switch (cmd->type)
    {
    case UI_BACKEND_CMD_LCR_SET_PRIMARY:
        if (cmd->value_u32 >= LCR_PRIMARY_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        s_mock.lcr_primary = (lcr_primary_t)cmd->value_u32;
        ui_backend_data_set_lcr_primary(s_mock.lcr_primary);
        return true;

    case UI_BACKEND_CMD_LCR_SET_TEST_FREQ:
        if (cmd->value_f32 <= 0.0f) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_lcr_test_freq(cmd->value_f32);
        return true;

    case UI_BACKEND_CMD_LCR_SET_TEST_LEVEL:
        if (cmd->value_f32 <= 0.0f) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_lcr_test_level(cmd->value_f32);
        return true;

    case UI_BACKEND_CMD_LCR_SET_EQUIV:
        if (cmd->value_u32 >= LCR_EQ_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_lcr_equiv((lcr_equiv_t)cmd->value_u32);
        return true;

    case UI_BACKEND_CMD_LCR_SET_CONDITION_MODE:
        if (cmd->value_u32 >= LCR_COND_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_lcr_condition_mode((lcr_condition_mode_t)cmd->value_u32);
        return true;

    case UI_BACKEND_CMD_LCR_SET_RANGE_MODE:
        if (cmd->value_u32 >= LCR_RANGE_COUNT) {
            g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_ARG;
            return false;
        }
        ui_backend_data_set_lcr_range_mode((lcr_range_mode_t)cmd->value_u32);
        return true;

    case UI_BACKEND_CMD_LCR_SET_ENABLED:
        s_mock.lcr_enabled = cmd->value_u32 != 0UL;
        ui_backend_data_set_lcr_enabled(s_mock.lcr_enabled);
        return true;

    case UI_BACKEND_CMD_LCR_DEFAULT:
        s_mock.lcr_primary = LCR_PRIMARY_C;
        s_mock.lcr_enabled = true;
        ui_backend_data_set_lcr_primary(LCR_PRIMARY_C);
        ui_backend_data_set_lcr_equiv(LCR_EQ_SERIES);
        ui_backend_data_set_lcr_condition_mode(LCR_COND_AUTO);
        ui_backend_data_set_lcr_range_mode(LCR_RANGE_AUTO);
        ui_backend_data_set_lcr_enabled(true);
        return true;

    case UI_BACKEND_CMD_LCR_OPEN_CAL:
    case UI_BACKEND_CMD_LCR_SHORT_CAL:
        /* Calibration succeeds instantly against a simulated fixture. */
        return true;

    default:
        g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_CMD;
        return false;
    }
}

/* Single dispatch point for every command popped from the UI queue. */
static void mock_process_command(const ui_backend_cmd_t *cmd)
{
    bool ok;
    float actual = cmd->value_f32;

    /* REMOTE mode: forward the command to the real instrument over the
     * WiFi Lua channel. When the (currently stubbed) forwarder accepts the
     * command it also acks/rejects the seq itself — skip the local mock.
     * The stub always returns false, so behaviour is unchanged for now. */
    if (remote_backend_forward(cmd)) {
        return;
    }

    g_ui_fpga_backend_last_cmd_seq = cmd->seq;
    g_ui_fpga_backend_last_error = MOCK_ERR_NONE;

    if (cmd->domain == UI_BACKEND_DOMAIN_AWG) {
        ok = mock_handle_awg(cmd, &actual);
    } else if (cmd->domain == UI_BACKEND_DOMAIN_OSC) {
        ok = mock_handle_osc(cmd, &actual);
    } else if (cmd->domain == UI_BACKEND_DOMAIN_LCR) {
        ok = mock_handle_lcr(cmd);
    } else {
        ok = false;
        g_ui_fpga_backend_last_error = MOCK_ERR_INVALID_CMD;
    }

    if (ok) {
        (void)ui_backend_cmd_ack(cmd->seq, actual,
                                 (int32_t)g_ui_fpga_backend_last_error);
    } else {
        g_ui_fpga_backend_last_reject_seq = cmd->seq;
        g_ui_fpga_backend_last_reject_error = g_ui_fpga_backend_last_error;
        (void)ui_backend_cmd_reject(cmd->seq, UI_BACKEND_ERR_REJECTED,
                                    (int32_t)g_ui_fpga_backend_last_error);
    }
}

/* ---- Fake LCR measurements ---------------------------------------------- */

static void mock_push_lcr(const lcr_inject_values_t *v)
{
    /* Injection state is SI; the data layer keeps the primary reading in
     * display base units (nF/mH/Ohm depending on the selected function). */
    ui_backend_data_set_lcr_measurement(
        lcr_inject_primary_si_to_display(v->primary),
        v->q, v->d, v->esr, v->z, v->theta);
}

/* One drift step. AUTO mode keeps the original built-in function-dependent
 * baseline; MANUAL mode wobbles around the injected baseline. */
static void mock_update_lcr_measurement(void)
{
    lcr_inject_values_t v;
    bool drift_on, manual;
    lcr_inject_get(&v, &drift_on, &manual);

    float wobble = sinf(s_mock.lcr_wobble);
    s_mock.lcr_wobble += 0.13f;

    if (!manual) {
        float primary;
        switch (s_mock.lcr_primary)
        {
        case LCR_PRIMARY_L: primary = 1.5e-3f  * (1.0f + 0.004f * wobble); break;
        case LCR_PRIMARY_R: primary = 995.0f   * (1.0f + 0.002f * wobble); break;
        case LCR_PRIMARY_Z: primary = 1002.0f  * (1.0f + 0.002f * wobble); break;
        case LCR_PRIMARY_C:
        default:            primary = 100.0e-9f * (1.0f + 0.003f * wobble); break;
        }
        v.primary = primary;
        v.q       = 12.5f  + 0.1f   * wobble;
        v.d       = 0.08f  + 0.001f * wobble;
        v.esr     = 1.25f  + 0.01f  * wobble;
        v.z       = 159.2f + 0.5f   * wobble;
        v.theta   = -87.1f + 0.2f   * wobble;
    } else {
        v.primary *= 1.0f + 0.003f * wobble;
        v.q       *= 1.0f + 0.008f * wobble;
        v.d       *= 1.0f + 0.010f * wobble;
        v.esr     *= 1.0f + 0.008f * wobble;
        v.z       *= 1.0f + 0.003f * wobble;
        v.theta   += 0.2f * wobble;
    }
    mock_push_lcr(&v);
}

/* ---- Periodic service (lv_timer on the GUI thread) ---------------------- */

static void mock_timer_cb(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    uint32_t now = lv_tick_get();
    ui_backend_cmd_t cmd;

    g_ui_fpga_backend_ticks++;
    (void)ui_backend_cmd_mark_timeouts(now, MOCK_CMD_TIMEOUT_MS);

    /* Remote readback pump + continuous LCR drift write (REMOTE mode only;
     * both rate-limited internally). Link heartbeat/reconnect runs on the
     * remote_link worker thread. */
    remote_backend_poll_readings();
    remote_backend_drive_lcr_write();

    while (ui_backend_cmd_pop(&cmd)) {
        mock_process_command(&cmd);
    }

    /* REMOTE mode: the device owns all state and readings (pushed back by
     * remote_backend_poll_readings) — suppress every local generator so the
     * mock doesn't fight the polled values. */
    if (remote_backend_get_mode() == REMOTE_BACKEND_MODE_REMOTE) {
        return;
    }

    if (s_mock.osc_run_enabled &&
        (now - s_mock.last_frame_ms) >= MOCK_RUN_FRAME_PERIOD_MS) {
        s_mock.last_frame_ms = now;
        ui_backend_data_set_osc_running(true);
        ui_backend_data_set_osc_acq_status(OSC_ACQ_STATUS_RUNNING);
        mock_generate_frame();
    }

    /* LCR injection intake. A manual SET (drift off) is pushed exactly once,
     * regardless of whether the UI has enabled the LCR module — so injected
     * values are already in the data layer when the panel is opened. */
    {
        uint32_t inject_dirty = lcr_inject_dirty();
        if (inject_dirty != s_mock.last_inject_dirty) {
            s_mock.last_inject_dirty = inject_dirty;

            lcr_inject_values_t v;
            bool drift_on, manual;
            lcr_inject_get(&v, &drift_on, &manual);
            if (manual && !drift_on) {
                mock_push_lcr(&v);
                s_mock.last_lcr_ms = now;
            }
        }
    }

    if (s_mock.lcr_enabled &&
        (now - s_mock.last_lcr_ms) >= MOCK_LCR_MEAS_PERIOD_MS) {
        bool drift_on;
        lcr_inject_get(NULL, &drift_on, NULL);
        if (drift_on) {
            s_mock.last_lcr_ms = now;
            mock_update_lcr_measurement();
        }
    }
}

void ui_mock_backend_init(void)
{
    memset(&s_mock, 0, sizeof(s_mock));
    s_mock.osc_time_scale = MOCK_SCOPE_DEFAULT_TIME_SCALE;
    s_mock.lcr_primary = LCR_PRIMARY_C;
    s_mock.lcr_enabled = false;

    g_ui_fpga_backend_status = UI_FPGA_BACKEND_STATUS_READY;
    g_ui_fpga_backend_fpga_id = MOCK_FPGA_ID;
    g_ui_fpga_backend_fpga_id_valid = 1;
    g_ui_fpga_backend_fpga_version = MOCK_FPGA_VERSION;
    g_ui_fpga_backend_fpga_version_valid = 1;
    g_ui_fpga_backend_sample_clock_hz = 250000000UL;
    g_ui_fpga_backend_sample_clock_valid = 1;

    lv_timer_create(mock_timer_cb, MOCK_TIMER_PERIOD_MS, NULL);
}
