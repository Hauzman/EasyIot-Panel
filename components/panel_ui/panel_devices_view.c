#include "panel_devices_view.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "onofre_logo.h"
#include "panel_device_metadata.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
    ROW_WIDTH = PAGE_WIDTH,
    ROW_HEIGHT = 58,
    ROW_TEXT_X = 50,
    ROW_TEXT_GAP = 10,
    ROW_RIGHT_INSET = 10,
    ROW_ARROW_WIDTH = 24,
    ROW_TEXT_WIDTH = ROW_WIDTH - ROW_TEXT_X - ROW_TEXT_GAP -
                           ROW_RIGHT_INSET - ROW_ARROW_WIDTH,
};

static lv_obj_t *button(lv_obj_t *screen, lv_coord_t x, lv_coord_t y,
                        lv_coord_t width,
                        const char *text, panel_color_t color,
                        lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(screen);
    lv_obj_set_pos(value, x, y);
    lv_obj_set_size(value, width, 44);
    panel_theme_style_surface(value, true);
    lv_obj_set_style_radius(value, 12, 0);
    lv_obj_set_style_bg_color(value, panel_theme_color(PANEL_COLOR_SUNK), LV_STATE_PRESSED);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(value, text,
                                         panel_theme_font_caption(), color);
    lv_obj_center(label);
    return value;
}

static void board_tab(lv_obj_t *screen, lv_coord_t x, const char *text,
                      bool selected, lv_event_cb_t callback)
{
    lv_obj_t *tab = lv_btn_create(screen);
    lv_obj_set_pos(tab, x, 3);
    lv_obj_set_size(tab, (PAGE_WIDTH - 6) / 2, 44);
    if (selected) panel_widget_style_primary_button(tab);
    else {
        panel_theme_style_surface(tab, false);
        lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(tab, 0, 0);
    }
    lv_obj_set_style_radius(tab, LV_RADIUS_CIRCLE, 0);
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    if (selected) lv_obj_clear_flag(tab, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_add_event_cb(tab, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(
        tab, text, panel_theme_font_body(),
        selected ? PANEL_COLOR_BACKGROUND : PANEL_COLOR_TEXT);
    lv_obj_center(label);
}

void panel_devices_view_create(bool show_back, bool wifi_online,
                               panel_devices_tab_t active_tab,
                               bool show_offline_saved,
                               lv_event_cb_t back_callback,
                               lv_event_cb_t saved_tab_callback,
                               lv_event_cb_t add_tab_callback,
                               lv_event_cb_t manual_callback,
                               lv_event_cb_t rescan_callback,
                               lv_event_cb_t offline_filter_callback,
                               lv_event_cb_t check_boards_callback,
                               panel_devices_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    handles->active_tab = active_tab;
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, show_back, back_callback,
                        wifi_online ? "ONLINE" : "OFFLINE",
                        wifi_online ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING,
                        false, NULL, NULL, &handles->header_status);
    const bool discover = active_tab == PANEL_DEVICES_TAB_DISCOVER;
    lv_obj_t *tabs = lv_obj_create(screen);
    lv_obj_set_pos(tabs, PAGE_MARGIN, 56);
    lv_obj_set_size(tabs, PAGE_WIDTH, 50);
    panel_theme_style_surface(tabs, true);
    lv_obj_set_style_radius(tabs, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(tabs, 0, 0);
    lv_obj_set_style_pad_all(tabs, 0, 0);
    lv_obj_clear_flag(tabs, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    board_tab(tabs, 3, LV_SYMBOL_LIST "  My boards", !discover, saved_tab_callback);
    board_tab(tabs, PAGE_WIDTH / 2, LV_SYMBOL_PLUS "  Add board", discover, add_tab_callback);
    if (discover) {
        handles->rescan = button(screen, PAGE_MARGIN, 109, 220, LV_SYMBOL_REFRESH "  Rescan",
                                 PANEL_COLOR_BRAND, rescan_callback);
        if (!wifi_online) lv_obj_add_state(handles->rescan, LV_STATE_DISABLED);
        button(screen, PAGE_MARGIN + 228, 109, 220, LV_SYMBOL_PLUS "  Add by address",
               PANEL_COLOR_MUTED, manual_callback);
    } else {
        button(screen, PAGE_MARGIN, 111, 216, "Check all boards", PANEL_COLOR_BRAND, check_boards_callback);
        button(screen, 258, 111, 206,
               show_offline_saved ? LV_SYMBOL_EYE_CLOSE "  Hide offline boards"
                                  : LV_SYMBOL_EYE_OPEN "  Show offline boards",
               show_offline_saved ? PANEL_COLOR_INFO : PANEL_COLOR_MUTED,
               offline_filter_callback);
    }

    handles->status = panel_widget_label(
        screen, discover ? "Searching for EasyIot devices"
                         : "Saved boards",
        &lv_font_montserrat_14,
        PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, PAGE_MARGIN + 2, discover ? 156 : 162);
    lv_obj_set_width(handles->status, PAGE_WIDTH);

    handles->list = lv_obj_create(screen);
    const lv_coord_t list_y = discover ? 177 : 186;
    lv_obj_set_pos(handles->list, PAGE_MARGIN, list_y);
    lv_obj_set_size(handles->list, PAGE_WIDTH, 480 - PAGE_MARGIN - list_y);
    lv_obj_set_flex_flow(handles->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(handles->list, 0, 0);
    lv_obj_set_style_pad_row(handles->list, 1, 0);
    lv_obj_set_style_bg_opa(handles->list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(handles->list, 0, 0);
    lv_obj_set_style_radius(handles->list, 0, 0);
    lv_obj_set_scrollbar_mode(handles->list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_bg_color(handles->list,
                              panel_theme_color(PANEL_COLOR_MUTED),
                              LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(handles->list, LV_OPA_50,
                            LV_PART_SCROLLBAR);
}

static void set_metadata(lv_obj_t *label, const easyiot_discovered_device_t *device,
                         bool current, const char *firmware)
{
    char endpoint[152];
    const char *host = device->ipv4[0] ? device->ipv4 : device->hostname;
    if (!panel_device_metadata_format(host, device->port, firmware, current,
                                      endpoint, sizeof(endpoint)))
        snprintf(endpoint, sizeof(endpoint), "Endpoint unavailable");
    if (strcmp(lv_label_get_text(label), endpoint) != 0) lv_label_set_text(label, endpoint);
}

void panel_board_row_show_update(const panel_board_row_firmware_t *widgets, bool show)
{
    if (show == !lv_obj_has_flag(widgets->update_icon, LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_add_flag(show ? widgets->plain_icon : widgets->update_icon, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(show ? widgets->update_icon : widgets->plain_icon, LV_OBJ_FLAG_HIDDEN);
}

void panel_board_row_update_firmware(const panel_board_row_firmware_t *widgets,
    const easyiot_discovered_device_t *device, bool discovered, const panel_board_offer_t *offer)
{
    set_metadata(widgets->metadata, device, discovered || offer->installed[0],
                 offer->installed[0] ? offer->installed : device->firmware);
    panel_board_row_show_update(widgets, offer->available[0] != 0);
}

void panel_board_detail_update_firmware(lv_obj_t *label, const char *fallback, bool discovered,
                                        const panel_board_offer_t *offer)
{
    const char *installed = offer->installed[0] ? offer->installed : fallback;
    char text[80];
    if (offer->available[0])
        snprintf(text, sizeof(text), "%s   |   %s available", installed, offer->available);
    else if (!offer->installed[0] && !discovered && installed[0])
        snprintf(text, sizeof(text), "%s (last known)", installed);
    else snprintf(text, sizeof(text), "%s", installed[0] ? installed : "Unknown");
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

static lv_obj_t *board_update_icon(lv_obj_t *row)
{
    lv_obj_t *icon = lv_img_create(row);
    lv_img_set_src(icon, &onofre_board_update_icon);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 9, -2);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
    return icon;
}

void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    const char *empty_text,
    lv_event_cb_t row_callback)
{
    if (!handles || !handles->list) return;
    const lv_coord_t scroll_y = lv_obj_get_scroll_y(handles->list);
    lv_obj_clean(handles->list);
    for (size_t index = 0; index < item_count; ++index) {
        const panel_devices_view_item_t *item = &items[index];
        const easyiot_discovered_device_t *device = item->device;
        const bool saved_view = handles->active_tab == PANEL_DEVICES_TAB_DASHBOARD;
        lv_obj_t *row = lv_obj_create(handles->list);
        lv_obj_set_size(row, LV_PCT(100), saved_view ? ROW_HEIGHT : 56);
        lv_obj_set_flex_grow(row, 0);
        lv_obj_set_style_radius(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_set_style_bg_color(row,
                                  panel_theme_color(PANEL_COLOR_SURFACE_RAISED), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(row, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        if (row_callback) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(row, panel_theme_color(PANEL_COLOR_SURFACE),
                                      LV_STATE_PRESSED);
            lv_obj_add_event_cb(row, row_callback, LV_EVENT_CLICKED,
                                (void *)(uintptr_t)item->source_index);
        }

        lv_obj_t *mark = panel_widget_board_icon(row);
        lv_obj_t *name = panel_widget_label(
            row, device->instance, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_pos(name, ROW_TEXT_X, 6);
        lv_coord_t name_width = ROW_TEXT_WIDTH;
        const char *issue = NULL;
        panel_color_t issue_color = PANEL_COLOR_MUTED;
        if (item->session_known && item->session_status.role != PANEL_STATUS_HEALTHY) {
            issue = item->session_status.text;
            if (item->session_status.role == PANEL_STATUS_ERROR) issue_color = PANEL_COLOR_ERROR;
            else if (item->session_status.role == PANEL_STATUS_WARNING) issue_color = PANEL_COLOR_WARNING;
        } else if (saved_view && !item->discovered && !item->session_known) {
            issue = "SAVED OFFLINE";
        }
        if (issue) {
            lv_obj_t *label = panel_widget_label(row, issue, panel_theme_font_caption(), issue_color);
            const lv_coord_t width = lv_txt_get_width(issue, strlen(issue), panel_theme_font_caption(),
                                                      0, LV_TEXT_FLAG_NONE);
            name_width -= width + ROW_TEXT_GAP;
            lv_obj_set_pos(label, ROW_TEXT_X + name_width + ROW_TEXT_GAP, 9);
        }
        lv_obj_set_size(name, name_width, 22);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);

        lv_obj_t *metadata = panel_widget_label(
            row, "", panel_theme_font_caption(), issue ? PANEL_COLOR_MUTED : PANEL_COLOR_BRAND);
        set_metadata(metadata, device, item->discovered, device->firmware);
        if (item->firmware_widgets) {
            item->firmware_widgets->plain_icon = mark;
            item->firmware_widgets->update_icon = board_update_icon(row);
            item->firmware_widgets->metadata = metadata;
        }
        lv_obj_set_pos(metadata, ROW_TEXT_X, 31);
        lv_obj_set_size(metadata, ROW_TEXT_WIDTH, 18);
        lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);
        if (row_callback) {
            lv_obj_t *arrow = panel_widget_label(
                row, LV_SYMBOL_RIGHT, &lv_font_montserrat_20,
                PANEL_COLOR_BRAND);
            lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -ROW_RIGHT_INSET, 0);
        }
    }
    if (item_count == 0) {
        lv_obj_t *empty = panel_widget_label(
            handles->list, empty_text,
            panel_theme_font_body(), PANEL_COLOR_MUTED);
        lv_obj_add_flag(empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_width(empty, PAGE_WIDTH - 40);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(empty);
    }
    if (scroll_y > 0) {
        lv_obj_update_layout(handles->list);
        lv_obj_scroll_to_y(handles->list, scroll_y, LV_ANIM_OFF);
    }
}

static lv_obj_t *board_info_row(lv_obj_t *parent, lv_coord_t y, const char *label,
                           const char *value, lv_obj_t **label_handle)
{
    lv_obj_t *key = panel_widget_label(parent, label, panel_theme_font_caption(),
                                       PANEL_COLOR_MUTED);
    if (label_handle) *label_handle = key;
    lv_obj_set_pos(key, 14, y);
    lv_obj_t *text = panel_widget_label(parent, value && value[0] ? value : "Unknown",
                                       panel_theme_font_caption(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(text, 140, y);
    lv_obj_set_width(text, PAGE_WIDTH - 158);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(text, LV_LABEL_LONG_DOT);
    return text;
}

void panel_board_detail_update_identity(const panel_board_detail_handles_t *handles,
    const easyiot_discovered_device_t *device, bool discovered)
{
    const char *host = device->ipv4[0] ? device->ipv4 : device->hostname;
    const char *kind = "Last address";
    if (discovered) kind = panel_device_host_is_ipv4(host) ? "IP address" : "Hostname";
    char address[80];
    if (host[0] && device->port && device->port != 80)
        snprintf(address, sizeof(address), "%s:%u", host, (unsigned)device->port);
    else snprintf(address, sizeof(address), "%s", host[0] ? host : "Unknown");
    lv_label_set_text(handles->address_label, kind);
    lv_label_set_text(handles->address, address);
    lv_label_set_text(handles->title, device->instance[0] ? device->instance : device->hardware_id);
}

void panel_board_detail_update_action(const panel_board_detail_handles_t *handles,
                                      panel_ui_board_update_state_t state, bool can_update)
{
    const char *status = "";
    panel_color_t color = PANEL_COLOR_MUTED;
    switch (state) {
    case PANEL_UI_BOARD_UPDATE_SENDING: status = "Sending update request..."; break;
    case PANEL_UI_BOARD_UPDATE_VERIFYING: status = "Checking installed firmware..."; break;
    case PANEL_UI_BOARD_UPDATE_UPDATED: status = "Firmware updated"; color = PANEL_COLOR_HEALTHY; break;
    case PANEL_UI_BOARD_UPDATE_FAILED: status = "Update request failed"; color = PANEL_COLOR_ERROR; break;
    case PANEL_UI_BOARD_UPDATE_UNCONFIRMED: status = "Update not confirmed"; color = PANEL_COLOR_WARNING; break;
    case PANEL_UI_BOARD_UPDATE_OTHER_VERSION: status = "Board reported a different firmware version"; color = PANEL_COLOR_WARNING; break;
    case PANEL_UI_BOARD_UPDATE_BUSY: status = "Another board is updating"; break;
    case PANEL_UI_BOARD_UPDATE_IDLE: break;
    }
    if (strcmp(status, lv_label_get_text(handles->status)) != 0) {
        lv_label_set_text(handles->status, status);
        lv_obj_set_style_text_color(handles->status, panel_theme_color(color), 0);
    }
    if (status[0]) lv_obj_clear_flag(handles->status, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(handles->status, LV_OBJ_FLAG_HIDDEN);
    if (can_update) lv_obj_clear_flag(handles->update, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(handles->update, LV_OBJ_FLAG_HIDDEN);
    if (state == PANEL_UI_BOARD_UPDATE_SENDING || state == PANEL_UI_BOARD_UPDATE_VERIFYING)
        lv_obj_add_state(handles->remove, LV_STATE_DISABLED);
    else lv_obj_clear_state(handles->remove, LV_STATE_DISABLED);
}

lv_obj_t *panel_board_detail_view_create(
    const easyiot_discovered_device_t *device, bool discovered,
    const easyiot_feature_t *const *features, size_t count,
    lv_event_cb_t back, lv_event_cb_t choose,
    lv_event_cb_t remove_controls, lv_event_cb_t remove_board, lv_event_cb_t update_board,
    panel_board_detail_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    button(screen, PAGE_MARGIN, 6, 48, LV_SYMBOL_LEFT, PANEL_COLOR_TEXT, back);
    lv_obj_t *title = panel_widget_label(screen, device->instance,
        panel_theme_font_title(), PANEL_COLOR_BRAND);
    handles->title = title;
    lv_obj_set_pos(title, 72, 12);
    lv_obj_set_width(title, 336);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);

    lv_obj_t *body = lv_obj_create(screen);
    lv_obj_remove_style_all(body);
    lv_obj_set_pos(body, PAGE_MARGIN, 60);
    lv_obj_set_size(body, PAGE_WIDTH, 412);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(body, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 8, 0);
    panel_widget_label(body, "Board info",
        panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_t *info = lv_obj_create(body);
    lv_obj_set_size(info, PAGE_WIDTH, 100);
    panel_theme_style_surface(info, false);
    lv_obj_set_style_pad_all(info, 0, 0);
    lv_obj_clear_flag(info, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    board_info_row(info, 70, "Device ID", device->hardware_id, NULL);
    handles->firmware = board_info_row(info, 40, "Firmware", device->firmware, NULL);
    handles->address = board_info_row(info, 10, "", "", &handles->address_label);
    panel_board_detail_update_identity(handles, device, discovered);
    handles->status = panel_widget_label(body, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_add_flag(handles->status, LV_OBJ_FLAG_HIDDEN);
    handles->update = button(body, 0, 0, PAGE_WIDTH, "Update board", PANEL_COLOR_BACKGROUND,
                             update_board);
    panel_widget_style_primary_button(handles->update);
    lv_obj_add_flag(handles->update, LV_OBJ_FLAG_HIDDEN);
    panel_widget_label(body, "Features on Home",
        panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_t *grid = lv_obj_create(body);
    lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid, PAGE_WIDTH, count ? ((count + 1) / 2) * 58 - 6 : 22);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    const lv_coord_t card_width = (PAGE_WIDTH - 8) / 2;
    for (size_t i = 0; i < count; ++i) {
        lv_obj_t *card = lv_obj_create(grid);
        lv_obj_set_size(card, card_width, 52);
        lv_obj_set_pos(card, (i % 2) * (card_width + 8), (i / 2) * 58);
        panel_theme_style_surface(card, true);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *icon = panel_widget_label(card, panel_widget_feature_symbol(features[i]),
            panel_theme_font_body(), PANEL_COLOR_BRAND);
        lv_obj_align(icon, LV_ALIGN_LEFT_MID, 12, 0);
        lv_obj_t *name = panel_widget_label(card, features[i]->name,
            panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_width(name, card_width - 52);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 40, 0);
    }
    if (!count) {
        lv_obj_t *empty = panel_widget_label(grid, "No controls selected",
            panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_align(empty, LV_ALIGN_LEFT_MID, 2, 0);
    }
    lv_obj_t *choices = lv_obj_create(body);
    lv_obj_remove_style_all(choices);
    lv_obj_set_size(choices, PAGE_WIDTH, 44);
    lv_obj_clear_flag(choices, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    button(choices, 0, 0, remove_controls ? card_width : PAGE_WIDTH,
           "Choose controls", PANEL_COLOR_BRAND, choose);
    if (remove_controls)
        button(choices, card_width + 8, 0, card_width, "Clear Home selection",
               PANEL_COLOR_MUTED, remove_controls);
    handles->remove = button(body, 0, 0, PAGE_WIDTH, "Remove from panel", PANEL_COLOR_ERROR,
                             remove_board);
    return panel_widget_label(body, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
}
