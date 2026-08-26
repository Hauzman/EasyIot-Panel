#include "panel_startup_view.h"

#include <stdio.h>

#include "lvgl.h"
#include "onofre_logo.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

static lv_obj_t *s_bar;
static lv_obj_t *s_status;

void panel_startup_view_reset(void)
{
    s_bar = NULL;
    s_status = NULL;
}

void panel_startup_view_create(const char *firmware_version)
{
    panel_startup_view_reset();
    lv_obj_t *screen = lv_scr_act();
    lv_obj_t *brand = lv_img_create(screen);
    lv_img_set_src(brand, &onofre_logo);
    lv_img_set_zoom(brand, 512);
    lv_obj_align(brand, LV_ALIGN_CENTER, 0, -70);
    s_bar = lv_bar_create(screen);
    lv_obj_set_size(s_bar, 280, 10);
    lv_obj_align(s_bar, LV_ALIGN_CENTER, 0, 12);
    lv_bar_set_range(s_bar, 0, 100);
    lv_bar_set_value(s_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_radius(s_bar, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_color(
        s_bar, panel_theme_color(PANEL_COLOR_SURFACE_RAISED), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s_bar, 5, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_bar, panel_theme_color(PANEL_COLOR_BRAND),
                              LV_PART_INDICATOR);
    char version_text[40];
    snprintf(version_text, sizeof(version_text), "FW v%s",
             firmware_version && firmware_version[0] ? firmware_version
                                                      : "unknown");
    lv_obj_t *version = panel_widget_label(
        screen, version_text, &lv_font_montserrat_14, PANEL_COLOR_MUTED);
    lv_obj_align(version, LV_ALIGN_CENTER, 0, 38);
    s_status = panel_widget_label(screen, "Starting", &lv_font_montserrat_14,
                                  PANEL_COLOR_TEXT);
    lv_obj_set_width(s_status, 360);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_status, LV_ALIGN_CENTER, 0, 70);
    lv_obj_t *local = panel_widget_label(
        screen, "LOCAL CONTROL PANEL", &lv_font_montserrat_14,
        PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(local, 2, 0);
    lv_obj_align(local, LV_ALIGN_BOTTOM_MID, 0, -26);
}

void panel_startup_view_apply(panel_startup_stage_t stage)
{
    if (!s_bar || !s_status) return;
    const panel_startup_info_t info = panel_startup_info(stage);
    lv_bar_set_value(s_bar, info.percent, LV_ANIM_OFF);
    lv_label_set_text(s_status, info.status);
    lv_obj_set_style_text_color(
        s_status,
        panel_theme_color(stage == PANEL_STARTUP_COMPLETE ? PANEL_COLOR_HEALTHY
                                                          : PANEL_COLOR_TEXT),
        0);
    lv_refr_now(NULL);
}
