/**
 * @file fpga_axil.h
 *
 * PC-simulator empty shell for Appli/Core/Inc/fpga_axil.h.
 *
 * bridge/ui_fpga_backend.h includes this header for fpga_axil_bus_id_t
 * (used in ui_fpga_backend_config_t). On PC the FPGA bus doesn't exist;
 * only the type definition is needed so the header parses. The real
 * hardware header additionally pulls main.h/HAL — none of that here.
 */
#ifndef __FPGA_AXIL_H__
#define __FPGA_AXIL_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
  FPGA_AXIL_BUS_SPI2 = 2,
  FPGA_AXIL_BUS_SPI3 = 3,
  FPGA_AXIL_BUS_SPI4 = 4,
  FPGA_AXIL_BUS_SPI5 = 5
} fpga_axil_bus_id_t;

#ifdef __cplusplus
}
#endif

#endif /* __FPGA_AXIL_H__ */
