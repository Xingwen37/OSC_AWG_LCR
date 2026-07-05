/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    ac7100b_ad_da_regs.h
  * @brief   MCU-side constants for the FPGA ac7100b_ad_da_regs register map.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __AC7100B_AD_DA_REGS_H__
#define __AC7100B_AD_DA_REGS_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define AC7100B_AD_DA_BASE                         0x00200000UL
#define AC7100B_AD_DA_ID_VALUE                     0x41444441UL
#define AC7100B_AD_DA_VERSION_VALUE                0x00050000UL
#define AC7100B_AD_DA_SAMPLE_CLOCK_100M            100000000UL
#define AC7100B_AD_DA_REG_BLOCK_SIZE               0x170UL

#define AC7100B_AD_DA_REG_ID                       0x000UL
#define AC7100B_AD_DA_REG_VERSION                  0x004UL
#define AC7100B_AD_DA_REG_CONTROL                  0x008UL
#define AC7100B_AD_DA_REG_STATUS                   0x00CUL
#define AC7100B_AD_DA_REG_FREQ_WORD_LO             0x010UL
#define AC7100B_AD_DA_REG_FREQ_WORD_HI             0x014UL
#define AC7100B_AD_DA_REG_DAC8562_CONTROL          0x020UL
#define AC7100B_AD_DA_REG_DAC8562_DATA_A           0x024UL
#define AC7100B_AD_DA_REG_DAC8562_DATA_B           0x028UL
#define AC7100B_AD_DA_REG_DAC8562_STATUS           0x02CUL
#define AC7100B_AD_DA_REG_DAC8562_APPLIED_A        0x030UL
#define AC7100B_AD_DA_REG_DAC8562_APPLIED_B        0x034UL
#define AC7100B_AD_DA_REG_DAC8562_UPDATE_COUNT     0x038UL
#define AC7100B_AD_DA_REG_DAC1_CFG                 0x040UL
#define AC7100B_AD_DA_REG_DAC1_PHASE_OFFSET        0x044UL
#define AC7100B_AD_DA_REG_DAC2_CFG                 0x048UL
#define AC7100B_AD_DA_REG_DAC2_PHASE_OFFSET        0x04CUL
#define AC7100B_AD_DA_REG_IQ_WINDOW_SAMPLES        0x050UL
#define AC7100B_AD_DA_REG_IQ_WINDOW_CYCLES         0x054UL
#define AC7100B_AD_DA_REG_IQ_WINDOW_MODE           0x058UL
#define AC7100B_AD_DA_REG_SAMPLE_COUNT             0x05CUL
#define AC7100B_AD_DA_REG_CYCLE_COUNT              0x060UL
#define AC7100B_AD_DA_REG_IQ_I_A_LO                0x080UL
#define AC7100B_AD_DA_REG_IQ_I_A_HI                0x084UL
#define AC7100B_AD_DA_REG_IQ_Q_A_LO                0x088UL
#define AC7100B_AD_DA_REG_IQ_Q_A_HI                0x08CUL
#define AC7100B_AD_DA_REG_IQ_I_B_LO                0x090UL
#define AC7100B_AD_DA_REG_IQ_I_B_HI                0x094UL
#define AC7100B_AD_DA_REG_IQ_Q_B_LO                0x098UL
#define AC7100B_AD_DA_REG_IQ_Q_B_HI                0x09CUL
#define AC7100B_AD_DA_REG_MAG_A                    0x0A0UL
#define AC7100B_AD_DA_REG_PHASE_A                  0x0A4UL
#define AC7100B_AD_DA_REG_MAG_B                    0x0A8UL
#define AC7100B_AD_DA_REG_PHASE_B                  0x0ACUL
#define AC7100B_AD_DA_REG_CAPTURE_CONTROL          0x0B0UL
#define AC7100B_AD_DA_REG_CAPTURE_STATUS           0x0B4UL
#define AC7100B_AD_DA_REG_CAPTURE_ADDRESS          0x0B8UL
#define AC7100B_AD_DA_REG_CAPTURE_DATA             0x0BCUL
#define AC7100B_AD_DA_REG_ADC_A_MINMAX             0x0C0UL
#define AC7100B_AD_DA_REG_ADC_A_CLIP_COUNTS        0x0C4UL
#define AC7100B_AD_DA_REG_ADC_A_SUM_LO             0x0C8UL
#define AC7100B_AD_DA_REG_ADC_A_SUM_HI             0x0CCUL
#define AC7100B_AD_DA_REG_ADC_B_MINMAX             0x0D0UL
#define AC7100B_AD_DA_REG_ADC_B_CLIP_COUNTS        0x0D4UL
#define AC7100B_AD_DA_REG_ADC_B_SUM_LO             0x0D8UL
#define AC7100B_AD_DA_REG_ADC_B_SUM_HI             0x0DCUL
#define AC7100B_AD_DA_REG_ADC_DEBUG                0x0E0UL
#define AC7100B_AD_DA_REG_SAMPLE_CLOCK_HZ          0x0E4UL
#define AC7100B_AD_DA_REG_ADC_FRONTEND             0x0E8UL
#define AC7100B_AD_DA_REG_MODE                     0x0F0UL
#define AC7100B_AD_DA_REG_DAC1_FREQ_WORD_LO        0x0F4UL
#define AC7100B_AD_DA_REG_DAC1_FREQ_WORD_HI        0x0F8UL
#define AC7100B_AD_DA_REG_DAC2_FREQ_WORD_LO        0x0FCUL
#define AC7100B_AD_DA_REG_DAC2_FREQ_WORD_HI        0x100UL
#define AC7100B_AD_DA_REG_DAC1_AWG_CFG             0x104UL
#define AC7100B_AD_DA_REG_DAC2_AWG_CFG             0x108UL
#define AC7100B_AD_DA_REG_AWG_CONTROL              0x10CUL
#define AC7100B_AD_DA_REG_SCOPE_CONTROL            0x110UL
#define AC7100B_AD_DA_REG_SCOPE_STATUS             0x114UL
#define AC7100B_AD_DA_REG_SCOPE_A_DECIMATION       0x118UL
#define AC7100B_AD_DA_REG_SCOPE_B_DECIMATION       0x11CUL
#define AC7100B_AD_DA_REG_SCOPE_TRIGGER_CFG        0x120UL
#define AC7100B_AD_DA_REG_SCOPE_A_TRIGGER_LEVEL    0x124UL
#define AC7100B_AD_DA_REG_SCOPE_B_TRIGGER_LEVEL    0x128UL
#define AC7100B_AD_DA_REG_SCOPE_PRETRIGGER         0x12CUL
#define AC7100B_AD_DA_REG_SCOPE_CAPTURE_DEPTH      0x130UL
#define AC7100B_AD_DA_REG_SCOPE_READ_ADDRESS       0x134UL
#define AC7100B_AD_DA_REG_SCOPE_READ_DATA_A        0x138UL
#define AC7100B_AD_DA_REG_SCOPE_READ_DATA_B        0x13CUL
#define AC7100B_AD_DA_REG_SCOPE_STATS_A            0x140UL
#define AC7100B_AD_DA_REG_SCOPE_STATS_B            0x144UL
#define AC7100B_AD_DA_REG_FFT_CONTROL              0x150UL
#define AC7100B_AD_DA_REG_FFT_STATUS               0x154UL
#define AC7100B_AD_DA_REG_FFT_CONFIG               0x158UL
#define AC7100B_AD_DA_REG_FFT_READ_ADDRESS         0x15CUL
#define AC7100B_AD_DA_REG_FFT_READ_POWER           0x160UL
#define AC7100B_AD_DA_REG_FFT_PEAK_BIN             0x164UL
#define AC7100B_AD_DA_REG_FFT_PEAK_POWER           0x168UL
#define AC7100B_AD_DA_REG_FFT_FRAME_COUNT          0x16CUL

#define AC7100B_AD_DA_ADDR(offset)                 (AC7100B_AD_DA_BASE + (uint32_t)(offset))

#define AC7100B_CONTROL_ENABLE                     (1UL << 0)
#define AC7100B_CONTROL_START                      (1UL << 1)
#define AC7100B_CONTROL_STOP                       (1UL << 2)
#define AC7100B_CONTROL_PHASE_RESET                (1UL << 3)
#define AC7100B_CONTROL_CLEAR_STATUS               (1UL << 4)
#define AC7100B_CONTROL_CAPTURE_ARM                (1UL << 5)

#define AC7100B_STATUS_MMCM_LOCKED                 (1UL << 0)
#define AC7100B_STATUS_RUNNING                     (1UL << 1)
#define AC7100B_STATUS_WINDOW_DONE                 (1UL << 2)
#define AC7100B_STATUS_CORDIC_VALID                (1UL << 3)
#define AC7100B_STATUS_OVERFLOW                    (1UL << 4)
#define AC7100B_STATUS_CAPTURE_DONE                (1UL << 5)
#define AC7100B_STATUS_ADC_CLIP                    (1UL << 6)

#define AC7100B_DAC8562_STATUS_BUSY                (1UL << 0)
#define AC7100B_DAC8562_STATUS_INITIALIZED         (1UL << 1)
#define AC7100B_DAC8562_STATUS_ERROR               (1UL << 2)
#define AC7100B_DAC8562_STATUS_PENDING_A           (1UL << 3)
#define AC7100B_DAC8562_STATUS_PENDING_B           (1UL << 4)
#define AC7100B_DAC8562_CONTROL_UPDATE_A           (1UL << 8)
#define AC7100B_DAC8562_CONTROL_UPDATE_B           (1UL << 9)
#define AC7100B_DAC8562_CONTROL_UPDATE_ALL         (1UL << 10)
#define AC7100B_DAC8562_CONTROL_REINITIALIZE       (1UL << 11)
#define AC7100B_DAC8562_CONTROL_ZERO_ALL           (1UL << 12)
#define AC7100B_DAC8562_CONTROL_CLEAR_ERROR        (1UL << 13)

#define AC7100B_DAC_CFG_ENABLE                     (1UL << 0)
#define AC7100B_DAC_CFG_AMPLITUDE(value)           (((uint32_t)(value) & 0xFFUL) << 8)
#define AC7100B_DAC_CFG_OFFSET(value)              (((uint32_t)(value) & 0xFFUL) << 16)
#define AC7100B_DAC_CFG_VALUE(enable, amp, offset) \
  (((enable) ? AC7100B_DAC_CFG_ENABLE : 0UL) |     \
   AC7100B_DAC_CFG_AMPLITUDE(amp) |                \
   AC7100B_DAC_CFG_OFFSET(offset))

#define AC7100B_MODE_AWG                           1UL
#define AC7100B_AWG_CONTROL_SYNC_START             (1UL << 0)
#define AC7100B_AWG_CONTROL_DAC1_PHASE_RESET       (1UL << 1)
#define AC7100B_AWG_CONTROL_DAC2_PHASE_RESET       (1UL << 2)

#define AC7100B_SCOPE_CONTROL_RUN                  (1UL << 0)
#define AC7100B_SCOPE_CONTROL_STOP                 (1UL << 1)
#define AC7100B_SCOPE_CONTROL_SINGLE               (1UL << 2)
#define AC7100B_SCOPE_CONTROL_FORCE_TRIGGER        (1UL << 3)
#define AC7100B_SCOPE_CONTROL_CLEAR                (1UL << 4)
#define AC7100B_SCOPE_STATUS_ARMED                 (1UL << 0)
#define AC7100B_SCOPE_STATUS_TRIGGERED             (1UL << 1)
#define AC7100B_SCOPE_STATUS_DONE                  (1UL << 2)
#define AC7100B_SCOPE_STATUS_OVERFLOW              (1UL << 3)
#define AC7100B_SCOPE_STATUS_WRITE_COUNT(value)    (((uint32_t)(value) >> 16) & 0xFFFFUL)

#define AC7100B_SCOPE_TRIGGER_SOURCE_A             0x0UL
#define AC7100B_SCOPE_TRIGGER_SOURCE_B             0x1UL
#define AC7100B_SCOPE_TRIGGER_SOURCE_IMMEDIATE     0x2UL
#define AC7100B_SCOPE_TRIGGER_EDGE_RISING          (0x1UL << 2)
#define AC7100B_SCOPE_TRIGGER_EDGE_FALLING         (0x2UL << 2)
#define AC7100B_SCOPE_TRIGGER_A_MODE_RAW           (0x0UL << 4)
#define AC7100B_SCOPE_TRIGGER_A_MODE_MINMAX        (0x1UL << 4)
#define AC7100B_SCOPE_TRIGGER_A_MODE_AVERAGE       (0x2UL << 4)
#define AC7100B_SCOPE_TRIGGER_A_MODE_QDEBUG        (0x3UL << 4)
#define AC7100B_SCOPE_TRIGGER_B_MODE_RAW           (0x0UL << 6)
#define AC7100B_SCOPE_TRIGGER_B_MODE_MINMAX        (0x1UL << 6)
#define AC7100B_SCOPE_TRIGGER_B_MODE_AVERAGE       (0x2UL << 6)
#define AC7100B_SCOPE_TRIGGER_B_MODE_QDEBUG        (0x3UL << 6)

#define AC7100B_FFT_POINTS                         1024UL
#define AC7100B_FFT_NFFT_LOG2_1024                 10UL
#define AC7100B_FFT_BIN_MASK                       0x000003FFUL
#define AC7100B_FFT_WINDOW_RECT                    0UL
#define AC7100B_FFT_FORMAT_POWER32                 0UL

#define AC7100B_FFT_CONTROL_ENABLE                 (1UL << 0)
#define AC7100B_FFT_CONTROL_START                  (1UL << 1)
#define AC7100B_FFT_CONTROL_CLEAR                  (1UL << 2)
#define AC7100B_FFT_CONTROL_INPUT_SEL              (1UL << 4)
#define AC7100B_FFT_CONTROL_VALUE(input_sel, bits) \
  (((uint32_t)(bits)) |                            \
   ((input_sel) ? AC7100B_FFT_CONTROL_INPUT_SEL : 0UL))

#define AC7100B_FFT_STATUS_BUSY                    (1UL << 0)
#define AC7100B_FFT_STATUS_DONE                    (1UL << 1)
#define AC7100B_FFT_STATUS_OVERFLOW                (1UL << 2)
#define AC7100B_FFT_STATUS_INPUT_SEL               (1UL << 4)

#define AC7100B_FFT_CONFIG_NFFT_LOG2_MASK          0x000000FFUL
#define AC7100B_FFT_CONFIG_WINDOW_MASK             0x0000FF00UL
#define AC7100B_FFT_CONFIG_FORMAT_MASK             0x00FF0000UL
#define AC7100B_FFT_CONFIG_NFFT_LOG2(value)        (((uint32_t)(value)) & AC7100B_FFT_CONFIG_NFFT_LOG2_MASK)
#define AC7100B_FFT_CONFIG_WINDOW(value)           ((((uint32_t)(value)) << 8) & AC7100B_FFT_CONFIG_WINDOW_MASK)
#define AC7100B_FFT_CONFIG_FORMAT(value)           ((((uint32_t)(value)) << 16) & AC7100B_FFT_CONFIG_FORMAT_MASK)
#define AC7100B_FFT_CONFIG_EXPECTED                AC7100B_FFT_CONFIG_NFFT_LOG2(AC7100B_FFT_NFFT_LOG2_1024)

#define AC7100B_FFT_STATUS_IS_DONE(value)          ((((uint32_t)(value)) & AC7100B_FFT_STATUS_DONE) != 0UL)
#define AC7100B_FFT_STATUS_HAS_OVERFLOW(value)     ((((uint32_t)(value)) & AC7100B_FFT_STATUS_OVERFLOW) != 0UL)
#define AC7100B_FFT_BIN_TO_HZ_NUM(bin, sample_hz)  ((uint64_t)((uint32_t)(bin) & AC7100B_FFT_BIN_MASK) * (uint64_t)(sample_hz))
#define AC7100B_FFT_BIN_TO_HZ(bin, sample_hz)      (AC7100B_FFT_BIN_TO_HZ_NUM((bin), (sample_hz)) / AC7100B_FFT_POINTS)

#define AC7100B_ADC_FRONTEND_AC_X10                0x00UL
#define AC7100B_ADC_FRONTEND_AC_X1                 0x0AUL

#ifdef __cplusplus
}
#endif

#endif /* __AC7100B_AD_DA_REGS_H__ */
