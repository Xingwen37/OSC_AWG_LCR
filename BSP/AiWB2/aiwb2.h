#ifndef __AIWB2_H
#define __AIWB2_H

#include "main.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AIWB2_UART_DEFAULT_BAUDRATE 115200U
#define AIWB2_BOOT_WAIT_MS          3000U

extern volatile uint32_t g_aiwb2_dbg_en;
extern volatile uint32_t g_aiwb2_dbg_rst;
extern volatile uint32_t g_aiwb2_dbg_io0;
extern volatile uint32_t g_aiwb2_dbg_io2;

typedef enum
{
    AIWB2_OK = 0,
    AIWB2_ERROR,
    AIWB2_TIMEOUT,
    AIWB2_INVALID_ARG
} aiwb2_status_t;

typedef enum
{
    AIWB2_BOOT_NORMAL = 0,
    AIWB2_BOOT_UART_DOWNLOAD
} aiwb2_boot_mode_t;

aiwb2_status_t aiwb2_init(UART_HandleTypeDef *huart);
aiwb2_status_t aiwb2_set_boot_mode(aiwb2_boot_mode_t mode);
aiwb2_status_t aiwb2_hard_reset(uint32_t boot_wait_ms);
void aiwb2_enable(void);
void aiwb2_disable(void);
void aiwb2_release_reset(void);
void aiwb2_sample_pins(void);

aiwb2_status_t aiwb2_send_raw(const uint8_t *data, size_t len, uint32_t timeout_ms);
aiwb2_status_t aiwb2_send_cmd(const char *cmd, uint32_t timeout_ms);
aiwb2_status_t aiwb2_read(uint8_t *buf, size_t len, size_t *read_len, uint32_t timeout_ms);
aiwb2_status_t aiwb2_wait_for(const char *needle, uint32_t timeout_ms);
aiwb2_status_t aiwb2_at_test(uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif
