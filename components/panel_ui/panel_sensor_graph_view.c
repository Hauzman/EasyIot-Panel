#include "panel_sensor_graph_view.h"

#include "panel_environment_protocol.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

static void set_temperature(lv_obj_t *label, lv_coord_t tenths)
{
    char text[24];
    if (tenths != LV_CHART_POINT_NONE &&
        panel_environment_format_value(PANEL_ENVIRONMENT_TEMPERATURE,
                                       (float)tenths / 10.0f, text, sizeof(text)))
        lv_label_set_text(label, text);
    else
        lv_label_set_text(label, "--");
}

void panel_sensor_graph_view_create(const char *name, lv_event_cb_t back,
                                    panel_sensor_graph_view_t *view)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back, NULL, PANEL_COLOR_INFO,
                        false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "TEMPERATURE HISTORY", name);

    view->latest = panel_widget_label(
        screen, "", &lv_font_montserrat_28, PANEL_COLOR_TEXT);
    lv_obj_set_pos(view->latest, 16, 123);
    view->caption = panel_widget_label(
        screen, "Latest recorded", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(view->caption, 16, 157);

    view->chart = lv_chart_create(screen);
    lv_obj_set_pos(view->chart, 76, 182);
    lv_obj_set_size(view->chart, 388, 246);
    lv_obj_clear_flag(view->chart, LV_OBJ_FLAG_SCROLLABLE);
    panel_theme_style_surface(view->chart, false);
    lv_obj_set_style_pad_all(view->chart, 8, 0);
    lv_obj_set_style_line_color(view->chart,
                                panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_line_width(view->chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(view->chart, 5, LV_PART_INDICATOR);
    lv_chart_set_point_count(view->chart, PANEL_SENSOR_GRAPH_SAMPLES);
    lv_chart_set_div_line_count(view->chart, 4, 0);
    view->series = lv_chart_add_series(
        view->chart, panel_theme_color(PANEL_COLOR_BRAND), LV_CHART_AXIS_PRIMARY_Y);
    view->maximum = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(view->maximum, 12, 187);
    view->minimum = panel_widget_label(
        screen, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(view->minimum, 12, 402);

    panel_widget_footer_hint(screen, "Up to 32 readings  |  Resets on restart");
}

void panel_sensor_graph_view_render(const panel_sensor_graph_view_t *view,
                                    const lv_coord_t *samples, size_t count)
{
    lv_coord_t latest = LV_CHART_POINT_NONE;
    lv_coord_t minimum = LV_CHART_POINT_NONE;
    lv_coord_t maximum = LV_COORD_MIN;
    lv_coord_t *points = lv_chart_get_y_array(view->chart, view->series);
    const size_t leading = PANEL_SENSOR_GRAPH_SAMPLES - count;
    for (size_t i = 0; i < PANEL_SENSOR_GRAPH_SAMPLES; ++i) {
        const lv_coord_t value = i < leading ? LV_CHART_POINT_NONE
                                            : samples[i - leading];
        points[i] = value;
        if (value == LV_CHART_POINT_NONE) continue;
        if (value < minimum) minimum = value;
        if (value > maximum) maximum = value;
        latest = value;
    }

    lv_label_set_text(view->caption, count && samples[count - 1] == LV_CHART_POINT_NONE
                      ? "Signal lost · Latest recorded" : "Latest recorded");
    if (latest == LV_CHART_POINT_NONE) {
        lv_label_set_text(view->latest, "Waiting for readings");
        lv_label_set_text(view->minimum, "--");
        lv_label_set_text(view->maximum, "--");
    } else {
        minimum = LV_MAX(minimum - 5, -400);
        maximum = LV_MIN(maximum + 5, 1250);
        lv_chart_set_range(view->chart, LV_CHART_AXIS_PRIMARY_Y, minimum, maximum);
        set_temperature(view->latest, latest);
        set_temperature(view->minimum, minimum);
        set_temperature(view->maximum, maximum);
    }
    lv_chart_refresh(view->chart);
}
