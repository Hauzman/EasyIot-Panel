#include "panel_updates_view.h"

#include <string.h>

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *version_row(lv_obj_t *screen, lv_coord_t y, const char *name,
                             const char *version, panel_color_t color,
                             lv_obj_t **name_handle, lv_obj_t **version_handle)
{
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_pos(card, PAGE_MARGIN, y);
    lv_obj_set_size(card, PAGE_WIDTH, 52);
    panel_theme_style_surface(card, false);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *title = panel_widget_label(
        card, name, panel_theme_font_body(), PANEL_COLOR_MUTED);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *value = panel_widget_label(
        card, version, panel_theme_font_body(), color);
    lv_obj_set_width(value, 224);
    lv_label_set_long_mode(value, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, 0, 0);

    if (name_handle) *name_handle = title;
    if (version_handle) *version_handle = value;
    return card;
}

void panel_updates_view_create(const char *installed, lv_event_cb_t back,
                               lv_event_cb_t install,
                               panel_updates_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back, NULL, PANEL_COLOR_INFO,
                        false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "Panel updates", NULL);
    version_row(screen, 108, "Installed firmware", installed, PANEL_COLOR_TEXT, NULL, NULL);
    handles->target_row = version_row(screen, 164, "Available firmware", "", PANEL_COLOR_BRAND,
                                      &handles->target_label, &handles->target_version);
    lv_obj_add_flag(handles->target_row, LV_OBJ_FLAG_HIDDEN);

    handles->status = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 237);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->activity = lv_bar_create(screen);
    lv_obj_set_pos(handles->activity, PAGE_MARGIN, 268);
    lv_obj_set_size(handles->activity, PAGE_WIDTH, 8);
    lv_obj_set_style_bg_color(handles->activity,
                              panel_theme_color(PANEL_COLOR_SURFACE_RAISED), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(handles->activity, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(handles->activity,
                              panel_theme_color(PANEL_COLOR_BRAND), LV_PART_INDICATOR);
    lv_obj_add_flag(handles->activity, LV_OBJ_FLAG_HIDDEN);
    handles->install = lv_btn_create(screen);
    lv_obj_set_pos(handles->install, PAGE_MARGIN, 293);
    lv_obj_set_size(handles->install, PAGE_WIDTH, 48);
    panel_widget_style_primary_button(handles->install);
    lv_obj_center(panel_widget_label(handles->install, LV_SYMBOL_DOWNLOAD "  Update",
                                     panel_theme_font_body(), PANEL_COLOR_BACKGROUND));
    lv_obj_add_event_cb(handles->install, install, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(handles->install, LV_OBJ_FLAG_HIDDEN);
}

void panel_updates_view_render(const panel_updates_view_handles_t *handles,
                               const panel_update_result_t *result,
                               bool wifi_online)
{
    bool downloading = result->state == PANEL_UPDATE_DOWNLOADING;
    bool installing = downloading || result->state == PANEL_UPDATE_VERIFYING ||
                      result->state == PANEL_UPDATE_RESTARTING;
    if (installing) {
        lv_obj_clear_flag(handles->activity, LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_value(handles->activity, result->percent, LV_ANIM_OFF);
    } else {
        lv_obj_add_flag(handles->activity, LV_OBJ_FLAG_HIDDEN);
    }
    bool offer = result->state == PANEL_UPDATE_NEWER ||
                 result->state == PANEL_UPDATE_INSTALL_FAILED;
    const bool target_known = result->version[0] && (installing || (wifi_online && offer));
    if (target_known) {
        const char *name = result->preview ? "Test firmware" : "Available firmware";
        if (strcmp(lv_label_get_text(handles->target_label), name))
            lv_label_set_text(handles->target_label, name);
        if (strcmp(lv_label_get_text(handles->target_version), result->version))
            lv_label_set_text(handles->target_version, result->version);
        lv_obj_clear_flag(handles->target_row, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(handles->target_row, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_y(handles->status, target_known ? 237 : 178);
    if (wifi_online && offer && result->asset_url[0]) {
        lv_obj_set_y(handles->install, result->state == PANEL_UPDATE_INSTALL_FAILED ? 278 : 236);
        lv_obj_clear_flag(handles->install, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(handles->install, LV_OBJ_FLAG_HIDDEN);
    }
    static const char *const labels[] = {
        [PANEL_UPDATE_IDLE] = "",
        [PANEL_UPDATE_CHECKING] = "Checking for updates...",
        [PANEL_UPDATE_CURRENT] = "",
        [PANEL_UPDATE_AHEAD] = "",
        [PANEL_UPDATE_NO_RELEASE] = "",
        [PANEL_UPDATE_INVALID_RELEASE] = "Release version could not be verified",
        [PANEL_UPDATE_CLOCK_UNSET] = "Waiting for network time",
        [PANEL_UPDATE_UNAVAILABLE] = "Could not check for updates. Will retry.",
        [PANEL_UPDATE_VERIFYING] = "Verifying firmware...",
        [PANEL_UPDATE_RESTARTING] = "Restarting panel...",
        [PANEL_UPDATE_INSTALL_FAILED] = "Update failed. You can try again.",
    };
    const bool newer = wifi_online && result->state == PANEL_UPDATE_NEWER;
    lv_obj_set_style_text_color(handles->status, panel_theme_color(
        newer ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED), 0);
    if (downloading)
        lv_label_set_text_fmt(handles->status, "Downloading firmware  %u%%", result->percent);
    else if (newer)
        lv_label_set_text(handles->status, result->asset_url[0] ? "" : "USB update required");
    else
        lv_label_set_text(handles->status,
                          wifi_online || installing ? labels[result->state] : "Connect Wi-Fi to check");
}
