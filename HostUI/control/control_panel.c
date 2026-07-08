/**
 * @file control_panel.c
 *
 * Second-window GUI for LCR measurement injection (see control_panel.h).
 *
 * Built on the same LVGL Windows driver as the main window — each window is
 * its own lv_display with its own pointer/keypad indev; one lv_timer_handler
 * on the main thread services both.
 *
 * All widget mutation happens on the LVGL thread (event callbacks + the
 * readout timer). The injection state itself is the mutex-protected
 * lcr_inject module shared with the TCP server.
 */

#include "control_panel.h"
#include "lcr_inject.h"
#include "remote_link.h"
#include "remote_backend.h"

#include "lvgl.h"
#include "data/lcr_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PANEL_HOR_RES 380
#define PANEL_VER_RES 720

#define PANEL_REMOTE_DEFAULT_PORT 5000U

typedef struct {
    const char *label;
    const char *unit;
} panel_field_meta_t;

static const panel_field_meta_t FIELD_META[6] = {
    { "Primary", "F/H/Ohm" },
    { "Q",       ""        },
    { "D",       ""        },
    { "ESR",     "Ohm"     },
    { "|Z|",     "Ohm"     },
    { "Theta",   "deg"     },
};

static lv_obj_t *s_ta[6];
static lv_obj_t *s_drift_sw;
static lv_obj_t *s_readout;
static lv_obj_t *s_kb;
static lv_obj_t *s_remote_host_ta;
static lv_obj_t *s_remote_btn;
static lv_obj_t *s_remote_btn_lbl;
static lv_obj_t *s_remote_status;

/* Set false by the screen's LV_EVENT_DELETE (window closed); the readout
 * timer then becomes a no-op. The timer itself is NOT deleted from that
 * callback because window destruction runs on the window's Win32 thread —
 * mutating the timer list from there would race lv_timer_handler. */
static volatile bool s_panel_alive = false;

/* ---- Callbacks ------------------------------------------------------------ */

static void panel_deleted_cb(lv_event_t *e)
{
    LV_UNUSED(e);
    s_panel_alive = false;
}

static void ta_focus_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta = lv_event_get_target(e);

    if (!s_panel_alive || s_kb == NULL) return;
    if (code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(s_kb, ta);
    } else if (code == LV_EVENT_DEFOCUSED) {
        lv_keyboard_set_textarea(s_kb, NULL);
    }
}

static void apply_cb(lv_event_t *e)
{
    LV_UNUSED(e);
    if (!s_panel_alive) return;

    /* Empty fields keep the previous baseline value (partial set). */
    lcr_inject_values_t v;
    lcr_inject_get(&v, NULL, NULL);

    float *fields[6] = { &v.primary, &v.q, &v.d, &v.esr, &v.z, &v.theta };
    for (int i = 0; i < 6; i++) {
        const char *txt = lv_textarea_get_text(s_ta[i]);
        if (txt == NULL || txt[0] == '\0') continue;
        char *end = NULL;
        float f = strtof(txt, &end);
        if (end != txt) *fields[i] = f;
    }

    /* Store the baseline (mode MANUAL, drift OFF) in both modes: LOCAL uses
     * it to drive the mock; REMOTE uses it as the wobble base for the
     * continuous drift writer (remote_backend_drive_lcr_write). */
    lcr_inject_set_manual(&v);

    if (remote_backend_get_mode() == REMOTE_BACKEND_MODE_REMOTE) {
        /* Connected: one-shot write into the real device (RC:LCRSET) so its
         * own screen shows the values; the RC:GET LCR poll mirrors them back.
         * primary is converted SI -> display base units for the current
         * function (same convention as the readback path). */
        remote_backend_write_lcr(lcr_inject_primary_si_to_display(v.primary),
                                 v.q, v.d, v.esr, v.z, v.theta);
    }
    /* Manual set implies drift OFF — reflect that on the switch. */
    lv_obj_remove_state(s_drift_sw, LV_STATE_CHECKED);
}

static void drift_sw_cb(lv_event_t *e)
{
    LV_UNUSED(e);
    if (!s_panel_alive) return;
    bool on = lv_obj_has_state(s_drift_sw, LV_STATE_CHECKED);
    lcr_inject_set_drift(on);

    /* REMOTE: turning drift ON starts the continuous wobble writer
     * (remote_backend_drive_lcr_write); turning it OFF settles the device
     * back to the clean baseline with one write. */
    if (!on && remote_backend_get_mode() == REMOTE_BACKEND_MODE_REMOTE) {
        lcr_inject_values_t v;
        lcr_inject_get(&v, NULL, NULL);
        remote_backend_write_lcr(lcr_inject_primary_si_to_display(v.primary),
                                 v.q, v.d, v.esr, v.z, v.theta);
    }
}

/* Connect/Disconnect toggle for the remote device link. */
static void remote_btn_cb(lv_event_t *e)
{
    LV_UNUSED(e);
    if (!s_panel_alive) return;

    if (remote_link_state() == REMOTE_LINK_DISCONNECTED) {
        char host[64];
        (void)snprintf(host, sizeof(host), "%s",
                       lv_textarea_get_text(s_remote_host_ta));
        uint16_t port = PANEL_REMOTE_DEFAULT_PORT;
        char *colon = strchr(host, ':');
        if (colon != NULL) {
            *colon = '\0';
            long p = strtol(colon + 1, NULL, 10);
            if (p > 0 && p <= 65535) port = (uint16_t)p;
        }
        if (host[0] != '\0') {
            (void)remote_link_connect(host, port);
        }
    } else {
        remote_link_disconnect();
    }
}

static void remote_status_update(void)
{
    if (s_remote_status == NULL) return;

    const char *state_text;
    switch (remote_link_state()) {
    case REMOTE_LINK_CONNECTED:    state_text = "CONNECTED";    break;
    case REMOTE_LINK_CONNECTING:   state_text = "CONNECTING";   break;
    case REMOTE_LINK_ERROR:        state_text = "RETRYING";     break;
    case REMOTE_LINK_DISCONNECTED:
    default:                       state_text = "DISCONNECTED"; break;
    }

    char target[80];
    remote_link_get_target(target, sizeof(target));

    char buf[160];
    (void)snprintf(buf, sizeof(buf), "Link: %s %s   mode %s",
                   state_text,
                   target,
                   remote_backend_get_mode() == REMOTE_BACKEND_MODE_REMOTE
                       ? "REMOTE" : "LOCAL");
    lv_label_set_text(s_remote_status, buf);

    lv_label_set_text(s_remote_btn_lbl,
                      remote_link_state() == REMOTE_LINK_DISCONNECTED
                          ? "Connect" : "Disconnect");
}

static void readout_timer_cb(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    if (!s_panel_alive || s_readout == NULL) return;

    remote_status_update();

    lcr_state_t st;
    lcr_data_snapshot(&st);

    bool drift_on, manual;
    lcr_inject_get(NULL, &drift_on, &manual);

    /* libc snprintf, NOT lv_label_set_text_fmt: LVGL's builtin sprintf
     * (LV_USE_STDLIB_SPRINTF = BUILTIN, same as MCU) has no %g support —
     * feeding it %g misaligns the va_list and crashes on the next %s. */
    char buf[256];
    snprintf(buf, sizeof(buf),
             "UI now shows (SI):\n"
             "primary %.6g   Q %.4g   D %.4g\n"
             "ESR %.4g   |Z| %.4g   theta %.4g\n"
             "drift %s   mode %s",
             (double)lcr_inject_primary_display_to_si(st.primary_value),
             (double)st.q_value, (double)st.d_value,
             (double)st.esr_ohm, (double)st.z_ohm, (double)st.theta_deg,
             drift_on ? "ON" : "OFF",
             manual ? "MANUAL" : "AUTO");
    lv_label_set_text(s_readout, buf);
}

/* ---- Panel construction --------------------------------------------------- */

bool control_panel_create(void)
{
    lv_display_t *disp = lv_windows_create_display(
        L"HostUI Debug - LCR Inject",
        PANEL_HOR_RES,
        PANEL_VER_RES,
        100,
        false,
        true);
    if (disp == NULL) return false;

    if (lv_windows_acquire_pointer_indev(disp) == NULL) return false;
    /* Keypad indev: physical keyboard types into the focused textarea. */
    (void)lv_windows_acquire_keypad_indev(disp);

    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_obj_set_style_pad_all(scr, 8, 0);
    lv_obj_add_event_cb(scr, panel_deleted_cb, LV_EVENT_DELETE, NULL);

    s_panel_alive = true;

    lv_group_t *group = lv_group_get_default();

    /* ---- Remote device section (top) ---- */
    lv_obj_t *remote_lbl = lv_label_create(scr);
    lv_label_set_text(remote_lbl, "Remote");
    lv_obj_set_pos(remote_lbl, 0, 12);

    s_remote_host_ta = lv_textarea_create(scr);
    lv_textarea_set_one_line(s_remote_host_ta, true);
    lv_textarea_set_placeholder_text(s_remote_host_ta, "192.168.1.105:5000");
    lv_obj_set_size(s_remote_host_ta, 190, 40);
    lv_obj_set_pos(s_remote_host_ta, 62, 0);
    {
        char target[80];
        remote_link_get_target(target, sizeof(target));
        if (target[0] != '\0') {
            lv_textarea_set_text(s_remote_host_ta, target);
        }
    }
    lv_obj_add_event_cb(s_remote_host_ta, ta_focus_cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(s_remote_host_ta, ta_focus_cb, LV_EVENT_DEFOCUSED, NULL);
    if (group != NULL) lv_group_add_obj(group, s_remote_host_ta);

    s_remote_btn = lv_button_create(scr);
    lv_obj_set_size(s_remote_btn, 100, 40);
    lv_obj_set_pos(s_remote_btn, 260, 0);
    lv_obj_add_event_cb(s_remote_btn, remote_btn_cb, LV_EVENT_CLICKED, NULL);
    s_remote_btn_lbl = lv_label_create(s_remote_btn);
    lv_label_set_text(s_remote_btn_lbl, "Connect");
    lv_obj_center(s_remote_btn_lbl);

    s_remote_status = lv_label_create(scr);
    lv_obj_set_pos(s_remote_status, 0, 46);
    lv_obj_set_width(s_remote_status, PANEL_HOR_RES - 24);
    lv_label_set_text(s_remote_status, "Link: DISCONNECTED   mode LOCAL");

    /* ---- LCR injection section ---- */
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "LCR measurement injection (SI units)");
    lv_obj_set_pos(title, 0, 74);

    /* Six label + textarea rows. */
    lcr_inject_values_t init_v;
    lcr_inject_get(&init_v, NULL, NULL);
    const float init_fields[6] = {
        init_v.primary, init_v.q, init_v.d, init_v.esr, init_v.z, init_v.theta
    };

    int y = 100;
    for (int i = 0; i < 6; i++) {
        lv_obj_t *lbl = lv_label_create(scr);
        if (FIELD_META[i].unit[0] != '\0') {
            lv_label_set_text_fmt(lbl, "%s (%s)", FIELD_META[i].label,
                                  FIELD_META[i].unit);
        } else {
            lv_label_set_text(lbl, FIELD_META[i].label);
        }
        lv_obj_set_pos(lbl, 0, y + 12);

        lv_obj_t *ta = lv_textarea_create(scr);
        lv_textarea_set_one_line(ta, true);
        lv_textarea_set_accepted_chars(ta, "0123456789.eE+-");
        lv_obj_set_size(ta, 200, 40);
        lv_obj_set_pos(ta, 160, y);

        char buf[32];
        snprintf(buf, sizeof(buf), "%.6g", (double)init_fields[i]);
        lv_textarea_set_text(ta, buf);

        lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_FOCUSED, NULL);
        lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_DEFOCUSED, NULL);
        if (group != NULL) lv_group_add_obj(group, ta);

        s_ta[i] = ta;
        y += 46;
    }

    /* Apply + drift row. */
    lv_obj_t *apply = lv_button_create(scr);
    lv_obj_set_size(apply, 120, 44);
    lv_obj_set_pos(apply, 0, y + 4);
    lv_obj_add_event_cb(apply, apply_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *apply_lbl = lv_label_create(apply);
    lv_label_set_text(apply_lbl, "Apply");
    lv_obj_center(apply_lbl);

    lv_obj_t *sw_lbl = lv_label_create(scr);
    lv_label_set_text(sw_lbl, "Drift");
    lv_obj_set_pos(sw_lbl, 160, y + 16);

    s_drift_sw = lv_switch_create(scr);
    lv_obj_set_pos(s_drift_sw, 220, y + 8);
    bool drift_on;
    lcr_inject_get(NULL, &drift_on, NULL);
    if (drift_on) lv_obj_add_state(s_drift_sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(s_drift_sw, drift_sw_cb, LV_EVENT_VALUE_CHANGED, NULL);

    y += 56;

    /* Live readout of what the instrument UI displays. */
    s_readout = lv_label_create(scr);
    lv_obj_set_pos(s_readout, 0, y + 4);
    lv_obj_set_width(s_readout, PANEL_HOR_RES - 24);
    lv_label_set_text(s_readout, "UI now shows:\n-");

    /* On-screen numeric keyboard (bottom); physical keyboard works too. */
    s_kb = lv_keyboard_create(scr);
    lv_keyboard_set_mode(s_kb, LV_KEYBOARD_MODE_NUMBER);
    lv_obj_set_size(s_kb, PANEL_HOR_RES - 16, 160);
    lv_obj_align(s_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(s_kb, NULL);

    lv_timer_create(readout_timer_cb, 200, NULL);
    return true;
}
