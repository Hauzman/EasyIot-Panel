#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "easyiot_protocol.h"

const char *panel_widget_feature_symbol(const easyiot_feature_t *feature);

lv_obj_t *panel_widget_label(lv_obj_t *parent, const char *text,
                             const lv_font_t *font, uint32_t color);
lv_obj_t *panel_widget_clock(lv_obj_t *parent, const lv_font_t *font);
lv_obj_t *panel_widget_entry_field(lv_obj_t *screen, const char *label, const char *placeholder,
                       lv_coord_t x, lv_coord_t y, lv_coord_t width, size_t max_length,
                       lv_event_cb_t input_callback);
lv_obj_t *panel_widget_entry_action(lv_obj_t *screen, const char *text, lv_event_cb_t callback);
lv_obj_t *panel_widget_entry_keyboard(lv_obj_t *screen, lv_obj_t *textarea,
                          lv_event_cb_t callback);
lv_obj_t *panel_widget_icon_plate(lv_obj_t *parent, const char *symbol,
                                  uint32_t color, lv_coord_t x,
                                  lv_coord_t y, lv_coord_t size);
void panel_widget_style_button(lv_obj_t *button, uint32_t color);
void panel_widget_style_primary_button(lv_obj_t *button);
lv_obj_t *panel_widget_board_icon(lv_obj_t *row);
lv_obj_t *panel_widget_brand_logo(lv_obj_t *parent, lv_coord_t x,
                                  lv_coord_t y);
lv_obj_t *panel_widget_header(lv_obj_t *screen, bool show_back,
                              lv_event_cb_t back_callback,
                              const char *status, uint32_t status_color,
                              bool action_leading,
                              const char *action_symbol,
                              lv_event_cb_t action_callback,
                              lv_obj_t **status_badge);
lv_obj_t *panel_widget_page_heading_with_detail(lv_obj_t *screen, const char *title,
                                               const char *subtitle, lv_obj_t **detail_out);
lv_obj_t *panel_widget_page_heading(lv_obj_t *screen, const char *title,
                                    const char *subtitle);
lv_obj_t *panel_widget_section_heading(lv_obj_t *screen, const char *title,
                                       lv_coord_t y);
lv_obj_t *panel_widget_footer_hint(lv_obj_t *screen, const char *text);
