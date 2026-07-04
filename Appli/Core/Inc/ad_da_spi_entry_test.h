#ifndef __AD_DA_SPI_ENTRY_TEST_H__
#define __AD_DA_SPI_ENTRY_TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define AD_DA_SPI_ENTRY_COUNT 4U

extern volatile uint32_t g_ad_da_spi_entry_done;
extern volatile uint32_t g_ad_da_spi_entry_pass_mask;
extern volatile uint32_t g_ad_da_spi_entry_fail_mask;
extern volatile uint32_t g_ad_da_spi_entry_id[AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_version[AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_writeback[AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_cross_read[AD_DA_SPI_ENTRY_COUNT][AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_error[AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_hal_status[AD_DA_SPI_ENTRY_COUNT];
extern volatile uint32_t g_ad_da_spi_entry_original_value;
extern volatile uint32_t g_ad_da_spi_entry_restored_value;

void ad_da_spi_entry_startup_test(void);

#ifdef __cplusplus
}
#endif

#endif /* __AD_DA_SPI_ENTRY_TEST_H__ */
