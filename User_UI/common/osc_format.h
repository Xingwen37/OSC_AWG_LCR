#ifndef OSC_FORMAT_H
#define OSC_FORMAT_H

#include <stdbool.h>
#include <stddef.h>

void osc_format_time(char *buf, size_t len, float seconds);
void osc_format_voltage(char *buf, size_t len, float volts);
void osc_format_voltage_signed(char *buf, size_t len, float volts);
void osc_format_voltage_with_suffix(char *buf, size_t len, float volts, const char *suffix);
void osc_format_frequency(char *buf, size_t len, float hz);
void osc_format_percent(char *buf, size_t len, float percent);
void osc_format_scalar(char *buf, size_t len, float value);

#endif /* OSC_FORMAT_H */
