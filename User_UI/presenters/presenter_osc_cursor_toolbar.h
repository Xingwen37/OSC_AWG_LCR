#ifndef PRESENTER_OSC_CURSOR_TOOLBAR_H
#define PRESENTER_OSC_CURSOR_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 初始化光标设置presenter
 */
void presenter_osc_cursor_toolbar_init(void);

/**
 * 更新光标设置presenter
 */
void presenter_osc_cursor_toolbar_update(void);

void event_init_osc_cursor_toolbar_setting_btn(void);

#ifdef __cplusplus
}
#endif

#endif /* PRESENTER_OSC_CURSOR_TOOLBAR_H */
