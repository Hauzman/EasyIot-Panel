#include "panel_updates_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *version_row(lv_obj_t *screen, lv_coord_t y, const char *label,
                             const char *version)
{
    lv_obj_t *row = lv_obj_create(screen);
    lv_obj_set_pos(row, PAGE_MARGIN, y);
    lv_obj_set_size(row, PAGE_WIDTH, 67);
    panel_theme_style_surface(row, false);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *title = panel_widget_label(
        row, label, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *value = panel_widget_label(
        row, version, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_align(value, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    return value;
}

void panel_updates_view_create(const char *installed, lv_event_cb_t back,
                               lv_event_cb_t check,
                               panel_updates_view_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back, NULL, PANEL_COLOR_INFO,
                        false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "PANEL UPDATES", "Published on GitHub");
    version_row(screen, 120, "INSTALLED", installed);
    handles->release = version_row(screen, 195, "PUBLISHED RELEASE", "--");

    handles->check = lv_btn_create(screen);
    lv_obj_set_pos(handles->check, PAGE_MARGIN, 284);
    lv_obj_set_size(handles->check, PAGE_WIDTH, 54);
    panel_widget_style_primary_button(handles->check);
    lv_obj_t *label = panel_widget_label(
        handles->check, "CHECK FOR UPDATES", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(label);
    lv_obj_add_event_cb(handles->check, check, LV_EVENT_CLICKED, NULL);

    handles->status = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 353);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
}

void panel_updates_view_render(const panel_updates_view_handles_t *handles,
                               const panel_update_result_t *result,
                               bool wifi_online)
{
    const bool checking = result->state == PANEL_UPDATE_CHECKING;
    if (checking || !wifi_online)
        lv_obj_add_state(handles->check, LV_STATE_DISABLED);
    else
        lv_obj_clear_state(handles->check, LV_STATE_DISABLED);

    if (result->version[0])
        lv_label_set_text_fmt(handles->release, "%s%s", result->version,
                              result->preview ? "  (Preview)" : "");
    else
        lv_label_set_text(handles->release, "--");
    const panel_color_t color = result->state == PANEL_UPDATE_NEWER
                                    ? PANEL_COLOR_HEALTHY : PANEL_COLOR_TEXT;
    lv_obj_set_style_text_color(handles->release, panel_theme_color(color), 0);

    static const char *const labels[] = {
        [PANEL_UPDATE_IDLE] = "Check GitHub for a published firmware build",
        [PANEL_UPDATE_CHECKING] = "Checking GitHub...",
        [PANEL_UPDATE_NEWER] = "Newer build published",
        [PANEL_UPDATE_CURRENT] = "You have the published build",
        [PANEL_UPDATE_AHEAD] = "Installed build is newer",
        [PANEL_UPDATE_NO_RELEASE] = "No published releases",
        [PANEL_UPDATE_INVALID_RELEASE] = "Release version could not be verified",
        [PANEL_UPDATE_CLOCK_UNSET] = "Waiting for network time. Try again shortly.",
        [PANEL_UPDATE_UNAVAILABLE] = "Could not check GitHub. Try again later.",
    };
    lv_label_set_text(handles->status,
                      wifi_online ? labels[result->state] : "Connect Wi-Fi to check");
}
