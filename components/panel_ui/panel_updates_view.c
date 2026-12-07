#include "panel_updates_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448, ACTIVITY_SPAN = 38 };

static void move_activity(void *bar, int32_t start)
{
    lv_bar_set_start_value(bar, start, LV_ANIM_OFF);
    lv_bar_set_value(bar, start + ACTIVITY_SPAN, LV_ANIM_OFF);
}

static void show_activity(lv_obj_t *bar, bool visible)
{
    const bool hidden = lv_obj_has_flag(bar, LV_OBJ_FLAG_HIDDEN);
    if (visible != hidden) return;
    if (!visible) {
        lv_anim_del(bar, move_activity);
        lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_obj_clear_flag(bar, LV_OBJ_FLAG_HIDDEN);
    lv_anim_t sweep;
    lv_anim_init(&sweep);
    lv_anim_set_var(&sweep, bar);
    lv_anim_set_exec_cb(&sweep, move_activity);
    lv_anim_set_values(&sweep, 0, 100 - ACTIVITY_SPAN);
    lv_anim_set_time(&sweep, 1150);
    lv_anim_set_path_cb(&sweep, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&sweep, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&sweep);
}

void panel_updates_view_create(const char *installed, lv_event_cb_t back,
                               lv_event_cb_t install,
                               panel_updates_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back, NULL, PANEL_COLOR_INFO,
                        false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "PANEL UPDATES", NULL);
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_pos(card, PAGE_MARGIN, 112);
    lv_obj_set_size(card, PAGE_WIDTH, 54);
    panel_theme_style_surface(card, false);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *title = panel_widget_label(
        card, "Installed firmware", panel_theme_font_body(), PANEL_COLOR_MUTED);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *value = panel_widget_label(
        card, installed, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_width(value, lv_pct(64));
    lv_label_set_long_mode(value, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, 0, 0);

    handles->status = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 180);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->activity = lv_bar_create(screen);
    lv_obj_set_pos(handles->activity, PAGE_MARGIN, 209);
    lv_obj_set_size(handles->activity, PAGE_WIDTH, 5);
    lv_bar_set_mode(handles->activity, LV_BAR_MODE_RANGE);
    lv_obj_set_style_bg_color(handles->activity,
                              panel_theme_color(PANEL_COLOR_SURFACE_RAISED), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(handles->activity, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(handles->activity,
                              panel_theme_color(PANEL_COLOR_BRAND), LV_PART_INDICATOR);
    lv_obj_add_flag(handles->activity, LV_OBJ_FLAG_HIDDEN);
    handles->install = lv_btn_create(screen);
    lv_obj_set_pos(handles->install, PAGE_MARGIN, 232);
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
    const bool checking = result->state == PANEL_UPDATE_CHECKING;
    bool downloading = result->state == PANEL_UPDATE_DOWNLOADING;
    bool installing = downloading || result->state == PANEL_UPDATE_VERIFYING ||
                      result->state == PANEL_UPDATE_RESTARTING;
    if (installing) {
        lv_anim_del(handles->activity, move_activity);
        lv_obj_clear_flag(handles->activity, LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_start_value(handles->activity, 0, LV_ANIM_OFF);
        lv_bar_set_value(handles->activity, result->percent, LV_ANIM_OFF);
    } else {
        show_activity(handles->activity, checking && wifi_online);
    }
    bool offer = result->state == PANEL_UPDATE_NEWER ||
                 result->state == PANEL_UPDATE_INSTALL_FAILED;
    if (wifi_online && offer && result->asset_url[0])
        lv_obj_clear_flag(handles->install, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(handles->install, LV_OBJ_FLAG_HIDDEN);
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
        newer ? PANEL_COLOR_HEALTHY : PANEL_COLOR_MUTED), 0);
    if (downloading)
        lv_label_set_text_fmt(handles->status, "Downloading firmware  %u%%", result->percent);
    else if (newer)
        lv_label_set_text_fmt(handles->status, "%s %s%s",
                              result->preview ? "New test version" : "New version",
                              result->version, result->asset_url[0] ? "" : " (USB update)");
    else
        lv_label_set_text(handles->status,
                          wifi_online || installing ? labels[result->state] : "Connect Wi-Fi to check");
}
