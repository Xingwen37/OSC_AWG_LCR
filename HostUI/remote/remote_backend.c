/**
 * @file remote_backend.c
 *
 * RC-protocol client logic (see remote_backend.h).
 *
 * Thread notes: forward() and poll_readings() run on the LVGL thread;
 * response callbacks run on the remote_link worker thread. Everything the
 * callbacks touch is thread-safe by design — ui_backend_cmd_ack/reject and
 * ui_backend_data_set_* take UI_LOCK (an SRWLOCK on PC), and the FPGA info
 * globals are plain word-sized flags.
 */

#include "remote_backend.h"
#include "remote_link.h"
#include "lcr_inject.h"   /* baseline + drift flag for continuous LCR writes */

#include "bridge/ui_backend_data.h"
#include "bridge/ui_fpga_backend.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>   /* GetTickCount for poll pacing */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RB_POLL_PERIOD_MS   200U
#define RB_CMD_TIMEOUT_MS   1500U
#define RB_SLOW_TIMEOUT_MS  8000U   /* SINGLE / AUTO: capture can be slow  */
#define RB_LINK_MARGIN_MS   1000U   /* link waits a bit longer than the MCU */
#define RB_LCR_DRIFT_PERIOD_MS 250U /* continuous RC:LCRSET cadence in drift */

/* Reject code reported to the UI when the link itself failed (as opposed
 * to a device-side rejection, which carries the device's backend code). */
#define RB_CODE_LINK_DOWN   (-100)

static remote_backend_mode_t s_forced_mode = REMOTE_BACKEND_MODE_REMOTE;

void remote_backend_set_mode(remote_backend_mode_t mode)
{
    s_forced_mode = mode;
}

remote_backend_mode_t remote_backend_get_mode(void)
{
    if (s_forced_mode == REMOTE_BACKEND_MODE_LOCAL) {
        return REMOTE_BACKEND_MODE_LOCAL;
    }
    return remote_link_is_connected() ? REMOTE_BACKEND_MODE_REMOTE
                                      : REMOTE_BACKEND_MODE_LOCAL;
}

/* ---- key=value response parsing --------------------------------------------- */

static const char *kv_find(const char *line, const char *key)
{
    size_t key_len = strlen(key);
    const char *p = line;
    while ((p = strstr(p, key)) != NULL) {
        bool at_start = (p == line) || (p[-1] == ' ');
        if (at_start && p[key_len] == '=') {
            return p + key_len + 1U;
        }
        p += key_len;
    }
    return NULL;
}

static bool kv_float(const char *line, const char *key, float *out)
{
    const char *v = kv_find(line, key);
    if (v == NULL) return false;
    char *end = NULL;
    float f = strtof(v, &end);
    if (end == v) return false;
    *out = f;
    return true;
}

static bool kv_long(const char *line, const char *key, long *out)
{
    const char *v = kv_find(line, key);
    if (v == NULL) return false;
    char *end = NULL;
    long l = strtol(v, &end, 0);   /* base 0: handles 0x.. for INFO */
    if (end == v) return false;
    *out = l;
    return true;
}

/* ---- CONTROL: forward UI commands ------------------------------------------- */

static bool cmd_is_slow(ui_backend_cmd_type_t type)
{
    return type == UI_BACKEND_CMD_OSC_SINGLE ||
           type == UI_BACKEND_CMD_OSC_AUTO;
}

/* Worker-thread callback: translate the device response into the local
 * ack/reject the UI is polling on. ctx carries the local seq. */
static void forward_response_cb(bool ok, const char *response, void *ctx)
{
    uint32_t local_seq = (uint32_t)(uintptr_t)ctx;

    if (!ok || response == NULL) {
        (void)ui_backend_cmd_reject(local_seq, UI_BACKEND_ERR_TIMEOUT,
                                    RB_CODE_LINK_DOWN);
        return;
    }

    if (strncmp(response, "OK CMD", 6U) == 0) {
        float actual = 0.0f;
        long code = 0;
        (void)kv_float(response, "actual", &actual);
        (void)kv_long(response, "code", &code);
        (void)ui_backend_cmd_ack(local_seq, actual, (int32_t)code);
    } else {
        long code = 0;
        (void)kv_long(response, "code", &code);
        const char *state = kv_find(response, "state");
        bool timed_out = (state != NULL) && (strncmp(state, "timeout", 7U) == 0);
        (void)ui_backend_cmd_reject(local_seq,
                                    timed_out ? UI_BACKEND_ERR_TIMEOUT
                                              : UI_BACKEND_ERR_REJECTED,
                                    (int32_t)code);
    }
}

bool remote_backend_forward(const ui_backend_cmd_t *cmd)
{
    if (cmd == NULL ||
        remote_backend_get_mode() != REMOTE_BACKEND_MODE_REMOTE) {
        return false;
    }

    uint32_t rc_timeout = cmd_is_slow(cmd->type) ? RB_SLOW_TIMEOUT_MS
                                                 : RB_CMD_TIMEOUT_MS;
    char line[192];
    (void)snprintf(line, sizeof(line),
                   "RC:CMD d=%u t=%u ch=%u p=%u f=%.9g i=%ld u=%lu timeout=%lu",
                   (unsigned)cmd->domain,
                   (unsigned)cmd->type,
                   (unsigned)cmd->channel,
                   (unsigned)cmd->param_id,
                   (double)cmd->value_f32,
                   (long)cmd->value_i32,
                   (unsigned long)cmd->value_u32,
                   (unsigned long)rc_timeout);

    return remote_link_submit(line, rc_timeout + RB_LINK_MARGIN_MS,
                              forward_response_cb,
                              (void *)(uintptr_t)cmd->seq);
}

/* ---- READBACK: RC:GET polling ------------------------------------------------ */

static void get_lcr_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK LCR", 6U) != 0) return;

    float value, q, d, esr, z, theta, freq, level;
    long primary, en, eq, rng, cond;
    if (kv_float(r, "value", &value) && kv_float(r, "q", &q) &&
        kv_float(r, "d", &d) && kv_float(r, "esr", &esr) &&
        kv_float(r, "z", &z) && kv_float(r, "theta", &theta)) {
        /* Device value is already in display base units (nF/mH/Ohm) — the
         * data-layer convention is identical on both ends, pass through. */
        ui_backend_data_set_lcr_measurement(value, q, d, esr, z, theta);
    }
    if (kv_long(r, "primary", &primary)) {
        ui_backend_data_set_lcr_primary((lcr_primary_t)primary);
    }
    if (kv_float(r, "freq", &freq))   ui_backend_data_set_lcr_test_freq(freq);
    if (kv_float(r, "level", &level)) ui_backend_data_set_lcr_test_level(level);
    if (kv_long(r, "eq", &eq))        ui_backend_data_set_lcr_equiv((lcr_equiv_t)eq);
    if (kv_long(r, "rng", &rng))      ui_backend_data_set_lcr_range_mode((lcr_range_mode_t)rng);
    if (kv_long(r, "cond", &cond))    ui_backend_data_set_lcr_condition_mode((lcr_condition_mode_t)cond);
    if (kv_long(r, "en", &en))        ui_backend_data_set_lcr_enabled(en != 0);
}

static void get_meas_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK MEAS", 7U) != 0) return;

    long ch_1based;
    if (!kv_long(r, "ch", &ch_1based) || ch_1based < 1 || ch_1based > UI_CH_COUNT) return;
    ui_channel_t ch = (ui_channel_t)(ch_1based - 1);

    static const char *const KEYS[OSC_MEAS_BTN_COUNT] = {
        "freq", "min", "max", "avg", "vpp", "up", "down", "duty"
    };
    for (int i = 0; i < OSC_MEAS_BTN_COUNT; i++) {
        float v;
        if (kv_float(r, KEYS[i], &v)) {
            ui_backend_data_set_osc_measurement(ch, i, v);
        }
    }
}

static void get_osc_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK OSC ", 7U) != 0) return;

    long run, acq, tmode, tsrc, tslope;
    float tscale, toffset;
    if (kv_long(r, "run", &run))       ui_backend_data_set_osc_running(run != 0);
    if (kv_long(r, "acq", &acq))       ui_backend_data_set_osc_acq_status((osc_acq_status_t)acq);
    if (kv_float(r, "tscale", &tscale)) ui_backend_data_set_osc_time_scale(tscale);
    if (kv_float(r, "toffset", &toffset)) ui_backend_data_set_osc_time_offset(toffset);
    if (kv_long(r, "tmode", &tmode))   ui_backend_data_set_osc_trigger_mode((osc_trigger_mode_t)tmode);
    if (kv_long(r, "tsrc", &tsrc))     ui_backend_data_set_osc_trigger_source((osc_trigger_source_t)tsrc);
    if (kv_long(r, "tslope", &tslope)) ui_backend_data_set_osc_trigger_slope((osc_trigger_slope_t)tslope);
}

static void get_oscch_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK OSCCH", 8U) != 0) return;

    long ch_1based;
    if (!kv_long(r, "ch", &ch_1based) || ch_1based < 1 || ch_1based > UI_CH_COUNT) return;
    ui_channel_t ch = (ui_channel_t)(ch_1based - 1);

    long en, wave, coup, x10;
    float vscale, voffset, tlevel;
    if (kv_long(r, "en", &en))          ui_backend_data_set_osc_channel_enabled(ch, en != 0);
    if (kv_long(r, "wave", &wave))      ui_backend_data_set_osc_waveform_enabled(ch, wave != 0);
    if (kv_float(r, "vscale", &vscale)) ui_backend_data_set_osc_voltage_scale(ch, vscale);
    if (kv_float(r, "voffset", &voffset)) ui_backend_data_set_osc_voltage_offset(ch, voffset);
    if (kv_long(r, "coup", &coup))      ui_backend_data_set_osc_coupling(ch, (osc_coupling_t)coup);
    if (kv_long(r, "x10", &x10))        ui_backend_data_set_osc_probe_x10(ch, x10 != 0);
    if (kv_float(r, "tlevel", &tlevel)) ui_backend_data_set_osc_trigger_level(ch, tlevel);
}

static void get_awg_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK AWG", 6U) != 0) return;

    long ch_1based;
    if (!kv_long(r, "ch", &ch_1based) || ch_1based < 1 || ch_1based > UI_CH_COUNT) return;
    ui_channel_t ch = (ui_channel_t)(ch_1based - 1);

    float freq, vpp, offset;
    long wave, en;
    if (kv_float(r, "freq", &freq))     ui_backend_data_set_awg_param(ch, AWG_PARAM_FREQ, freq);
    if (kv_float(r, "vpp", &vpp))       ui_backend_data_set_awg_param(ch, AWG_PARAM_VPP, vpp);
    if (kv_float(r, "offset", &offset)) ui_backend_data_set_awg_param(ch, AWG_PARAM_OFFSET, offset);
    if (kv_long(r, "wave", &wave))      ui_backend_data_set_awg_wave_type(ch, (awg_wave_type_t)wave);
    if (kv_long(r, "en", &en))          ui_backend_data_set_awg_channel_enabled(ch, en != 0);
}

static void get_info_cb(bool ok, const char *r, void *ctx)
{
    (void)ctx;
    if (!ok || r == NULL || strncmp(r, "OK INFO", 7U) != 0) return;

    long fpga, ver, status, clk;
    if (kv_long(r, "fpga", &fpga)) {
        g_ui_fpga_backend_fpga_id = (uint32_t)fpga;
        g_ui_fpga_backend_fpga_id_valid = fpga != 0;
    }
    if (kv_long(r, "ver", &ver)) {
        /* Real device identity replaces the local "SIM" version label. */
        g_ui_fpga_backend_fpga_version = (uint32_t)ver;
        g_ui_fpga_backend_fpga_version_valid = ver != 0;
    }
    if (kv_long(r, "status", &status)) {
        g_ui_fpga_backend_status = (uint32_t)status;
    }
    if (kv_long(r, "clk", &clk)) {
        g_ui_fpga_backend_sample_clock_hz = (uint32_t)clk;
        g_ui_fpga_backend_sample_clock_valid = clk != 0;
    }
}

/* Round-robin poll schedule. LCR and MEAS carry the live readings, so they
 * appear twice per cycle; config/state lines refresh at half the rate. */
typedef struct {
    const char *request;
    remote_link_response_cb cb;
} rb_poll_slot_t;

static const rb_poll_slot_t POLL_SLOTS[] = {
    { "RC:GET LCR",     get_lcr_cb   },
    { "RC:GET MEAS 1",  get_meas_cb  },
    { "RC:GET MEAS 2",  get_meas_cb  },
    { "RC:GET OSC",     get_osc_cb   },
    { "RC:GET LCR",     get_lcr_cb   },
    { "RC:GET MEAS 1",  get_meas_cb  },
    { "RC:GET MEAS 2",  get_meas_cb  },
    { "RC:GET OSCCH 1", get_oscch_cb },
    { "RC:GET OSCCH 2", get_oscch_cb },
    { "RC:GET AWG 1",   get_awg_cb   },
    { "RC:GET AWG 2",   get_awg_cb   },
    { "RC:GET INFO",    get_info_cb  },
};

bool remote_backend_write_lcr(float primary_display, float q, float d,
                              float esr, float z, float theta)
{
    if (remote_backend_get_mode() != REMOTE_BACKEND_MODE_REMOTE) {
        return false;
    }
    char line[192];
    (void)snprintf(line, sizeof(line),
                   "RC:LCRSET primary=%.9g q=%.9g d=%.9g esr=%.9g z=%.9g "
                   "theta=%.9g",
                   (double)primary_display, (double)q, (double)d,
                   (double)esr, (double)z, (double)theta);
    /* Fire-and-forget: the "OK LCRSET" reply is consumed and ignored by the
     * link worker; the write shows up on the next RC:GET LCR poll. */
    return remote_link_submit(line, 0U, NULL, NULL);
}

void remote_backend_drive_lcr_write(void)
{
    if (remote_backend_get_mode() != REMOTE_BACKEND_MODE_REMOTE) {
        return;
    }

    /* Only stream while a manual baseline is set AND drift is on. A plain
     * Apply (drift off) is a one-shot write handled by the panel. */
    lcr_inject_values_t base;
    bool drift_on, manual;
    lcr_inject_get(&base, &drift_on, &manual);
    if (!manual || !drift_on) {
        return;
    }

    static uint32_t s_last_ms;
    uint32_t now = GetTickCount();
    if ((now - s_last_ms) < RB_LCR_DRIFT_PERIOD_MS) {
        return;
    }
    /* Share the serial link fairly with the readback poll. */
    if (remote_link_pending() != 0U) {
        return;
    }
    s_last_ms = now;

    /* Wobble around the injected baseline (same shape as the local mock's
     * MANUAL-mode drift). Baseline is SI; primary is converted to display
     * units for the device. */
    static float s_phase;
    float w = sinf(s_phase);
    s_phase += 0.35f;

    float primary = base.primary * (1.0f + 0.003f * w);
    float q       = base.q       * (1.0f + 0.008f * w);
    float d       = base.d       * (1.0f + 0.010f * w);
    float esr     = base.esr     * (1.0f + 0.008f * w);
    float z       = base.z       * (1.0f + 0.003f * w);
    float theta   = base.theta   + 0.2f * w;

    (void)remote_backend_write_lcr(lcr_inject_primary_si_to_display(primary),
                                   q, d, esr, z, theta);
}

void remote_backend_poll_readings(void)
{
    static uint32_t s_last_ms;
    static uint32_t s_slot;
    static bool s_was_remote;

    bool is_remote = remote_backend_get_mode() == REMOTE_BACKEND_MODE_REMOTE;
    if (!is_remote) {
        if (s_was_remote) {
            /* Fell back to LOCAL: restore the local mock identity label. */
            s_was_remote = false;
        }
        return;
    }
    s_was_remote = true;

    uint32_t now = GetTickCount();
    if ((now - s_last_ms) < RB_POLL_PERIOD_MS) return;

    /* Don't stack polls behind in-flight commands or a slow link. */
    if (remote_link_pending() != 0U) return;

    s_last_ms = now;
    const rb_poll_slot_t *slot = &POLL_SLOTS[s_slot];
    s_slot = (s_slot + 1U) % (sizeof(POLL_SLOTS) / sizeof(POLL_SLOTS[0]));
    (void)remote_link_submit(slot->request, 0U, slot->cb, NULL);
}
