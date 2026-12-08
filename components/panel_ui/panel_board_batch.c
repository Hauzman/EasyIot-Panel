#include "panel_board_batch.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static panel_batch_row_t rows[PANEL_DEVICE_CREDENTIAL_MAX];
static size_t count;
static bool running, submitted;
static uint32_t check_started;
static const panel_ui_actions_t *actions;
static panel_board_lookup_t lookup;
static void (*start_check)(void);
static lv_timer_t *timer;
static lv_obj_t *page, *list, *apply, *apply_label, *recheck;
static lv_obj_t *labels[PANEL_DEVICE_CREDENTIAL_MAX];

bool panel_board_batch_active(void)
{
    return running;
}

static const char *row_status(const panel_batch_row_t *row)
{
    switch (row->step) {
    case PANEL_BATCH_QUEUED: return "Queued";
    case PANEL_BATCH_VERIFYING: return "Checking installed firmware";
    case PANEL_BATCH_UPDATED: return "Firmware updated";
    case PANEL_BATCH_FAILED: return "Request failed";
    case PANEL_BATCH_UNCONFIRMED: return "Update not confirmed";
    case PANEL_BATCH_SKIPPED: return "Skipped";
    case PANEL_BATCH_REVIEW: break;
    }
    switch (row->check) {
    case PANEL_BOARD_CHECK_CURRENT: return "Up to date";
    case PANEL_BOARD_CHECK_OFFLINE: return "Offline";
    case PANEL_BOARD_CHECK_DISCOVERING: return "Searching...";
    case PANEL_BOARD_CHECK_PENDING: return "Checking...";
    case PANEL_BOARD_CHECK_UNSUPPORTED: return "Unsupported";
    case PANEL_BOARD_CHECK_UNAVAILABLE: return "Check unavailable";
    case PANEL_BOARD_CHECK_AVAILABLE: return "Update available";
    }
    return "";
}

static void set_label(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}

static bool checking(panel_board_check_t state)
{
    return state == PANEL_BOARD_CHECK_DISCOVERING || state == PANEL_BOARD_CHECK_PENDING;
}

bool panel_board_batch_check_pending(void)
{
    if (!page || submitted) return false;
    for (size_t i = 0; i < count; ++i)
        if (checking(rows[i].check)) return true;
    return false;
}

static void render(void)
{
    if (!page) return;
    unsigned eligible = 0;
    const bool pending = panel_board_batch_check_pending();
    for (size_t i = 0; i < count; ++i) {
        const panel_batch_row_t *row = &rows[i];
        const char *fw = row->offer.firmware.installed;
        char text[120];
        if (row->offer.target[0])
            snprintf(text, sizeof(text), "%s to %s   %s", fw, row->offer.target, row_status(row));
        else if (row->check == PANEL_BOARD_CHECK_OFFLINE && fw[0])
            snprintf(text, sizeof(text), "Last known %s   Offline", fw);
        else
            snprintf(text, sizeof(text), "%s%s%s", fw, fw[0] ? "   " : "", row_status(row));
        set_label(labels[i], text);
        eligible += row->check == PANEL_BOARD_CHECK_AVAILABLE;
    }
    char caption[64];
    if (running) snprintf(caption, sizeof(caption), "Updating boards...");
    else if (submitted) snprintf(caption, sizeof(caption), "Check again");
    else if (pending) snprintf(caption, sizeof(caption), "Checking boards...");
    else if (eligible) snprintf(caption, sizeof(caption), "Update all (%u)", eligible);
    else snprintf(caption, sizeof(caption), "No boards to update");
    set_label(apply_label, caption);
    bool busy = actions->board_update_status(NULL) == PANEL_UI_BOARD_UPDATE_BUSY;
    if (running || (!submitted && (!eligible || pending || busy)))
        lv_obj_add_state(apply, LV_STATE_DISABLED);
    else lv_obj_clear_state(apply, LV_STATE_DISABLED);
    if (running) lv_obj_add_state(recheck, LV_STATE_DISABLED);
    else lv_obj_clear_state(recheck, LV_STATE_DISABLED);
}

static void poll(lv_timer_t *unused)
{
    (void)unused;
    if (running)
        running = panel_batch_advance(rows, count, lookup, actions->board_update_status,
                                      actions->board_update_requested);
    if (!submitted) {
        for (size_t i = 0; i < count; ++i) {
            panel_batch_row_t *row = &rows[i];
            if (!checking(row->check)) continue;
            panel_board_check_offer_t now = {0};
            row->check = lookup(row->id, &now, !row->checked);
            row->checked = row->checked || row->check != PANEL_BOARD_CHECK_DISCOVERING;
            if (now.firmware.installed[0]) row->offer = now;
            if (checking(row->check) && lv_tick_elaps(check_started) >= 120000)
                row->check = PANEL_BOARD_CHECK_UNAVAILABLE;
        }
    } else if (!running && page) {
        for (size_t i = 0; i < count; ++i)
            if (rows[i].step == PANEL_BATCH_UNCONFIRMED &&
                actions->board_update_status(rows[i].id) == PANEL_UI_BOARD_UPDATE_UPDATED)
                rows[i].step = PANEL_BATCH_UPDATED;
    }
    render();
    if (!page && !running && timer) lv_timer_pause(timer);
}

static void draw_rows(void)
{
    lv_obj_clean(list);
    if (!count) panel_widget_label(list, "No saved boards", panel_theme_font_body(), PANEL_COLOR_MUTED);
    for (size_t i = 0; i < count; ++i) {
        lv_obj_t *name = panel_widget_label(list, rows[i].name, panel_theme_font_body(), PANEL_COLOR_TEXT);
        lv_obj_set_width(name, lv_pct(100));
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        labels[i] = panel_widget_label(list, "", panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_set_width(labels[i], lv_pct(100));
        lv_obj_set_style_pad_bottom(labels[i], 9, 0);
    }
}

static void check_all(lv_event_t *event)
{
    (void)event;
    if (running) return;
    panel_saved_device_view_t *saved = calloc(PANEL_DEVICE_CREDENTIAL_MAX, sizeof(*saved));
    submitted = false;
    count = 0;
    memset(rows, 0, sizeof(rows));
    if (!saved) {
        lv_obj_clean(list);
        panel_widget_label(list, "Could not load saved boards", panel_theme_font_body(), PANEL_COLOR_WARNING);
        render();
        return;
    }
    count = actions->saved_devices_requested(saved, PANEL_DEVICE_CREDENTIAL_MAX, actions->context);
    if (count > PANEL_DEVICE_CREDENTIAL_MAX) count = PANEL_DEVICE_CREDENTIAL_MAX;
    for (size_t i = 0; i < count; ++i) {
        strlcpy(rows[i].id, saved[i].hardware_id, sizeof(rows[i].id));
        strlcpy(rows[i].name, saved[i].display_name[0] ? saved[i].display_name : saved[i].hardware_id,
                sizeof(rows[i].name));
        strlcpy(rows[i].offer.firmware.installed, saved[i].firmware, sizeof(rows[i].offer.firmware.installed));
        rows[i].check = PANEL_BOARD_CHECK_PENDING;
    }
    free(saved);
    start_check();
    check_started = lv_tick_get();
    draw_rows();
    poll(NULL);
}

static void confirm_all(lv_event_t *event)
{
    if (running) return;
    if (submitted) { check_all(event); return; }
    if (actions->board_update_status(NULL) == PANEL_UI_BOARD_UPDATE_BUSY) return;
    for (size_t i = 0; i < count; ++i)
        if (checking(rows[i].check)) return;
    for (size_t i = 0; i < count; ++i) {
        if (rows[i].check != PANEL_BOARD_CHECK_AVAILABLE) continue;
        rows[i].step = PANEL_BATCH_QUEUED;
        running = true;
    }
    if (running) {
        submitted = true;
        poll(NULL);
    }
}

static void closed(lv_event_t *event)
{
    (void)event;
    page = NULL;
    if (!running && timer) lv_timer_pause(timer);
}

static lv_obj_t *button_at(int x, int y, int w, const char *text, lv_event_cb_t cb, bool primary)
{
    lv_obj_t *button = lv_btn_create(page);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, w, 44);
    if (primary) panel_widget_style_primary_button(button);
    else panel_theme_style_surface(button, true);
    lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = panel_widget_label(button, text, panel_theme_font_caption(),
        primary ? PANEL_COLOR_BACKGROUND : PANEL_COLOR_TEXT);
    lv_obj_center(label);
    return button;
}

void panel_board_batch_open(const panel_ui_actions_t *bindings, panel_board_lookup_t check_board,
                            void (*begin_check)(void), lv_event_cb_t back)
{
    actions = bindings;
    start_check = begin_check;
    lookup = check_board;
    page = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, 480, 480);
    panel_theme_apply_screen(page);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(page, closed, LV_EVENT_DELETE, NULL);
    button_at(16, 8, 48, LV_SYMBOL_LEFT, back, false);
    lv_obj_t *title = panel_widget_label(page, "Board updates", panel_theme_font_title(), PANEL_COLOR_BRAND);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);
    recheck = button_at(408, 8, 56, LV_SYMBOL_REFRESH, check_all, false);
    list = lv_obj_create(page);
    lv_obj_set_pos(list, 16, 66);
    lv_obj_set_size(list, 448, 320);
    panel_theme_style_surface(list, false);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_t *hint = panel_widget_label(page, "Updated boards restart one at a time.",
                                        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -67);
    apply = button_at(16, 422, 448, "", confirm_all, true);
    apply_label = lv_obj_get_child(apply, 0);
    if (!timer) timer = lv_timer_create(poll, 1000, NULL);
    if (!timer || !actions->check_board_release || !actions->refresh_board_releases ||
        !actions->saved_devices_requested || !actions->board_update_status || !actions->board_update_requested) {
        lv_obj_add_state(recheck, LV_STATE_DISABLED);
        lv_obj_add_state(apply, LV_STATE_DISABLED);
        set_label(apply_label, "Board checks unavailable");
        return;
    }
    lv_timer_resume(timer);
    if (submitted) { draw_rows(); poll(NULL); }
    else check_all(NULL);
}
