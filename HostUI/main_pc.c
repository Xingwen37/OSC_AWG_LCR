/**
 * @file main_pc.c
 *
 * HostUI entry point — Windows host-side remote control & display software
 * for the AWG_OSC instrument. Runs the same User_UI as the MCU; operating
 * this UI is meant to drive the real device over WiFi (remote/ — currently
 * stubbed), with the mock backend as the offline fallback.
 *
 * Mirrors the LVGL bring-up in Appli/Core/Src/main.c, with the platform
 * pieces swapped:
 *   MCU                                PC
 *   ---------------------------------- ----------------------------------
 *   LTDC + DMA2D (lv_port_disp)        LVGL Windows GDI driver (800x480)
 *   capacitive touch (lv_port_indev)   mouse pointer indev
 *   TIM3 1 kHz -> lv_tick_inc          GetTickCount (set by lv_init)
 *   ThreadX GUI thread                 main-loop lv_timer_handler + Sleep
 *   ui_fpga_backend thread (SPI/FPGA)  ui_mock_backend lv_timer (+ remote/)
 *
 * User_UI itself (ui_kernel + all modules) is compiled unmodified.
 */

#include "lvgl.h"

#include "core/ui_kernel.h"
#include "ui_mock_backend.h"
#include "control_server.h"
#include "control_panel.h"
#include "remote_link.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIM_HOR_RES 800
#define SIM_VER_RES 480

/* Local debug control port (TCP line protocol, loopback only). */
#define SIM_CONTROL_PORT 5001

/* Device-side Ai-WB2 Lua/RC service port. */
#define SIM_REMOTE_DEFAULT_PORT 5000

/* Parse "host[:port]" and start the remote link. */
static void start_remote_from_arg(const char *arg)
{
    char host[64];
    (void)snprintf(host, sizeof(host), "%s", arg);

    uint16_t port = SIM_REMOTE_DEFAULT_PORT;
    char *colon = strchr(host, ':');
    if (colon != NULL) {
        *colon = '\0';
        long p = strtol(colon + 1, NULL, 10);
        if (p > 0 && p <= 65535) {
            port = (uint16_t)p;
        }
    }
    (void)remote_link_connect(host, port);
}

/* Same wrapper as main.c: hand ui_kernel_tick to LVGL's timer scheduler with
 * a 5 ms period floor so period_ms=0 modules don't spin at loop speed. */
static void ui_kernel_tick_lv_cb(lv_timer_t *t)
{
    (void)t;
    ui_kernel_tick();
}

int main(int argc, char **argv)
{
    lv_init();   /* also runs lv_windows_platform_init() (LV_USE_WINDOWS) */

    lv_display_t *display = lv_windows_create_display(
        L"AWG_OSC HostUI (800x480)",
        SIM_HOR_RES,
        SIM_VER_RES,
        100,     /* zoom level 100% */
        false,   /* follow Windows DPI scaling */
        true);   /* simulator mode: fixed-size window */
    if (display == NULL) {
        return -1;
    }

    if (lv_windows_acquire_pointer_indev(display) == NULL) {
        return -1;
    }

    /* Mock instrument backend first so the command queue has a consumer,
     * then build the UI. (ui_kernel_init also calls ui_backend_cmd_init /
     * ui_backend_data_init_once — both are idempotent/safe in this order.) */
    ui_mock_backend_init();
    ui_kernel_init();

    /* Backend control entries: TCP line protocol + GUI inject panel.
     * Both are debug aids — failure to start either is non-fatal. */
    (void)control_server_start(SIM_CONTROL_PORT);
    (void)control_panel_create();

    /* Optional: connect to the instrument at startup. The panel's Remote
     * section can also connect/disconnect at runtime. */
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--remote") == 0) {
            start_remote_from_arg(argv[i + 1]);
            break;
        }
    }

    lv_timer_create(ui_kernel_tick_lv_cb, 5, NULL);

    /* The Windows driver exits the process when the window is closed (see
     * lv_windows_check_display_existence_timer_callback). */
    while (1) {
        uint32_t sleep_ms = lv_timer_handler();
        if (sleep_ms == LV_NO_TIMER_READY || sleep_ms > 5) {
            sleep_ms = 5;
        }
        if (sleep_ms == 0) {
            sleep_ms = 1;
        }
        Sleep(sleep_ms);
    }

    return 0;
}
