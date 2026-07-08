/**
 * @file remote_backend.h
 *
 * Remote-instrument backend: rides remote_link's RC protocol
 * (BSP/AiWB2/aiwb2_rc.c on the device) to make HostUI a real remote
 * control & display.
 *
 * CONTROL (PC -> MCU): remote_backend_forward() serializes each
 * ui_backend_cmd_t popped from the UI queue into one `RC:CMD` line —
 * both ends share User_UI/bridge/ui_backend_cmd.h, so fields travel as
 * raw enum/values. The device injects it into its own command queue
 * (equivalent to pressing the button on the instrument) and the ack
 * flows back into the local seq the UI is waiting on.
 *
 * READBACK (MCU -> PC): remote_backend_poll_readings() round-robins
 * `RC:GET LCR / MEAS / AWG / OSC / OSCCH / INFO` and writes the parsed
 * snapshots into the local data layer, so the shared UI shows real
 * instrument state and measurements.
 *
 * MODE: REMOTE is entered automatically while the link is connected and
 * drops back to LOCAL (mock) on link loss. remote_backend_set_mode(LOCAL)
 * forces local operation even when connected.
 *
 * Waveform samples are NOT transported (no RC:WAVE yet — gap on both
 * ends); in REMOTE mode the scope trace shows the last local frame.
 */
#ifndef REMOTE_BACKEND_H
#define REMOTE_BACKEND_H

#include "bridge/ui_backend_cmd.h"

#include <stdbool.h>

typedef enum {
    REMOTE_BACKEND_MODE_LOCAL = 0,  /* mock backend, offline */
    REMOTE_BACKEND_MODE_REMOTE      /* real device via remote_link */
} remote_backend_mode_t;

/* Force LOCAL (mode REMOTE is only reachable while the link is up). */
void remote_backend_set_mode(remote_backend_mode_t mode);
remote_backend_mode_t remote_backend_get_mode(void);

/* Forward one UI command to the device. Returns true when the command was
 * queued on the link — the caller must then skip local mock processing;
 * the ack/reject for cmd->seq arrives asynchronously from the link worker.
 * Returns false in LOCAL mode / link down / queue full. */
bool remote_backend_forward(const ui_backend_cmd_t *cmd);

/* Periodic readback pump. Call frequently (mock timer, ~5 ms); internally
 * rate-limited and issues at most one RC:GET at a time. */
void remote_backend_poll_readings(void);

/* Continuous LCR write pump. Call frequently (mock timer, ~5 ms). While
 * connected with a manual baseline (Apply) and drift enabled, periodically
 * sends RC:LCRSET with values wobbling around the baseline so the device
 * shows live jittering readings. No-op otherwise; internally rate-limited. */
void remote_backend_drive_lcr_write(void);

/* Host->device override of the LCR measurement readings (RC:LCRSET). The
 * device writes them into its own data layer, so its screen shows them and
 * the next RC:GET LCR reflects them back here. `primary` is in DISPLAY base
 * units (nF/mH/Ohm per the current function). Returns false in LOCAL mode /
 * link down. Fire-and-forget (no ack awaited). */
bool remote_backend_write_lcr(float primary_display, float q, float d,
                              float esr, float z, float theta);

#endif /* REMOTE_BACKEND_H */
