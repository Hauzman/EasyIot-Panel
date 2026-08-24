#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

lv_obj_t *panel_widget_label(lv_obj_t *parent, const char *text,
                             const lv_font_t *font, uint32_t color);
void panel_widget_style_button(lv_obj_t *button, uint32_t color);
lv_obj_t *panel_widget_header(lv_obj_t *screen, bool show_back,
                              lv_event_cb_t back_callback,
                              const char *status, uint32_t status_color,
                              const char *action_symbol,
                              lv_event_cb_t action_callback,
                              lv_obj_t **status_badge);
lv_obj_t *panel_widget_page_heading(lv_obj_t *screen, const char *title,
                                    const char *subtitle);
