#include "si5351.h"

#include "i2c.h"

#define SI5351_REG_DEVICE_STATUS        0U
#define SI5351_REG_OUTPUT_ENABLE        3U
#define SI5351_REG_PLL_INPUT_SOURCE     15U
#define SI5351_REG_CLK0_CONTROL         16U
#define SI5351_REG_CLK3_CONTROL         19U
#define SI5351_REG_CLK_DISABLE_STATE0   24U
#define SI5351_REG_PLLA_PARAMETERS      26U
#define SI5351_REG_MS0_PARAMETERS       42U
#define SI5351_REG_PLL_RESET            177U
#define SI5351_REG_XTAL_LOAD            183U
#define SI5351_REG_FANOUT_ENABLE        187U

#define SI5351_PLL_RESET_PLLA           0x20U
#define SI5351_CLK_CONTROL_PDN          0x80U
#define SI5351_CLK_CONTROL_INT          0x40U
#define SI5351_CLK_CONTROL_MS_SRC_PLLB  0x20U
#define SI5351_CLK_CONTROL_SRC_MS       0x0CU
#define SI5351_MS_DIVBY4                0x0CU
#define SI5351_FANOUT_ENABLE_ALL        0xD0U

#define SI5351_MIN_FREQ_HZ              2500UL
#define SI5351_MAX_FREQ_HZ              200000000UL
#define SI5351_MIN_PLL_HZ               600000000ULL
#define SI5351_MAX_PLL_HZ               900000000ULL
#define SI5351_DEFAULT_PLL_HZ           900000000ULL
#define SI5351_MS_DENOMINATOR_MAX       1048575UL
#define SI5351_BB_ADDR_7BIT             0x60U

extern I2C_HandleTypeDef hi2c2;

static uint32_t g_si5351_xtal_freq_hz = SI5351_DEFAULT_XTAL_FREQ_HZ;

typedef struct
{
    uint32_t p1;
    uint32_t p2;
    uint32_t p3;
} si5351_params_t;

static void si5351_bb_delay(void);
static void si5351_bb_drive_scl(uint8_t high);
static void si5351_bb_drive_sda(uint8_t high);
static uint8_t si5351_bb_read_sda(void);
static void si5351_bb_start(void);
static void si5351_bb_stop(void);
static uint8_t si5351_bb_write_byte_raw(uint8_t data);
static uint8_t si5351_bb_read_byte_raw(uint8_t ack);

static si5351_status_t si5351_hal_status(HAL_StatusTypeDef status)
{
    return (status == HAL_OK) ? SI5351_OK : SI5351_ERROR;
}

static uint32_t si5351_gcd_u32(uint32_t a, uint32_t b)
{
    while (b != 0U)
    {
        uint32_t t = a % b;
        a = b;
        b = t;
    }

    return a;
}

static void si5351_reduce_fraction(uint32_t *num, uint32_t *den)
{
    uint32_t div;

    if (*num == 0U)
    {
        *den = 1U;
        return;
    }

    div = si5351_gcd_u32(*num, *den);
    *num /= div;
    *den /= div;
}

static si5351_status_t si5351_calc_params(uint32_t a, uint32_t b, uint32_t c,
                                          si5351_params_t *params)
{
    uint64_t floor_term;

    if ((params == NULL) || (c == 0U) || (a > 2048U) || (b >= c))
    {
        return SI5351_INVALID_PARAM;
    }

    floor_term = ((uint64_t)128U * b) / c;
    params->p1 = (uint32_t)((128ULL * a) + floor_term - 512ULL);
    params->p2 = (uint32_t)(((uint64_t)128U * b) - (c * floor_term));
    params->p3 = c;

    return SI5351_OK;
}

static si5351_status_t si5351_calc_ratio(uint64_t numerator, uint32_t denominator,
                                         uint32_t *a, uint32_t *b, uint32_t *c)
{
    uint64_t integer;
    uint64_t remainder;
    uint64_t frac_num;

    if ((denominator == 0U) || (a == NULL) || (b == NULL) || (c == NULL))
    {
        return SI5351_INVALID_PARAM;
    }

    integer = numerator / denominator;
    remainder = numerator % denominator;
    if (integer > UINT32_MAX)
    {
        return SI5351_INVALID_PARAM;
    }

    *a = (uint32_t)integer;
    *c = SI5351_MS_DENOMINATOR_MAX;
    frac_num = remainder * SI5351_MS_DENOMINATOR_MAX;
    *b = (uint32_t)((frac_num + (denominator / 2U)) / denominator);
    if (*b >= *c)
    {
        (*a)++;
        *b = 0U;
    }

    si5351_reduce_fraction(b, c);
    return SI5351_OK;
}

static si5351_status_t si5351_write_params(uint8_t base_reg,
                                           const si5351_params_t *params,
                                           uint8_t r_div_code,
                                           uint8_t div_by_4)
{
    uint8_t regs[8];

    if (params == NULL)
    {
        return SI5351_INVALID_PARAM;
    }

    regs[0] = (uint8_t)((params->p3 >> 8) & 0xFFU);
    regs[1] = (uint8_t)(params->p3 & 0xFFU);
    regs[2] = (uint8_t)(((r_div_code & 0x07U) << 4)
                        | (div_by_4 ? SI5351_MS_DIVBY4 : 0U)
                        | ((params->p1 >> 16) & 0x03U));
    regs[3] = (uint8_t)((params->p1 >> 8) & 0xFFU);
    regs[4] = (uint8_t)(params->p1 & 0xFFU);
    regs[5] = (uint8_t)(((params->p3 >> 12) & 0xF0U)
                        | ((params->p2 >> 16) & 0x0FU));
    regs[6] = (uint8_t)((params->p2 >> 8) & 0xFFU);
    regs[7] = (uint8_t)(params->p2 & 0xFFU);

    return si5351_write_registers(base_reg, regs, sizeof(regs));
}

static uint8_t si5351_ms_base_for_clk(si5351_clk_t clk)
{
    return (uint8_t)(SI5351_REG_MS0_PARAMETERS + ((uint8_t)clk * 8U));
}

static si5351_status_t si5351_choose_plan(uint32_t freq_hz,
                                          uint64_t *pll_freq_hz,
                                          uint8_t *r_div_code,
                                          uint8_t *div_by_4)
{
    uint8_t code;
    uint32_t r_div;

    if ((freq_hz < SI5351_MIN_FREQ_HZ) || (freq_hz > SI5351_MAX_FREQ_HZ)
        || (pll_freq_hz == NULL) || (r_div_code == NULL) || (div_by_4 == NULL))
    {
        return SI5351_INVALID_PARAM;
    }

    if (freq_hz > 150000000UL)
    {
        *pll_freq_hz = (uint64_t)freq_hz * 4ULL;
        *r_div_code = 0U;
        *div_by_4 = 1U;
        return ((*pll_freq_hz >= SI5351_MIN_PLL_HZ) && (*pll_freq_hz <= SI5351_MAX_PLL_HZ))
                   ? SI5351_OK
                   : SI5351_INVALID_PARAM;
    }

    for (code = 0U, r_div = 1U; code <= 7U; code++, r_div <<= 1U)
    {
        uint64_t output_before_r = (uint64_t)freq_hz * r_div;

        if ((SI5351_DEFAULT_PLL_HZ >= (output_before_r * 8ULL))
            && (SI5351_DEFAULT_PLL_HZ <= (output_before_r * 2048ULL)))
        {
            *pll_freq_hz = SI5351_DEFAULT_PLL_HZ;
            *r_div_code = code;
            *div_by_4 = 0U;
            return SI5351_OK;
        }

        if ((SI5351_MIN_PLL_HZ >= (output_before_r * 8ULL))
            && (SI5351_MIN_PLL_HZ <= (output_before_r * 2048ULL)))
        {
            *pll_freq_hz = SI5351_MIN_PLL_HZ;
            *r_div_code = code;
            *div_by_4 = 0U;
            return SI5351_OK;
        }
    }

    return SI5351_INVALID_PARAM;
}

si5351_status_t si5351_init(void)
{
    return si5351_init_with_xtal(SI5351_DEFAULT_XTAL_FREQ_HZ, SI5351_XTAL_LOAD_10PF);
}

si5351_status_t si5351_init_with_xtal(uint32_t xtal_freq_hz, si5351_xtal_load_t xtal_load)
{
    uint8_t clk;

    if ((xtal_freq_hz < 25000000UL) || (xtal_freq_hz > 27000000UL))
    {
        return SI5351_INVALID_PARAM;
    }

    g_si5351_xtal_freq_hz = xtal_freq_hz;

    if (si5351_disable_all_outputs() != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    for (clk = SI5351_REG_CLK0_CONTROL; clk < (SI5351_REG_CLK0_CONTROL + 8U); clk++)
    {
        if (si5351_write_register(clk, SI5351_CLK_CONTROL_PDN) != SI5351_OK)
        {
            return SI5351_ERROR;
        }
    }

    if (si5351_write_register(SI5351_REG_PLL_INPUT_SOURCE, 0x00U) != SI5351_OK)
    {
        return SI5351_ERROR;
    }
    if (si5351_write_register(SI5351_REG_XTAL_LOAD, (uint8_t)xtal_load) != SI5351_OK)
    {
        return SI5351_ERROR;
    }
    if (si5351_write_register(SI5351_REG_FANOUT_ENABLE, SI5351_FANOUT_ENABLE_ALL) != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    return SI5351_OK;
}

si5351_status_t si5351_check(void)
{
    return si5351_hal_status(HAL_I2C_IsDeviceReady(&hi2c2, SI5351_I2C_ADDR, 1, 1000));
}

si5351_status_t si5351_read_status(uint8_t *status)
{
    return si5351_read_register(SI5351_REG_DEVICE_STATUS, status);
}

uint8_t si5351_status_ready(uint8_t status)
{
    return ((status & (SI5351_STATUS_SYS_INIT | SI5351_STATUS_LOS_XTAL)) == 0U) ? 1U : 0U;
}

si5351_status_t si5351_set_frequency(si5351_clk_t clk, uint32_t freq_hz, si5351_drive_t drive)
{
    uint64_t pll_freq_hz;
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint8_t r_div_code;
    uint8_t div_by_4;
    uint8_t control;
    uint8_t ms_even_integer = 0U;
    si5351_params_t pll_params;
    si5351_params_t ms_params;
    si5351_status_t status;

    if ((clk > SI5351_CLK2) || (drive > SI5351_DRIVE_8MA))
    {
        return SI5351_INVALID_PARAM;
    }

    status = si5351_choose_plan(freq_hz, &pll_freq_hz, &r_div_code, &div_by_4);
    if (status != SI5351_OK)
    {
        return status;
    }

    status = si5351_calc_ratio(pll_freq_hz, g_si5351_xtal_freq_hz, &a, &b, &c);
    if (status != SI5351_OK)
    {
        return status;
    }
    status = si5351_calc_params(a, b, c, &pll_params);
    if (status != SI5351_OK)
    {
        return status;
    }

    if (div_by_4 != 0U)
    {
        ms_params.p1 = 0U;
        ms_params.p2 = 0U;
        ms_params.p3 = 1U;
    }
    else
    {
        status = si5351_calc_ratio(pll_freq_hz, freq_hz * (1UL << r_div_code), &a, &b, &c);
        if (status != SI5351_OK)
        {
            return status;
        }
        status = si5351_calc_params(a, b, c, &ms_params);
        if (status != SI5351_OK)
        {
            return status;
        }
        if ((b == 0U) && ((a & 1U) == 0U))
        {
            ms_even_integer = 1U;
        }
    }

    if (si5351_output_enable(clk, 0U) != SI5351_OK)
    {
        return SI5351_ERROR;
    }
    if (si5351_write_params(SI5351_REG_PLLA_PARAMETERS, &pll_params, 0U, 0U) != SI5351_OK)
    {
        return SI5351_ERROR;
    }
    if (si5351_write_params(si5351_ms_base_for_clk(clk), &ms_params, r_div_code, div_by_4) != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    control = SI5351_CLK_CONTROL_SRC_MS | (uint8_t)drive;
    if (((div_by_4 != 0U) || (ms_even_integer != 0U)) && (clk <= SI5351_CLK2))
    {
        control |= SI5351_CLK_CONTROL_INT;
    }
    if (si5351_write_register((uint8_t)(SI5351_REG_CLK0_CONTROL + (uint8_t)clk), control) != SI5351_OK)
    {
        return SI5351_ERROR;
    }
    if (si5351_write_register(SI5351_REG_PLL_RESET, SI5351_PLL_RESET_PLLA) != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    return si5351_output_enable(clk, 1U);
}

si5351_status_t si5351_output_enable(si5351_clk_t clk, uint8_t enable)
{
    uint8_t value;

    if (clk > SI5351_CLK2)
    {
        return SI5351_INVALID_PARAM;
    }
    if (si5351_read_register(SI5351_REG_OUTPUT_ENABLE, &value) != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    if (enable != 0U)
    {
        value &= (uint8_t)~(1U << (uint8_t)clk);
    }
    else
    {
        value |= (uint8_t)(1U << (uint8_t)clk);
    }

    return si5351_write_register(SI5351_REG_OUTPUT_ENABLE, value);
}

si5351_status_t si5351_disable_all_outputs(void)
{
    if (si5351_write_register(SI5351_REG_OUTPUT_ENABLE, 0xFFU) != SI5351_OK)
    {
        return SI5351_ERROR;
    }

    return si5351_write_register(SI5351_REG_CLK_DISABLE_STATE0, 0x00U);
}

si5351_status_t si5351_read_register(uint8_t reg, uint8_t *value)
{
    if (value == NULL)
    {
        return SI5351_INVALID_PARAM;
    }

    return si5351_hal_status(HAL_I2C_Mem_Read(&hi2c2, SI5351_I2C_ADDR, reg,
                                              I2C_MEMADD_SIZE_8BIT, value, 1, 1000));
}

si5351_status_t si5351_write_register(uint8_t reg, uint8_t value)
{
    return si5351_hal_status(HAL_I2C_Mem_Write(&hi2c2, SI5351_I2C_ADDR, reg,
                                               I2C_MEMADD_SIZE_8BIT, &value, 1, 1000));
}

si5351_status_t si5351_write_registers(uint8_t start_reg, const uint8_t *values, uint16_t count)
{
    if ((values == NULL) || (count == 0U))
    {
        return SI5351_INVALID_PARAM;
    }

    return si5351_hal_status(HAL_I2C_Mem_Write(&hi2c2, SI5351_I2C_ADDR, start_reg,
                                               I2C_MEMADD_SIZE_8BIT, (uint8_t *)values,
                                               count, 1000));
}

void si5351_bb_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = SI5351_SDA_Pin | SI5351_SCL_Pin;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(SI5351_SDA_GPIO_Port, &gpio);

    si5351_bb_drive_sda(1U);
    si5351_bb_drive_scl(1U);
    si5351_bb_delay();
}

si5351_status_t si5351_bb_check(void)
{
    uint8_t ack;

    si5351_bb_start();
    ack = si5351_bb_write_byte_raw((uint8_t)(SI5351_BB_ADDR_7BIT << 1U));
    si5351_bb_stop();

    return (ack != 0U) ? SI5351_OK : SI5351_ERROR;
}

si5351_status_t si5351_bb_read_register(uint8_t reg, uint8_t *value)
{
    uint8_t data;

    if (value == NULL)
    {
        return SI5351_INVALID_PARAM;
    }

    si5351_bb_start();
    if (si5351_bb_write_byte_raw((uint8_t)(SI5351_BB_ADDR_7BIT << 1U)) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }
    if (si5351_bb_write_byte_raw(reg) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }

    si5351_bb_start();
    if (si5351_bb_write_byte_raw((uint8_t)((SI5351_BB_ADDR_7BIT << 1U) | 1U)) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }
    data = si5351_bb_read_byte_raw(0U);
    si5351_bb_stop();

    *value = data;
    return SI5351_OK;
}

si5351_status_t si5351_bb_write_register(uint8_t reg, uint8_t value)
{
    si5351_bb_start();
    if (si5351_bb_write_byte_raw((uint8_t)(SI5351_BB_ADDR_7BIT << 1U)) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }
    if (si5351_bb_write_byte_raw(reg) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }
    if (si5351_bb_write_byte_raw(value) == 0U)
    {
        si5351_bb_stop();
        return SI5351_ERROR;
    }
    si5351_bb_stop();

    return SI5351_OK;
}

static void si5351_bb_delay(void)
{
    volatile uint32_t i;

    for (i = 0U; i < 6000U; i++)
    {
        __NOP();
    }
}

static void si5351_bb_drive_scl(uint8_t high)
{
    HAL_GPIO_WritePin(SI5351_SCL_GPIO_Port,
                      SI5351_SCL_Pin,
                      (high != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void si5351_bb_drive_sda(uint8_t high)
{
    HAL_GPIO_WritePin(SI5351_SDA_GPIO_Port,
                      SI5351_SDA_Pin,
                      (high != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t si5351_bb_read_sda(void)
{
    return (HAL_GPIO_ReadPin(SI5351_SDA_GPIO_Port, SI5351_SDA_Pin) == GPIO_PIN_SET) ? 1U : 0U;
}

static void si5351_bb_start(void)
{
    si5351_bb_drive_sda(1U);
    si5351_bb_drive_scl(1U);
    si5351_bb_delay();
    si5351_bb_drive_sda(0U);
    si5351_bb_delay();
    si5351_bb_drive_scl(0U);
    si5351_bb_delay();
}

static void si5351_bb_stop(void)
{
    si5351_bb_drive_sda(0U);
    si5351_bb_delay();
    si5351_bb_drive_scl(1U);
    si5351_bb_delay();
    si5351_bb_drive_sda(1U);
    si5351_bb_delay();
}

static uint8_t si5351_bb_write_byte_raw(uint8_t data)
{
    uint8_t bit;
    uint8_t ack;

    for (bit = 0U; bit < 8U; bit++)
    {
        si5351_bb_drive_sda((data & 0x80U) != 0U);
        si5351_bb_delay();
        si5351_bb_drive_scl(1U);
        si5351_bb_delay();
        si5351_bb_drive_scl(0U);
        si5351_bb_delay();
        data <<= 1U;
    }

    si5351_bb_drive_sda(1U);
    si5351_bb_delay();
    si5351_bb_drive_scl(1U);
    si5351_bb_delay();
    ack = (si5351_bb_read_sda() == 0U) ? 1U : 0U;
    si5351_bb_drive_scl(0U);
    si5351_bb_delay();

    return ack;
}

static uint8_t si5351_bb_read_byte_raw(uint8_t ack)
{
    uint8_t bit;
    uint8_t data = 0U;

    si5351_bb_drive_sda(1U);
    for (bit = 0U; bit < 8U; bit++)
    {
        data <<= 1U;
        si5351_bb_delay();
        si5351_bb_drive_scl(1U);
        si5351_bb_delay();
        if (si5351_bb_read_sda() != 0U)
        {
            data |= 1U;
        }
        si5351_bb_drive_scl(0U);
        si5351_bb_delay();
    }

    si5351_bb_drive_sda((ack != 0U) ? 0U : 1U);
    si5351_bb_delay();
    si5351_bb_drive_scl(1U);
    si5351_bb_delay();
    si5351_bb_drive_scl(0U);
    si5351_bb_delay();
    si5351_bb_drive_sda(1U);

    return data;
}
