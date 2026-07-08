/**
 * @file aiwb2_rc.c
 *
 * RC line-protocol implementation (see aiwb2_rc.h for the wire format).
 *
 * Runs on the WiFi Lua Thread. RC:CMD blocks that thread while waiting for
 * the FPGA backend ack (10 ms poll, same pattern as lua_bindings_wait) —
 * acceptable because the service processes commands serially anyway and
 * the PC host also serializes its requests.
 */

#include "aiwb2_rc.h"

#include "bridge/ui_backend_cmd.h"
#include "bridge/ui_fpga_backend.h"
#include "data/awg_data.h"
#include "data/lcr_data.h"
#include "data/osc_data.h"

#include "stm32n6xx_hal.h"
#include "tx_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RC_CMD_DEFAULT_TIMEOUT_MS 1500U
#define RC_CMD_MAX_TIMEOUT_MS     20000U
#define RC_WAIT_POLL_TICKS        10U
#define RC_LINE_MAX               240U

/* ---- RC:CMD --------------------------------------------------------------- */

typedef struct {
    uint32_t domain;
    uint32_t type;
    uint32_t channel;
    uint32_t param;
    float value_f32;
    int32_t value_i32;
    uint32_t value_u32;
    uint32_t timeout_ms;
} rc_cmd_args_t;

/* Parse "key=value" tokens. Unknown keys are an error (protects against
 * silent typos on the host side). Returns false on malformed input. */
static bool rc_parse_cmd_args(char *args, rc_cmd_args_t *out)
{
    memset(out, 0, sizeof(*out));
    out->channel = (uint32_t)UI_CH_NONE;
    out->timeout_ms = RC_CMD_DEFAULT_TIMEOUT_MS;

    char *save = NULL;
    for (char *tok = strtok_r(args, " \t", &save); tok != NULL;
         tok = strtok_r(NULL, " \t", &save)) {
        char *eq = strchr(tok, '=');
        if (eq == NULL) {
            return false;
        }
        *eq = '\0';
        const char *key = tok;
        const char *val = eq + 1;
        char *end = NULL;

        if (strcmp(key, "f") == 0) {
            out->value_f32 = strtof(val, &end);
        } else if (strcmp(key, "i") == 0) {
            out->value_i32 = (int32_t)strtol(val, &end, 10);
        } else {
            uint32_t v = (uint32_t)strtoul(val, &end, 10);
            if (strcmp(key, "d") == 0)            out->domain = v;
            else if (strcmp(key, "t") == 0)       out->type = v;
            else if (strcmp(key, "ch") == 0)      out->channel = v;
            else if (strcmp(key, "p") == 0)       out->param = v;
            else if (strcmp(key, "u") == 0)       out->value_u32 = v;
            else if (strcmp(key, "timeout") == 0) out->timeout_ms = v;
            else return false;
        }
        if ((end == NULL) || (end == val) || (*end != '\0')) {
            return false;
        }
    }

    if ((out->domain == (uint32_t)UI_BACKEND_DOMAIN_NONE) ||
        (out->domain > (uint32_t)UI_BACKEND_DOMAIN_LCR) ||
        (out->type == (uint32_t)UI_BACKEND_CMD_NONE) ||
        (out->type > (uint32_t)UI_BACKEND_CMD_LCR_SHORT_CAL)) {
        return false;
    }
    if (out->timeout_ms > RC_CMD_MAX_TIMEOUT_MS) {
        out->timeout_ms = RC_CMD_MAX_TIMEOUT_MS;
    }
    return true;
}

static const char *rc_state_text(ui_backend_cmd_state_t state)
{
    switch (state) {
    case UI_BACKEND_CMD_ACKED:     return "acked";
    case UI_BACKEND_CMD_REJECTED:  return "rejected";
    case UI_BACKEND_CMD_TIMED_OUT: return "timeout";
    case UI_BACKEND_CMD_PENDING:   return "pending";
    default:                       return "idle";
    }
}

static void rc_command(uint32_t link_id, char *args, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    rc_cmd_args_t a;

    if (!rc_parse_cmd_args(args, &a)) {
        reply(link_id, "ERR CMD state=submit code=-1");
        return;
    }

    uint32_t seq = 0U;
    ui_backend_result_t result = ui_backend_cmd_submit_value_tracked(
        (ui_backend_domain_t)a.domain,
        (ui_backend_cmd_type_t)a.type,
        (ui_channel_t)a.channel,
        (uint16_t)a.param,
        a.value_f32,
        a.value_i32,
        a.value_u32,
        &seq);
    if (result != UI_BACKEND_OK) {
        (void)snprintf(line, sizeof(line), "ERR CMD state=submit code=%d",
                       (int)result);
        reply(link_id, line);
        return;
    }

    /* Synchronous wait for the FPGA backend, lua_bindings_wait pattern. */
    uint32_t start_ms = HAL_GetTick();
    ui_backend_cmd_status_t status;
    for (;;) {
        if (!ui_backend_cmd_status(seq, &status)) {
            (void)snprintf(line, sizeof(line),
                           "ERR CMD seq=%lu state=lost code=0",
                           (unsigned long)seq);
            reply(link_id, line);
            return;
        }
        if (status.state != UI_BACKEND_CMD_PENDING) {
            break;
        }
        if ((HAL_GetTick() - start_ms) >= a.timeout_ms) {
            (void)ui_backend_cmd_reject(seq, UI_BACKEND_ERR_TIMEOUT, 0);
            (void)ui_backend_cmd_status(seq, &status);
            break;
        }
        tx_thread_sleep(RC_WAIT_POLL_TICKS);
    }

    if (status.state == UI_BACKEND_CMD_ACKED) {
        (void)snprintf(line, sizeof(line),
                       "OK CMD seq=%lu state=acked actual=%.6g code=%ld",
                       (unsigned long)seq,
                       (double)status.actual_value,
                       (long)status.backend_code);
    } else {
        (void)snprintf(line, sizeof(line),
                       "ERR CMD seq=%lu state=%s code=%ld",
                       (unsigned long)seq,
                       rc_state_text(status.state),
                       (long)status.backend_code);
    }
    reply(link_id, line);
}

/* ---- RC:GET --------------------------------------------------------------- */

/* Parse a 1-based channel argument; returns false if absent/invalid. */
static bool rc_parse_channel(const char *args, ui_channel_t *out)
{
    char *end = NULL;
    unsigned long ch = strtoul(args, &end, 10);
    if ((end == args) || (ch < 1UL) || (ch > (unsigned long)UI_CH_COUNT)) {
        return false;
    }
    *out = (ui_channel_t)(ch - 1UL);
    return true;
}

static void rc_get_lcr(uint32_t link_id, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    lcr_state_t st;
    lcr_data_snapshot(&st);

    (void)snprintf(line, sizeof(line),
                   "OK LCR ver=%lu primary=%d value=%.6g q=%.6g d=%.6g "
                   "esr=%.6g z=%.6g theta=%.6g freq=%.6g level=%.6g "
                   "en=%d eq=%d rng=%d cond=%d",
                   (unsigned long)st.version,
                   (int)st.primary,
                   (double)st.primary_value,
                   (double)st.q_value,
                   (double)st.d_value,
                   (double)st.esr_ohm,
                   (double)st.z_ohm,
                   (double)st.theta_deg,
                   (double)st.test_freq_hz,
                   (double)st.test_level_vrms,
                   st.is_enabled ? 1 : 0,
                   (int)st.equiv,
                   (int)st.range_mode,
                   (int)st.condition_mode);
    reply(link_id, line);
}

static void rc_get_osc(uint32_t link_id, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    osc_state_t st;
    osc_data_snapshot(&st);

    (void)snprintf(line, sizeof(line),
                   "OK OSC run=%d acq=%d tscale=%.6g toffset=%.6g "
                   "tmode=%d tsrc=%d tslope=%d",
                   st.is_running ? 1 : 0,
                   (int)st.acq_status,
                   (double)st.time_scale,
                   (double)st.time_offset,
                   (int)st.trigger_mode,
                   (int)st.trigger_source,
                   (int)st.trigger_slope);
    reply(link_id, line);
}

static void rc_get_oscch(uint32_t link_id, const char *args, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    ui_channel_t ch;
    if (!rc_parse_channel(args, &ch)) {
        reply(link_id, "ERR GET code=-2");
        return;
    }

    osc_state_t st;
    osc_data_snapshot(&st);

    (void)snprintf(line, sizeof(line),
                   "OK OSCCH ch=%d en=%d wave=%d vscale=%.6g voffset=%.6g "
                   "coup=%d x10=%d tlevel=%.6g",
                   (int)ch + 1,
                   st.ch_enabled[ch] ? 1 : 0,
                   st.waveform_enabled[ch] ? 1 : 0,
                   (double)st.voltage_scale[ch],
                   (double)st.voltage_offset[ch],
                   (int)st.coupling[ch],
                   st.probe_x10[ch] ? 1 : 0,
                   (double)st.trigger_level[ch]);
    reply(link_id, line);
}

static void rc_get_meas(uint32_t link_id, const char *args, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    ui_channel_t ch;
    if (!rc_parse_channel(args, &ch)) {
        reply(link_id, "ERR GET code=-2");
        return;
    }

    osc_state_t st;
    osc_data_snapshot(&st);

    /* Index order: OSC_MEAS_BTN_FREQ..OSC_MEAS_BTN_DUTY (ui_osc_meta.h). */
    (void)snprintf(line, sizeof(line),
                   "OK MEAS ch=%d freq=%.6g min=%.6g max=%.6g avg=%.6g "
                   "vpp=%.6g up=%.6g down=%.6g duty=%.6g",
                   (int)ch + 1,
                   (double)st.meas_value[ch][OSC_MEAS_BTN_FREQ],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_V_MIN],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_V_MAX],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_V_AVG],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_V_PP],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_UP_TIME],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_DOWN_TIME],
                   (double)st.meas_value[ch][OSC_MEAS_BTN_DUTY]);
    reply(link_id, line);
}

static void rc_get_awg(uint32_t link_id, const char *args, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];
    ui_channel_t ch;
    if (!rc_parse_channel(args, &ch)) {
        reply(link_id, "ERR GET code=-2");
        return;
    }

    awg_state_t st;
    awg_data_snapshot(&st);

    (void)snprintf(line, sizeof(line),
                   "OK AWG ch=%d freq=%.6g vpp=%.6g offset=%.6g wave=%d en=%d",
                   (int)ch + 1,
                   (double)st.data[ch][AWG_PARAM_FREQ],
                   (double)st.data[ch][AWG_PARAM_VPP],
                   (double)st.data[ch][AWG_PARAM_OFFSET],
                   (int)st.wave_type[ch],
                   st.ch_enabled[ch] ? 1 : 0);
    reply(link_id, line);
}

static void rc_get_info(uint32_t link_id, aiwb2_rc_reply_fn reply)
{
    char line[RC_LINE_MAX];

    (void)snprintf(line, sizeof(line),
                   "OK INFO fpga=0x%08lX ver=0x%08lX status=%lu clk=%lu",
                   (unsigned long)(g_ui_fpga_backend_fpga_id_valid ?
                                   g_ui_fpga_backend_fpga_id : 0UL),
                   (unsigned long)(g_ui_fpga_backend_fpga_version_valid ?
                                   g_ui_fpga_backend_fpga_version : 0UL),
                   (unsigned long)g_ui_fpga_backend_status,
                   (unsigned long)(g_ui_fpga_backend_sample_clock_valid ?
                                   g_ui_fpga_backend_sample_clock_hz : 0UL));
    reply(link_id, line);
}

/* ---- RC:LCRSET ------------------------------------------------------------
 *
 * Write LCR measurement results straight into the device data layer so the
 * instrument's own screen shows host-supplied readings. Unlike RC:CMD (which
 * drives control state), measurements are normally device->host; this is the
 * deliberate host->device override for bench/demo use. Fields are optional;
 * omitted ones keep the current value. `primary` is in DISPLAY base units
 * (nF/mH/Ohm per the current function), matching RC:GET LCR's `value`. */
static void rc_lcrset(uint32_t link_id, char *args, aiwb2_rc_reply_fn reply)
{
    lcr_state_t st;
    lcr_data_snapshot(&st);
    float primary = st.primary_value;
    float q = st.q_value;
    float d = st.d_value;
    float esr = st.esr_ohm;
    float z = st.z_ohm;
    float theta = st.theta_deg;

    char *save = NULL;
    for (char *tok = strtok_r(args, " \t", &save); tok != NULL;
         tok = strtok_r(NULL, " \t", &save)) {
        char *eq = strchr(tok, '=');
        if (eq == NULL) {
            reply(link_id, "ERR LCRSET code=-1");
            return;
        }
        *eq = '\0';
        const char *key = tok;
        const char *val = eq + 1;
        char *end = NULL;
        float f = strtof(val, &end);
        if ((end == val) || (*end != '\0')) {
            reply(link_id, "ERR LCRSET code=-1");
            return;
        }
        if (strcmp(key, "primary") == 0)    primary = f;
        else if (strcmp(key, "q") == 0)     q = f;
        else if (strcmp(key, "d") == 0)     d = f;
        else if (strcmp(key, "esr") == 0)   esr = f;
        else if (strcmp(key, "z") == 0)     z = f;
        else if (strcmp(key, "theta") == 0) theta = f;
        else {
            reply(link_id, "ERR LCRSET code=-2");
            return;
        }
    }

    lcr_data_set_measurement(primary, q, d, esr, z, theta);
    reply(link_id, "OK LCRSET");
}

static void rc_get(uint32_t link_id, char *args, aiwb2_rc_reply_fn reply)
{
    if (strcmp(args, "LCR") == 0) {
        rc_get_lcr(link_id, reply);
    } else if (strcmp(args, "OSC") == 0) {
        rc_get_osc(link_id, reply);
    } else if (strncmp(args, "OSCCH ", 6U) == 0) {
        rc_get_oscch(link_id, args + 6, reply);
    } else if (strncmp(args, "MEAS ", 5U) == 0) {
        rc_get_meas(link_id, args + 5, reply);
    } else if (strncmp(args, "AWG ", 4U) == 0) {
        rc_get_awg(link_id, args + 4, reply);
    } else if (strcmp(args, "INFO") == 0) {
        rc_get_info(link_id, reply);
    } else {
        reply(link_id, "ERR GET code=-3");
    }
}

/* ---- Dispatch -------------------------------------------------------------- */

bool aiwb2_rc_process(uint32_t link_id, char *cmd, aiwb2_rc_reply_fn reply)
{
    if ((cmd == NULL) || (reply == NULL)) {
        return false;
    }
    if (strncmp(cmd, "RC:CMD ", 7U) == 0) {
        rc_command(link_id, cmd + 7, reply);
        return true;
    }
    if (strncmp(cmd, "RC:GET ", 7U) == 0) {
        rc_get(link_id, cmd + 7, reply);
        return true;
    }
    if (strncmp(cmd, "RC:LCRSET ", 10U) == 0) {
        rc_lcrset(link_id, cmd + 10, reply);
        return true;
    }
    if (strncmp(cmd, "RC:", 3U) == 0) {
        reply(link_id, "ERR RC BAD_CMD");
        return true;
    }
    return false;
}
