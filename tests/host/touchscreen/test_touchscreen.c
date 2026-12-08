#include "esp_app_desc.h"
#include "lvgl.h"
#include "panel_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const esp_app_desc_t *esp_app_get_description(void)
{
    static const esp_app_desc_t app = {.version = "0.0.0"};
    return &app;
}

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *colors)
{
    (void)area;
    (void)colors;
    lv_disp_flush_ready(driver);
}

static void require(bool result, const char *description)
{
    if (!result) {
        fprintf(stderr, "Touchscreen check failed: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

static lv_obj_t *find_widget(lv_obj_t *parent, const lv_obj_class_t *type, const char *text)
{
    if (lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN)) return NULL;
    if (lv_obj_check_type(parent, type) && (!text || !strcmp(lv_label_get_text(parent), text)))
        return parent;
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); ++i) {
        lv_obj_t *match = find_widget(lv_obj_get_child(parent, i), type, text);
        if (match) return match;
    }
    return NULL;
}

static lv_obj_t *label(const char *text)
{
    lv_obj_update_layout(lv_scr_act());
    lv_obj_t *widget = find_widget(lv_scr_act(), &lv_label_class, text);
    require(widget != NULL, text);
    return widget;
}

static lv_obj_t *touch_target(const char *text)
{
    lv_area_t area;
    lv_obj_get_coords(label(text), &area);
    lv_point_t center = {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    require(center.x >= 0 && center.x < 480 && center.y >= 0 && center.y < 480, text);
    lv_obj_t *target = lv_indev_search_obj(lv_scr_act(), &center);
    require(target != NULL, text);
    lv_disp_trig_activity(NULL);
    return target;
}

static void open_setting(const char *name)
{
    panel_ui_create_settings(NULL);
    lv_event_send(touch_target(name), LV_EVENT_CLICKED, NULL);
}

static void advance(unsigned milliseconds)
{
    while (milliseconds) {
        unsigned step = milliseconds < 50 ? milliseconds : 50;
        lv_tick_inc(step);
        lv_timer_handler();
        milliseconds -= step;
    }
}

static void check_idle_page(const char *row, const char *page)
{
    open_setting(row);
    advance(4999);
    label(page);
    advance(251);
    label("Desk light");
}

static void check_timezone_edit(void)
{
    open_setting("Time");
    lv_obj_t *picker = find_widget(lv_scr_act(), &lv_dropdown_class, NULL);
    require(picker != NULL, "time zone picker");
    uint16_t saved = lv_dropdown_get_selected(picker);
    lv_dropdown_open(picker);
    advance(6000);
    label("Panel time");
    lv_dropdown_close(picker);
    lv_dropdown_set_selected(picker, saved == 0 ? 1 : 0);
    advance(6000);
    label("Panel time");
    lv_dropdown_set_selected(picker, saved);
    advance(5250);
    label("Desk light");
}

static unsigned deletions;

static void count_deletion(lv_event_t *event)
{
    (void)event;
    ++deletions;
}

int main(void)
{
    lv_init();
    static lv_color_t pixels[480 * 8];
    static lv_disp_draw_buf_t buffer;
    static lv_disp_drv_t driver;
    lv_disp_draw_buf_init(&buffer, pixels, NULL, 480 * 8);
    lv_disp_drv_init(&driver);
    driver.hor_res = driver.ver_res = 480;
    driver.draw_buf = &buffer;
    driver.flush_cb = flush;
    require(lv_disp_drv_register(&driver) != NULL, "register display");

    panel_ui_set_display_settings((panel_display_settings_t){.menu = PANEL_MENU_TIMEOUT_5_SECONDS});
    panel_wifi_event_t wifi = {.state = PANEL_WIFI_ONLINE};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_HOME);
    easyiot_feature_t light = {.id = "actuator_1", .name = "Desk light",
        .kind = EASYIOT_FEATURE_ACTUATOR, .state_kind = EASYIOT_STATE_NUMBER,
        .milestone_binary_control = true};
    panel_ui_refresh_dashboard("board-a", &light, 1);

    check_idle_page("Wi-Fi", "Wi-Fi setup");
    check_idle_page("Time", "Panel time");
    check_idle_page("Display & menus", "RETURN TO HOME AFTER");
    check_timezone_edit();

    lv_obj_t *tile = touch_target("Desk light");
    lv_obj_add_event_cb(tile, count_deletion, LV_EVENT_DELETE, NULL);
    for (unsigned i = 0; i < 100; ++i) {
        light.numeric_state = i % 2 ? 100 : 0;
        panel_ui_refresh_dashboard("board-a", &light, 1);
    }
    require(deletions == 0, "metadata refresh preserves the touch target");
    lv_event_send(tile, LV_EVENT_LONG_PRESSED, NULL);
    advance(30000);
    label("Arrange controls");
    return EXIT_SUCCESS;
}
