#include "ad_da_spi_entry_test.h"

#include "ac7100b_ad_da_regs.h"
#include "fpga_axil.h"
#include "spi.h"

#define AD_DA_SPI_ENTRY_ALL_MASK ((1UL << AD_DA_SPI_ENTRY_COUNT) - 1UL)
#define AD_DA_SPI_ENTRY_ID        0x41444441UL
#define AD_DA_SPI_ENTRY_VERSION   0x00050000UL
#define AD_DA_SPI_ENTRY_STROBE    0x0FU

volatile uint32_t g_ad_da_spi_entry_done;
volatile uint32_t g_ad_da_spi_entry_pass_mask;
volatile uint32_t g_ad_da_spi_entry_fail_mask;
volatile uint32_t g_ad_da_spi_entry_id[AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_version[AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_writeback[AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_cross_read[AD_DA_SPI_ENTRY_COUNT][AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_error[AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_hal_status[AD_DA_SPI_ENTRY_COUNT];
volatile uint32_t g_ad_da_spi_entry_original_value;
volatile uint32_t g_ad_da_spi_entry_restored_value;

static const uint32_t s_patterns[AD_DA_SPI_ENTRY_COUNT] = {
  0x22220002UL, 0x33330003UL, 0x44440004UL, 0x55550005UL
};

static int read_expected(fpga_axil_channel_t *channel, uint32_t index,
                         uint32_t address, uint32_t expected,
                         volatile uint32_t *result, uint32_t error)
{
  uint32_t value = 0U;
  HAL_StatusTypeDef status = HAL_ERROR;
  for (uint32_t attempt = 0U; attempt < 3U; ++attempt)
  {
    status = fpga_axil_read32(channel, address, &value);
    if ((status == HAL_OK) && (value == expected))
    {
      *result = value;
      return 1;
    }
  }
  if ((status != HAL_OK) || (value != expected))
  {
    *result = value;
    g_ad_da_spi_entry_error[index] = error;
    return 0;
  }
  *result = value;
  return 1;
}

void ad_da_spi_entry_startup_test(void)
{
  fpga_axil_channel_t channels[AD_DA_SPI_ENTRY_COUNT];
  SPI_HandleTypeDef *spis[AD_DA_SPI_ENTRY_COUNT] = {&hspi2, &hspi3, &hspi4, &hspi5};
  GPIO_TypeDef *ports[AD_DA_SPI_ENTRY_COUNT] = {
    FPGA_AXIL_SPI2_CS_PORT, FPGA_AXIL_SPI3_CS_PORT,
    FPGA_AXIL_SPI4_CS_PORT, FPGA_AXIL_SPI5_CS_PORT
  };
  const uint16_t pins[AD_DA_SPI_ENTRY_COUNT] = {
    FPGA_AXIL_SPI2_CS_PIN, FPGA_AXIL_SPI3_CS_PIN,
    FPGA_AXIL_SPI4_CS_PIN, FPGA_AXIL_SPI5_CS_PIN
  };
  const uint32_t id_address = AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_ID);
  const uint32_t version_address = AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_VERSION);
  const uint32_t scratch_address = AC7100B_AD_DA_ADDR(AC7100B_AD_DA_REG_IQ_WINDOW_SAMPLES);
  uint32_t pass_mask = 0U;

  g_ad_da_spi_entry_done = 0U;
  g_ad_da_spi_entry_pass_mask = 0U;
  g_ad_da_spi_entry_fail_mask = 0U;
  g_ad_da_spi_entry_original_value = 0U;
  g_ad_da_spi_entry_restored_value = 0U;

  for (uint32_t i = 0U; i < AD_DA_SPI_ENTRY_COUNT; ++i)
  {
    g_ad_da_spi_entry_error[i] = 0U;
    g_ad_da_spi_entry_hal_status[i] = HAL_OK;
    fpga_axil_channel_init(&channels[i], spis[i], ports[i], pins[i],
                           &g_ad_da_spi_entry_hal_status[i]);
    if (fpga_axil_configure_spi(spis[i], &g_ad_da_spi_entry_hal_status[i]) != HAL_OK)
    {
      g_ad_da_spi_entry_error[i] = 0x0100UL + i;
    }
  }

  if (fpga_axil_read32(&channels[0], scratch_address,
                       (uint32_t *)&g_ad_da_spi_entry_original_value) != HAL_OK)
  {
    g_ad_da_spi_entry_error[0] = 0x0200UL;
  }

  for (uint32_t writer = 0U; writer < AD_DA_SPI_ENTRY_COUNT; ++writer)
  {
    int pass = (g_ad_da_spi_entry_error[writer] == 0U);
    pass &= read_expected(&channels[writer], writer, id_address,
                          AD_DA_SPI_ENTRY_ID, &g_ad_da_spi_entry_id[writer], 0x1000UL + writer);
    pass &= read_expected(&channels[writer], writer, version_address,
                          AD_DA_SPI_ENTRY_VERSION, &g_ad_da_spi_entry_version[writer], 0x1100UL + writer);

    if (pass && (fpga_axil_write32(&channels[writer], scratch_address,
                                   s_patterns[writer], AD_DA_SPI_ENTRY_STROBE) != HAL_OK))
    {
      g_ad_da_spi_entry_error[writer] = 0x1200UL + writer;
      pass = 0;
    }
    if (pass)
    {
      pass &= read_expected(&channels[writer], writer, scratch_address,
                            s_patterns[writer], &g_ad_da_spi_entry_writeback[writer],
                            0x1300UL + writer);
    }

    for (uint32_t reader = 0U; pass && (reader < AD_DA_SPI_ENTRY_COUNT); ++reader)
    {
      pass &= read_expected(&channels[reader], writer, scratch_address,
                            s_patterns[writer],
                            &g_ad_da_spi_entry_cross_read[writer][reader],
                            0x1400UL + (writer << 4) + reader);
    }
    if (pass)
    {
      pass_mask |= (1UL << writer);
    }
  }

  if (fpga_axil_write32(&channels[0], scratch_address,
                        g_ad_da_spi_entry_original_value, AD_DA_SPI_ENTRY_STROBE) == HAL_OK)
  {
    (void)fpga_axil_read32(&channels[0], scratch_address,
                           (uint32_t *)&g_ad_da_spi_entry_restored_value);
  }
  if (g_ad_da_spi_entry_restored_value != g_ad_da_spi_entry_original_value)
  {
    pass_mask = 0U;
    g_ad_da_spi_entry_error[0] = 0x2000UL;
  }

  g_ad_da_spi_entry_pass_mask = pass_mask;
  g_ad_da_spi_entry_fail_mask = AD_DA_SPI_ENTRY_ALL_MASK & ~pass_mask;
  g_ad_da_spi_entry_done = 1U;
}
