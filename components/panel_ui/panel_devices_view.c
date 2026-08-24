#include "panel_devices_view.h"

#include <stdint.h>
#include <stdio.h>

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *button(lv_obj_t *screen, lv_coord_t x, lv_coord_t width,
                        const char *text, panel_color_t color,
                        lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(screen);
    lv_obj_set_pos(value, x, 105);
    lv_obj_set_size(value, width, 42);
    panel_widget_style_button(value, color);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(value, text,
                                         panel_theme_font_caption(), color);
    lv_obj_center(label);
    return value;
}

void panel_devices_view_create(bool show_back, lv_event_cb_t back_callback,
                               lv_event_cb_t manual_callback,
                               lv_event_cb_t rescan_callback,
                               panel_devices_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, show_back, back_callback, "ONLINE",
                        PANEL_COLOR_HEALTHY, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "DEVICES",
                              "EasyIot boards on this Wi-Fi network");
    button(screen, 208, 120, "+ MANUAL", PANEL_COLOR_MUTED,
           manual_callback);
    button(screen, 336, 128, "RESCAN", PANEL_COLOR_INFO, rescan_callback);

    handles->status = panel_widget_label(
        screen, "Searching for EasyIot devices", &lv_font_montserrat_14,
        PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 153);
    lv_obj_set_width(handles->status, PAGE_WIDTH);

    handles->list = lv_obj_create(screen);
    lv_obj_set_pos(handles->list, PAGE_MARGIN, 180);
    lv_obj_set_size(handles->list, PAGE_WIDTH, 282);
    lv_obj_set_flex_flow(handles->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(handles->list, 0, 0);
    lv_obj_set_style_pad_row(handles->list, 1, 0);
    lv_obj_set_style_bg_color(handles->list,
                              lv_color_hex(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_border_width(handles->list, 1, 0);
    lv_obj_set_style_border_color(handles->list,
                                  lv_color_hex(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_radius(handles->list, 8, 0);
}

void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    lv_event_cb_t row_callback, lv_obj_t **row_status_handles)
{
    if (!handles || !handles->list) return;
    lv_obj_clean(handles->list);
    for (size_t index = 0; index < item_count; ++index) {
        const panel_devices_view_item_t *item = &items[index];
        const easyiot_discovered_device_t *device = item->device;
        const bool on_dashboard = item->dashboard_control_count > 0;
        lv_obj_t *row = lv_obj_create(handles->list);
        lv_obj_set_size(row, LV_PCT(100), 72);
        lv_obj_set_flex_grow(row, 0);
        lv_obj_set_style_radius(row, 0, 0);
        lv_obj_set_style_bg_color(row,
                                  lv_color_hex(PANEL_COLOR_SURFACE_RAISED), 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(row, lv_color_hex(PANEL_COLOR_SURFACE),
                                  LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, row_callback, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)index);

        lv_obj_t *icon = panel_widget_label(
            row, LV_SYMBOL_HOME, panel_theme_font_title(),
            on_dashboard ? PANEL_COLOR_HEALTHY : PANEL_COLOR_BRAND);
        lv_obj_set_pos(icon, 10, 17);
        lv_obj_t *name = panel_widget_label(
            row, device->instance, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, 46, 7);
        lv_obj_set_width(name, 235);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        char status[48];
        if (!item->discovered)
            snprintf(status, sizeof(status), "NOT DISCOVERED");
        else if (on_dashboard)
            snprintf(status, sizeof(status), "%u ON DASHBOARD",
                     (unsigned)item->dashboard_control_count);
        else
            snprintf(status, sizeof(status), "%s",
                     item->saved ? "SAVED" : "DISCOVERED");
        row_status_handles[index] = panel_widget_label(
            row, status, panel_theme_font_caption(),
            !item->discovered ? PANEL_COLOR_WARNING
            : on_dashboard ? PANEL_COLOR_HEALTHY
                         : (item->saved ? PANEL_COLOR_INFO
                                       : PANEL_COLOR_MUTED));
        lv_obj_set_pos(row_status_handles[index], 286, 9);
        lv_obj_set_width(row_status_handles[index], 125);
        lv_obj_set_style_text_align(row_status_handles[index],
                                    LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(row_status_handles[index], LV_LABEL_LONG_DOT);

        char detail[160];
        if (item->discovered)
            snprintf(detail, sizeof(detail), "FW %s  |  %s:%u",
                     device->firmware[0] ? device->firmware : "unknown",
                     device->ipv4[0] ? device->ipv4 : device->hostname,
                     (unsigned)device->port);
        else
            snprintf(detail, sizeof(detail), "Saved address  %s:%u",
                     device->hostname, (unsigned)device->port);
        lv_obj_t *metadata = panel_widget_label(
            row, detail, panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_set_pos(metadata, 46, 36);
        lv_obj_set_width(metadata, 344);
        lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);
        lv_obj_t *arrow = panel_widget_label(
            row, ">", &lv_font_montserrat_20, PANEL_COLOR_BRAND);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -10, 0);
    }
}
