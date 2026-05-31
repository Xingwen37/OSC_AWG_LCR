#ifndef OSC_WAVE_SOURCE_H
#define OSC_WAVE_SOURCE_H

/* 波形数据源层。当前实装 test 模式：启动时一次性 sinf+方波 LUT，tick 时
 * memcpy 进 osc_data 双缓冲后端 + commit。后续可加 ADC 模式（DMA 半满/满
 * 中断里直接 commit），view 端零感知。 */

typedef enum {
    OSC_SOURCE_TEST,
    OSC_SOURCE_ADC,   /* 占位：本次不实装 */
    OSC_SOURCE_COUNT
} osc_source_mode_t;

void osc_wave_source_init(void);                 /* 启动一次：预生成 LUT */
void osc_wave_source_set_mode(osc_source_mode_t mode);
void osc_wave_source_tick(void);                 /* 调度调用：产一帧 + commit */

#endif /* OSC_WAVE_SOURCE_H */
