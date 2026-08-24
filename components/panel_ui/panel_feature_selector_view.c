#include "panel_feature_selector_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

void panel_feature_selector_view_create(
    const char *device_name, const easyiot_feature_t *features,
    size_t feature_count, const bool *selected, lv_event_cb_t back_callback,
    lv_event_cb_t checkbox_callback, lv_event_cb_t apply_callback,
    panel_feature_selector_handles_t *handles)
{
    if (!features || !selected || !handles) return;
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "LOCAL",
                        PANEL_COLOR_HEALTHY, NULL, NULL, NULL);
    panel_widget_page_heading(
        screen, "DASHBOARD CONTROLS",
        device_name && device_name[0] ? device_name : "EasyIot device");

    lv_obj_t *list = lv_obj_create(screen);
    lv_obj_set_pos(list, PAGE_MARGIN, 116);
    lv_obj_set_size(list, PAGE_WIDTH, 260);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_style_pad_row(list, 4, 0);
    panel_theme_style_surface(list, false);
    for (size_t index = 0; index < feature_count; ++index) {
        lv_obj_t *check = lv_checkbox_create(list);
        handles->checks[index] = check;
        lv_checkbox_set_text(check, features[index].name);
        lv_obj_set_width(check, LV_PCT(100));
        lv_obj_set_height(check, 44);
        lv_obj_set_style_text_font(check, panel_theme_font_body(), 0);
        lv_obj_set_style_text_color(check, lv_color_hex(PANEL_COLOR_TEXT), 0);
        lv_obj_add_event_cb(check, checkbox_callback,
                            LV_EVENT_VALUE_CHANGED, NULL);
        if (selected[index]) lv_obj_add_state(check, LV_STATE_CHECKED);
    }
    if (feature_count == 0) {
        lv_obj_t *empty = panel_widget_label(
            list, "No supported controls returned", panel_theme_font_body(),
            PANEL_COLOR_WARNING);
        lv_obj_center(empty);
    }
    handles->status = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 388);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->apply = lv_btn_create(screen);
    lv_obj_set_pos(handles->apply, PAGE_MARGIN, 406);
    lv_obj_set_size(handles->apply, PAGE_WIDTH, 58);
    panel_widget_style_button(handles->apply, PANEL_COLOR_BRAND);
    lv_obj_add_event_cb(handles->apply, apply_callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        handles->apply, "SAVE DASHBOARD", panel_theme_font_body(),
        PANEL_COLOR_BRAND);
    lv_obj_center(label);
}
