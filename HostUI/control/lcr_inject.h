/**
 * @file lcr_inject.h
 *
 * Shared LCR measurement-injection state for the simulator's control
 * entries (TCP server + GUI panel).
 *
 * Both entries write a baseline (six readings) + drift flag here; the mock
 * backend's lv_timer consumes it and pushes values into the data layer via
 * ui_backend_data_set_lcr_measurement(). A dirty counter tells the mock a
 * new manual value must be pushed exactly once.
 *
 * Modes:
 *   - AUTO   (default): mock keeps its built-in function-dependent baseline
 *                       (same behaviour as before this module existed).
 *   - MANUAL (after a set): the UI shows the injected values exactly;
 *                       drift, if re-enabled, wobbles around the injected
 *                       baseline.
 *
 * Thread-safe: TCP thread, GUI thread (panel + mock timer) all go through
 * an internal mutex. No init call needed (static initializers).
 */
#ifndef LCR_INJECT_H
#define LCR_INJECT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float primary;   /* F / H / Ohm — SI base units, per selected function */
    float q;
    float d;
    float esr;       /* Ohm */
    float z;         /* Ohm */
    float theta;     /* degrees */
} lcr_inject_values_t;

/* Switch to MANUAL mode with these values; drift is forced OFF so the UI
 * shows exactly what was injected. Bumps the dirty counter. */
void lcr_inject_set_manual(const lcr_inject_values_t *values);

/* Toggle drift (wobble) without changing the baseline. Bumps dirty. */
void lcr_inject_set_drift(bool on);

/* Read the current injection config (baseline, drift, mode). */
void lcr_inject_get(lcr_inject_values_t *values, bool *drift_on, bool *manual);

/* Monotonic change counter; bumped by every set_* call. */
uint32_t lcr_inject_dirty(void);

/* The UI data layer stores the primary reading in DISPLAY base units
 * (C: nF, L: mH, R/Z: Ohm — see UI_UNIT_BASE_* in common/ui_conf.h), while
 * the control protocol speaks SI (F/H/Ohm). These convert according to the
 * LCR function currently selected in the UI. */
float lcr_inject_primary_si_to_display(float si);
float lcr_inject_primary_display_to_si(float display);

#endif /* LCR_INJECT_H */
