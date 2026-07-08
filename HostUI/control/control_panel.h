/**
 * @file control_panel.h
 *
 * GUI control panel — a second Windows window for manually injecting LCR
 * measurement results (same injection path as the TCP server).
 *
 * Six value fields (SI base units) + on-screen numeric keyboard (physical
 * keyboard also works), an Apply button (injects + freezes drift) and a
 * Drift switch. A live readout shows what the instrument UI currently
 * displays.
 *
 * Closing the panel window is allowed; it won't reopen for this run and
 * the main instrument window is unaffected.
 */
#ifndef CONTROL_PANEL_H
#define CONTROL_PANEL_H

#include <stdbool.h>

/* Create the panel window. Returns false if the display couldn't be made. */
bool control_panel_create(void);

#endif /* CONTROL_PANEL_H */
