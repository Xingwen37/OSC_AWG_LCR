#ifndef MODEL_AWG_TOOLBAR_H
#define MODEL_AWG_TOOLBAR_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void model_awg_toolbar_init(void);
bool model_awg_toolbar_get_visible(void);
void model_awg_toolbar_set_visible(bool visible);

#ifdef __cplusplus
}
#endif

#endif /* MODEL_AWG_TOOLBAR_H */
