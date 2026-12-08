#pragma once

#include "lvgl.h"
#include "panel_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *panel_confirm_dialog_create(lv_obj_t *screen,
                                      const char *title,
                                      const char *detail,
                                      const char *confirm_text,
                                      panel_color_t confirm_color,
                                      lv_event_cb_t cancel_callback,
                                      lv_event_cb_t confirm_callback);

#ifdef __cplusplus
}
#endif
