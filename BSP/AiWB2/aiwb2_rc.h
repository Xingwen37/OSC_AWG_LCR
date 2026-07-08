/**
 * @file aiwb2_rc.h
 *
 * RC (Remote Control) line protocol for the WiFi TCP service.
 *
 * Serves the PC host software (HostUI): forwards UI commands into the same
 * ui_backend_cmd queue the local touchscreen and Lua bindings use, and
 * returns data-layer snapshots for the host to mirror on its display.
 * Both ends share User_UI/bridge/ui_backend_cmd.h, so commands travel as
 * raw enum/field values — no per-command translation.
 *
 * Commands (single request line -> single response line, <= 256 bytes):
 *
 *   RC:CMD d=<domain> t=<type> ch=<ch> p=<param> f=<f32> i=<i32> u=<u32>
 *          [timeout=<ms>]
 *     Submit one ui_backend_cmd and wait (synchronously, on the WiFi
 *     thread) for the FPGA backend to ack/reject it. Default timeout
 *     1500 ms; long operations (SINGLE/AUTO) should pass a larger value.
 *       -> OK CMD seq=<n> state=acked actual=<f> code=<i>
 *       -> ERR CMD seq=<n> state=rejected|timeout code=<i>
 *       -> ERR CMD state=submit code=<i>          (queue full / bad args)
 *
 *   RC:GET LCR         -> OK LCR ver=.. primary=.. value=.. q=.. d=..
 *                         esr=.. z=.. theta=.. freq=.. level=.. en=..
 *                         eq=.. rng=.. cond=..
 *                         (value is in DISPLAY base units: nF/mH/Ohm —
 *                          same convention as the data layer on both ends)
 *   RC:GET OSC         -> OK OSC run=.. acq=.. tscale=.. toffset=..
 *                         tmode=.. tsrc=.. tslope=..
 *   RC:GET OSCCH <ch>  -> OK OSCCH ch=.. en=.. wave=.. vscale=.. voffset=..
 *                         coup=.. x10=.. tlevel=..      (ch is 1-based)
 *   RC:GET MEAS <ch>   -> OK MEAS ch=.. freq=.. min=.. max=.. avg=.. vpp=..
 *                         up=.. down=.. duty=..
 *   RC:GET AWG <ch>    -> OK AWG ch=.. freq=.. vpp=.. offset=.. wave=.. en=..
 *   RC:GET INFO        -> OK INFO fpga=0x.. ver=0x.. status=.. clk=..
 *
 *   RC:LCRSET primary=.. q=.. d=.. esr=.. z=.. theta=..
 *     Host->device override of the LCR measurement readings: writes straight
 *     into the device data layer so the instrument's own screen shows the
 *     supplied values. Fields are optional (omitted ones keep current).
 *     `primary` is in DISPLAY base units (nF/mH/Ohm), same as RC:GET LCR.
 *       -> OK LCRSET | ERR LCRSET code=..
 *
 * Floats use %.6g. Enums are transmitted as integers (shared headers make
 * them identical on both ends).
 */
#ifndef AIWB2_RC_H
#define AIWB2_RC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Response sender supplied by the service (wraps its TX queue).
 * `line` has no trailing newline; the sender appends it. */
typedef void (*aiwb2_rc_reply_fn)(uint32_t link_id, const char *line);

/* Handle one already-trimmed command line starting with "RC:".
 * Returns true if the command was recognized (a response was queued),
 * false if it is not an RC command at all. */
bool aiwb2_rc_process(uint32_t link_id, char *cmd, aiwb2_rc_reply_fn reply);

#ifdef __cplusplus
}
#endif

#endif /* AIWB2_RC_H */
