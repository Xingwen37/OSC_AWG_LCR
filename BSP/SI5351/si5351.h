#ifndef __SI5351_H
#define __SI5351_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SI5351_I2C_ADDR                 (0x60U << 1)
#define SI5351_DEFAULT_XTAL_FREQ_HZ     25000000UL

#define SI5351_STATUS_SYS_INIT          0x80U
#define SI5351_STATUS_LOL_B             0x40U
#define SI5351_STATUS_LOL_A             0x20U
#define SI5351_STATUS_LOS_CLKIN         0x10U
#define SI5351_STATUS_LOS_XTAL          0x08U
#define SI5351_STATUS_REVID_MASK        0x03U

typedef enum
{
    SI5351_OK = 0,
    SI5351_ERROR,
    SI5351_INVALID_PARAM,
} si5351_status_t;

typedef enum
{
    SI5351_CLK0 = 0,
    SI5351_CLK1 = 1,
    SI5351_CLK2 = 2,
} si5351_clk_t;

typedef enum
{
    SI5351_DRIVE_2MA = 0,
    SI5351_DRIVE_4MA = 1,
    SI5351_DRIVE_6MA = 2,
    SI5351_DRIVE_8MA = 3,
} si5351_drive_t;

typedef enum
{
    SI5351_XTAL_LOAD_6PF  = 0x52,
    SI5351_XTAL_LOAD_8PF  = 0x92,
    SI5351_XTAL_LOAD_10PF = 0xD2,
} si5351_xtal_load_t;

typedef struct
{
    si5351_clk_t clk;
    uint32_t freq_hz;
    si5351_drive_t drive;
    uint8_t enabled;
} si5351_output_config_t;

si5351_status_t si5351_init(void);
si5351_status_t si5351_init_with_xtal(uint32_t xtal_freq_hz, si5351_xtal_load_t xtal_load);
si5351_status_t si5351_check(void);
si5351_status_t si5351_read_status(uint8_t *status);
uint8_t si5351_status_ready(uint8_t status);

si5351_status_t si5351_configure_outputs(const si5351_output_config_t *outputs, uint8_t count);
si5351_status_t si5351_set_frequency(si5351_clk_t clk, uint32_t freq_hz, si5351_drive_t drive);
si5351_status_t si5351_output_enable(si5351_clk_t clk, uint8_t enable);
si5351_status_t si5351_disable_all_outputs(void);

si5351_status_t si5351_read_register(uint8_t reg, uint8_t *value);
si5351_status_t si5351_write_register(uint8_t reg, uint8_t value);
si5351_status_t si5351_write_registers(uint8_t start_reg, const uint8_t *values, uint16_t count);

void si5351_bb_init(void);
si5351_status_t si5351_bb_check(void);
si5351_status_t si5351_bb_read_register(uint8_t reg, uint8_t *value);
si5351_status_t si5351_bb_write_register(uint8_t reg, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif
