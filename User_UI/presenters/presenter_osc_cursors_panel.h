#ifndef PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H
#define PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 初始化光标设置presenter
 */
void presenter_osc_cursors_panel_init(void);

/**
 * 更新光标设置presenter
 */
void presenter_osc_cursors_panel_update(void);

void event_init_osc_cursors_panel(void);

#ifdef __cplusplus
}
#endif

#endif /* PRESENTER_OSCILLOSCOPE_CURSORS_TOOLBAR_H */
