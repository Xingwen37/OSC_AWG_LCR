/**
 * @file tp_reset.h
 * @brief Two-stage touch IC reset pulse: lets the post-RST settle delay
 *        run concurrently with other peripheral init, instead of blocking
 *        inside ft5206_init / gt9xxx_init.
 */
#ifndef __TP_RESET_H
#define __TP_RESET_H

#include "main.h"

/* Begin a reset pulse on the touch IC RST line(s).
 *
 * Configures GPIO pins for RST output and INT input, drives RST low briefly
 * (~10 ms), then releases it. Returns immediately after release; the
 * post-release 100 ms settling time is NOT consumed here. Records the
 * release tick internally so tp_reset_pulse_wait() can compute residual.
 *
 * On the ATK-CNN647B both GT9XXX_RST and FT5206_RST resolve to PD10 and
 * INT to PB3, so this function manipulates a single physical pin set.
 * Implemented to drive both macros in case future boards split them.
 *
 * Call once early in boot (after MX_GPIO_Init) before any other peripheral
 * init. Subsequent ft5206_init / gt9xxx_init must call tp_reset_pulse_wait()
 * before talking to the IC over I2C. */
void tp_reset_pulse_begin(void);

/* Block until at least 100 ms has elapsed since tp_reset_pulse_begin()
 * released RST. If the wait window has already passed, returns immediately
 * (so the calling init function pays nothing).
 *
 * Safe to call multiple times — only the first call blocks. */
void tp_reset_pulse_wait(void);

#endif /* __TP_RESET_H */
