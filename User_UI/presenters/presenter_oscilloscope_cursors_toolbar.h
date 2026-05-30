#ifndef PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 初始化光标设置presenter
 */
void presenter_oscilloscope_cursors_toolbar_init(void);

/**
 * 更新光标设置presenter
 */
void presenter_oscilloscope_cursors_toolbar_update(void);

void event_init_oscilloscope_cursors_toolbar_setting_buttom(void);

#ifdef __cplusplus
}
#endif

#endif /* PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H */
