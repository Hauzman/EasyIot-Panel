#include "panel_feature_selector_view.h"

#include <stdio.h>

#include "panel_theme.h"
#include "panel_feature_visual.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
    BULK_BUTTON_GAP = 8,
    BULK_BUTTON_WIDTH = (PAGE_WIDTH - BULK_BUTTON_GAP) / 2,
};

static const char *visual_symbol(panel_feature_visual_t visual)
{
    switch (visual) {
    case PANEL_FEATURE_VISUAL_LIGHT: return LV_SYMBOL_CHARGE;
    case PANEL_FEATURE_VISUAL_GARDEN_VALVE: return LV_SYMBOL_TINT;
    case PANEL_FEATURE_VISUAL_COVER: return LV_SYMBOL_UP;
    case PANEL_FEATURE_VISUAL_CLIMATE_SENSOR: return "\xC2\xB0";
    case PANEL_FEATURE_VISUAL_SENSOR: return LV_SYMBOL_EYE_OPEN;
    case PANEL_FEATURE_VISUAL_SWITCH:
    default: return LV_SYMBOL_POWER;
    }
}

void panel_feature_selector_view_create(
    const char *device_name, const easyiot_feature_t *features,
    size_t feature_count, size_t selection_limit, const bool *selected,
    lv_event_cb_t back_callback, lv_event_cb_t checkbox_callback,
    lv_event_cb_t select_all_callback, lv_event_cb_t clear_all_callback,
    lv_event_cb_t apply_callback,
    panel_feature_selector_handles_t *handles)
{
    if (!features || !selected || !handles) return;
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "LOCAL",
                        PANEL_COLOR_HEALTHY, false, NULL, NULL, NULL);
    lv_obj_t *name = panel_widget_label(
        screen, device_name && device_name[0] ? device_name : "Board",
        panel_theme_font_title(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(name, PAGE_MARGIN, 57);
    lv_obj_set_width(name, PAGE_WIDTH);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_t *instruction = panel_widget_label(
        screen, "Choose controls for Home", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_set_pos(instruction, PAGE_MARGIN, 86);

    handles->select_all = lv_btn_create(screen);
    lv_obj_set_pos(handles->select_all, PAGE_MARGIN, 112);
    lv_obj_set_size(handles->select_all, BULK_BUTTON_WIDTH, 46);
    panel_widget_style_button(handles->select_all, PANEL_COLOR_BRAND);
    lv_obj_add_event_cb(handles->select_all, select_all_callback,
                        LV_EVENT_CLICKED, NULL);
    char select_text[24];
    if (selection_limit == 0)
        snprintf(select_text, sizeof(select_text), "Home is full");
    else if (feature_count <= selection_limit)
        snprintf(select_text, sizeof(select_text), "Select all");
    else
        snprintf(select_text, sizeof(select_text), "Select %u",
                 (unsigned)selection_limit);
    lv_obj_t *select_label = panel_widget_label(
        handles->select_all, select_text, panel_theme_font_caption(),
        PANEL_COLOR_BRAND);
    lv_obj_center(select_label);

    handles->clear_all = lv_btn_create(screen);
    lv_obj_set_pos(handles->clear_all,
                   PAGE_MARGIN + BULK_BUTTON_WIDTH + BULK_BUTTON_GAP, 112);
    lv_obj_set_size(handles->clear_all, BULK_BUTTON_WIDTH, 46);
    panel_widget_style_button(handles->clear_all, PANEL_COLOR_MUTED);
    lv_obj_add_event_cb(handles->clear_all, clear_all_callback,
                        LV_EVENT_CLICKED, NULL);
    lv_obj_t *clear_label = panel_widget_label(
        handles->clear_all, "Clear all", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_center(clear_label);

    if (feature_count == 0 || selection_limit == 0)
        lv_obj_add_state(handles->select_all, LV_STATE_DISABLED);
    if (feature_count == 0)
        lv_obj_add_state(handles->clear_all, LV_STATE_DISABLED);

    lv_obj_t *list = lv_obj_create(screen);
    lv_obj_set_pos(list, PAGE_MARGIN, 166);
    lv_obj_set_size(list, PAGE_WIDTH, 218);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_style_pad_row(list, 4, 0);
    panel_theme_style_surface(list, false);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    for (size_t index = 0; index < feature_count; ++index) {
        lv_obj_t *check = lv_checkbox_create(list);
        handles->checks[index] = check;
        char text[64];
        snprintf(text, sizeof(text), "%s  %s",
                 visual_symbol(panel_feature_visual_for(&features[index])),
                 features[index].name);
        lv_checkbox_set_text(check, text);
        lv_obj_set_width(check, LV_PCT(100));
        lv_obj_set_height(check, 48);
        lv_obj_set_style_text_font(check, panel_theme_font_body(), 0);
        lv_obj_set_style_text_color(check, panel_theme_color(PANEL_COLOR_TEXT), 0);
        lv_obj_set_style_bg_color(check, panel_theme_color(PANEL_COLOR_SUNK),
                                  LV_PART_INDICATOR);
        lv_obj_set_style_border_color(check, panel_theme_color(PANEL_COLOR_DIVIDER),
                                      LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(check, panel_theme_color(PANEL_COLOR_BRAND),
                                  LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(check, panel_theme_color(PANEL_COLOR_BRAND),
                                      LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_add_event_cb(check, checkbox_callback,
                            LV_EVENT_VALUE_CHANGED, NULL);
        if (selected[index]) lv_obj_add_state(check, LV_STATE_CHECKED);
    }
    if (feature_count == 0) {
        lv_obj_t *empty = panel_widget_label(
            list, "No supported dashboard features", panel_theme_font_body(),
            PANEL_COLOR_WARNING);
        lv_obj_center(empty);
    }
    handles->status = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 390);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->apply = lv_btn_create(screen);
    lv_obj_set_pos(handles->apply, PAGE_MARGIN, 414);
    lv_obj_set_size(handles->apply, PAGE_WIDTH, 50);
    panel_widget_style_primary_button(handles->apply);
    lv_obj_add_event_cb(handles->apply, apply_callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        handles->apply, "Save controls", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(label);
}
