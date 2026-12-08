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
    if (!widget) {
        for (uint32_t i = 0; i < lv_obj_get_child_cnt(lv_scr_act()); ++i) {
            lv_obj_t *child = lv_obj_get_child(lv_scr_act(), i);
            if (lv_obj_check_type(child, &lv_label_class))
                fprintf(stderr, "  Visible screen label: %s\n", lv_label_get_text(child));
        }
    }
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

static unsigned scan_requests;
static uint64_t forgotten_network;

static void scan_wifi(void *context)
{
    (void)context;
    ++scan_requests;
}

static void forget_wifi(uint64_t network, void *context)
{
    (void)context;
    require(forgotten_network == 0, "only one confirmed Forget request");
    forgotten_network = network;
}

static void tap(const char *text)
{
    lv_event_send(touch_target(text), LV_EVENT_CLICKED, NULL);
}

static void check_wifi_navigation(void)
{
    panel_ui_actions_t actions = {.scan_requested = scan_wifi, .forget_requested = forget_wifi};
    panel_ui_set_actions(&actions);
    open_setting("Wi-Fi");
    tap(LV_SYMBOL_WIFI "  Scan networks");
    panel_wifi_event_t scan = {.state = PANEL_WIFI_ONLINE, .network_id = 1, .scan_complete = true,
        .access_point_count = 2, .access_points = {{.ssid = "First"}, {.ssid = "Second"}}};
    panel_ui_apply_wifi_event(&scan, PANEL_WIFI_VIEW_KEEP);
    lv_obj_t *picker = find_widget(lv_scr_act(), &lv_dropdown_class, NULL);
    require(picker && lv_dropdown_get_option_cnt(picker) == 2, "two scanned networks");
    lv_dropdown_set_selected(picker, 1);
    tap("Use selected network");
    label("Connect to Wi-Fi");
    tap(LV_SYMBOL_LEFT);
    label("Available networks");
    picker = find_widget(lv_scr_act(), &lv_dropdown_class, NULL);
    require(picker && lv_dropdown_get_selected(picker) == 1 && scan_requests == 1,
            "Back restores the selected network without scanning again");
    tap(LV_SYMBOL_LEFT);
    tap(LV_SYMBOL_EDIT "  Enter manually");
    tap(LV_SYMBOL_LEFT);
    label("Wi-Fi setup");
    tap(LV_SYMBOL_LEFT);
    label("Display & menus");

    open_setting("Wi-Fi");
    tap(LV_SYMBOL_TRASH "  Forget this network");
    tap("CANCEL");
    tap(LV_SYMBOL_TRASH "  Forget this network");
    panel_wifi_event_t wifi = {.state = PANEL_WIFI_ONLINE, .network_id = 2};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    require(!find_widget(lv_scr_act(), &lv_label_class, "FORGET") && !forgotten_network,
            "a confirmation expires when the connected network changes");
    tap(LV_SYMBOL_TRASH "  Forget this network");
    tap("FORGET");
    require(forgotten_network == 2, "only the newly confirmed network can be forgotten");
    tap(LV_SYMBOL_TRASH "  Forget this network");
    wifi = (panel_wifi_event_t){.state = PANEL_WIFI_RECONNECTING};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    require(!find_widget(lv_scr_act(), &lv_label_class, "FORGET"), "link loss closes confirmation");
    wifi = (panel_wifi_event_t){.state = PANEL_WIFI_ONLINE, .network_id = 1};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_HOME);
}

static unsigned panel_installs;
static bool install_simulated_release(const panel_update_result_t *release)
{
    require(!strcmp(release->version, "1.2.4") && !strcmp(release->asset_url, "fixture-b"),
            "installation uses the exact confirmed release");
    ++panel_installs;
    return true;
}

static void check_panel_updates(void)
{
    panel_ui_actions_t actions = {.install_release = install_simulated_release};
    panel_ui_set_actions(&actions);
    open_setting("Updates");
    panel_update_result_t release = {.state = PANEL_UPDATE_NEWER, .version = "1.2.3",
                                    .asset_url = "fixture-a"};
    panel_ui_apply_update_result(&release);
    label("Available firmware");
    label("1.2.3");
    tap(LV_SYMBOL_DOWNLOAD "  Update");
    label("Update panel?");
    panel_ui_apply_update_result(&release);
    label("UPDATE");
    strcpy(release.asset_url, "fixture-b");
    panel_ui_apply_update_result(&release);
    require(!find_widget(lv_scr_act(), &lv_label_class, "UPDATE"), "changed asset closes confirmation");
    tap(LV_SYMBOL_DOWNLOAD "  Update");
    strcpy(release.version, "1.2.4");
    release.preview = true;
    panel_ui_apply_update_result(&release);
    require(!find_widget(lv_scr_act(), &lv_label_class, "UPDATE"), "changed version closes confirmation");
    label("Test firmware");
    tap(LV_SYMBOL_DOWNLOAD "  Update");
    panel_wifi_event_t wifi = {.state = PANEL_WIFI_RECONNECTING};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    require(!find_widget(lv_scr_act(), &lv_label_class, "UPDATE") &&
            !find_widget(lv_scr_act(), &lv_label_class, LV_SYMBOL_DOWNLOAD "  Update") &&
            !panel_installs, "link loss cancels the offer without starting an install");
    label("Connect Wi-Fi to check");
    wifi = (panel_wifi_event_t){.state = PANEL_WIFI_ONLINE, .network_id = 1};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    tap(LV_SYMBOL_DOWNLOAD "  Update");
    tap("UPDATE");
    require(panel_installs == 1, "one confirmation starts one install");
    release.state = PANEL_UPDATE_DOWNLOADING;
    release.percent = 67;
    panel_ui_apply_update_result(&release);
    advance(6250);
    label("Downloading firmware  67%");
    label("1.2.4");
    lv_obj_t *bar = find_widget(lv_scr_act(), &lv_bar_class, NULL);
    require(bar && lv_bar_get_value(bar) == 67, "progress bar matches the download");
    release.state = PANEL_UPDATE_VERIFYING;
    panel_ui_apply_update_result(&release);
    label("Verifying firmware...");
    release.state = PANEL_UPDATE_INSTALL_FAILED;
    panel_ui_apply_update_result(&release);
    label("Update failed. You can try again.");
    label("1.2.4");
    release.state = PANEL_UPDATE_CURRENT;
    panel_ui_apply_update_result(&release);
    require(!find_widget(lv_scr_act(), &lv_label_class, "1.2.4") &&
            !find_widget(lv_scr_act(), &lv_label_class, LV_SYMBOL_DOWNLOAD "  Update"),
            "up-to-date firmware shows only the installed version");
    tap(LV_SYMBOL_LEFT);
    label("Display & menus");
}

static bool board_summary(const char *id, panel_ui_device_summary_t *summary, void *context)
{
    (void)context;
    summary->saved = !strcmp(id, "board-a");
    return summary->saved;
}

static void check_board_details(const easyiot_feature_t *light)
{
    panel_ui_actions_t actions = {.device_summary_requested = board_summary};
    panel_ui_set_actions(&actions);
    easyiot_feature_t controls[PANEL_UI_DASHBOARD_CONTROL_MAX];
    for (size_t i = 0; i < PANEL_UI_DASHBOARD_CONTROL_MAX; ++i) {
        controls[i] = *light;
        snprintf(controls[i].id, sizeof(controls[i].id), "actuator_%u", (unsigned)i + 1);
    }
    panel_ui_refresh_dashboard("board-a", controls, PANEL_UI_DASHBOARD_CONTROL_MAX);
    easyiot_discovery_event_t scan = {.state = EASYIOT_DISCOVERY_RESULTS, .network_id = 1};
    easyiot_discovered_device_t original = {.hardware_id = "board-a", .instance = "Desk board",
        .ipv4 = "192.0.2.10", .port = 80, .firmware = "1.0"};
    scan.list.devices[0] = original;
    scan.list.count = 1;
    panel_ui_apply_discovery_event(&scan);
    open_setting("Boards");
    lv_event_send(touch_target("Desk board"), LV_EVENT_CLICKED, NULL);
    lv_area_t bounds;
    lv_obj_get_coords(label("192.0.2.10"), &bounds);
    require(bounds.y1 >= 52 && bounds.y2 < 240, "address visible with nine controls");
    lv_obj_get_coords(label("1.0"), &bounds);
    require(bounds.y1 >= 52 && bounds.y2 < 240, "firmware visible with nine controls");

    // A name alone cannot identify a board. Preserve the open page and its controls.
    lv_obj_t *choose = label("Choose controls");
    lv_obj_scroll_to_view_recursive(label("Remove from panel"), LV_ANIM_OFF);
    lv_event_send(touch_target("Remove from panel"), LV_EVENT_CLICKED, NULL);
    label("Remove saved board?");
    scan.list.devices[0] = (easyiot_discovered_device_t){
        .hardware_id = "board-b", .instance = "Desk board", .ipv4 = "192.0.2.11", .port = 80};
    scan.list.devices[1] = original;
    scan.list.count = 2;
    strcpy(scan.list.devices[1].instance, "Workshop board");
    strcpy(scan.list.devices[1].ipv4, "192.0.2.12");
    strcpy(scan.list.devices[1].firmware, "1.1");
    scan.list.devices[1].port = 8080;
    panel_ui_apply_discovery_event(&scan);
    advance(6000);
    label("Remove saved board?");
    lv_event_send(touch_target("CANCEL"), LV_EVENT_CLICKED, NULL);
    label("Workshop board");
    label("192.0.2.12:8080");
    label("1.1");
    require(label("Choose controls") == choose, "board controls survive discovery refresh");

    scan.list.count = 1;
    panel_ui_apply_discovery_event(&scan);
    label("Last address");
    label("192.0.2.12:8080");
    label("1.1 (last known)");
    scan.list.count = 2;
    panel_ui_apply_discovery_event(&scan);
    label("IP address");

    lv_event_send(touch_target(LV_SYMBOL_LEFT), LV_EVENT_CLICKED, NULL);
    label("Workshop board");
    lv_event_send(touch_target(LV_SYMBOL_PLUS "  Add board"), LV_EVENT_CLICKED, NULL);
    label("Desk board");  // The other device has the same original display name.
    panel_wifi_event_t wifi = {.state = PANEL_WIFI_SCANNING};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    label("ONLINE");
    label("Desk board");
    wifi.state = PANEL_WIFI_RECONNECTING;
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    panel_ui_apply_discovery_event(&scan);
    label("Wi-Fi offline");
    lv_obj_t *rescan = lv_obj_get_parent(label(LV_SYMBOL_REFRESH "  Rescan"));
    require(lv_obj_has_state(rescan, LV_STATE_DISABLED), "offline Rescan disabled");
    require(!find_widget(lv_scr_act(), &lv_label_class, "Desk board"), "clear old network rows");

    wifi.state = PANEL_WIFI_ONLINE;
    wifi.network_id = 2;
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    label("0 new boards found");
    require(!lv_obj_has_state(rescan, LV_STATE_DISABLED), "online Rescan available");
    panel_ui_apply_discovery_event(&scan);
    label("0 new boards found");  // Delayed result from the previous network.
    scan.network_id = wifi.network_id;
    panel_ui_apply_discovery_event(&scan);
    label("1 new board found");
    wifi.network_id = 3;
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_KEEP);
    label("0 new boards found");
    lv_event_send(touch_target(LV_SYMBOL_LEFT), LV_EVENT_CLICKED, NULL);
    label("Display & menus");
    advance(5250);
    label("Desk light");
}

static easyiot_feature_t saved_choices[PANEL_UI_DASHBOARD_CONTROL_MAX];
static size_t saved_count;
static unsigned save_requests;

static panel_ui_dashboard_save_request_t capture_save(const char *id,
    const easyiot_feature_t *features, size_t count, void *context)
{
    (void)context;
    require(!strcmp(id, "board-a") && count <= PANEL_UI_DASHBOARD_CONTROL_MAX, "save board identity and capacity");
    memcpy(saved_choices, features, count * sizeof(*features));
    saved_count = count;
    ++save_requests;
    return PANEL_UI_DASHBOARD_SAVE_QUEUED;
}

static void select_group(lv_obj_t *picker, uint16_t group)
{
    lv_dropdown_set_selected(picker, group);
    lv_event_send(picker, LV_EVENT_VALUE_CHANGED, NULL);
}

static void check_large_board(const easyiot_feature_t *light)
{
    panel_ui_actions_t actions = {.device_summary_requested = board_summary,
        .dashboard_selection_saved = capture_save};
    panel_ui_set_actions(&actions);
    require(panel_ui_uses_network(3) && !panel_ui_uses_network(2), "active network identity");
    easyiot_discovery_event_t scan = {.state = EASYIOT_DISCOVERY_RESULTS, .network_id = 3};
    scan.list.devices[0] = (easyiot_discovered_device_t){.hardware_id = "board-a",
        .instance = "Catalogue", .ipv4 = "192.0.2.12", .port = 80};
    scan.list.count = 1;
    panel_ui_apply_discovery_event(&scan);
    open_setting("Boards");
    lv_event_send(touch_target("Catalogue"), LV_EVENT_CLICKED, NULL);
    lv_obj_scroll_to_view_recursive(label("Choose controls"), LV_ANIM_OFF);
    lv_event_send(touch_target("Choose controls"), LV_EVENT_CLICKED, NULL);
    static easyiot_feature_t catalog[EASYIOT_FEATURE_MAX];
    for (size_t i = 0; i < EASYIOT_FEATURE_MAX; ++i) {
        catalog[i] = *light;
        snprintf(catalog[i].id, sizeof(catalog[i].id), "item_%02u", (unsigned)i + 1);
        snprintf(catalog[i].name, sizeof(catalog[i].name), "Control %02u", (unsigned)i + 1);
    }
    panel_ui_show_device_features("board-a", "Catalogue", catalog, EASYIOT_FEATURE_MAX, true, 9);
    lv_obj_t *picker = find_widget(lv_scr_act(), &lv_dropdown_class, NULL);
    require(picker && lv_dropdown_get_option_cnt(picker) == 8, "eight control groups");
    lv_dropdown_open(picker);
    advance(6000);
    label("Choose controls for Home");
    lv_dropdown_close(picker);
    select_group(picker, 7);
    lv_obj_t *last = find_widget(lv_scr_act(), &lv_checkbox_class, NULL);
    require(last && strstr(lv_checkbox_get_text(last), "Control 64") &&
            lv_obj_get_child_cnt(lv_obj_get_parent(last)) == 1, "last control independently reachable");
    lv_obj_add_state(last, LV_STATE_CHECKED);
    lv_event_send(last, LV_EVENT_VALUE_CHANGED, NULL);
    label("1 selected  |  8 Home slots free");
    select_group(picker, 0);
    advance(6000);
    label("1 selected  |  8 Home slots free");
    lv_event_send(touch_target("Clear all"), LV_EVENT_CLICKED, NULL);
    label("0 selected  |  9 Home slots free");
    select_group(picker, 7);
    last = find_widget(lv_scr_act(), &lv_checkbox_class, NULL);
    require(last && !lv_obj_has_state(last, LV_STATE_CHECKED), "clear reaches hidden groups");
    lv_obj_add_state(last, LV_STATE_CHECKED);
    lv_event_send(last, LV_EVENT_VALUE_CHANGED, NULL);
    select_group(picker, 0);
    lv_event_send(touch_target("Fill available slots"), LV_EVENT_CLICKED, NULL);
    lv_obj_t *first = find_widget(lv_scr_act(), &lv_checkbox_class, NULL);
    require(first && lv_obj_get_child_cnt(lv_obj_get_parent(first)) == 9, "nine visible choices");
    lv_obj_t *ninth = lv_obj_get_child(lv_obj_get_parent(first), 8);
    lv_obj_add_state(ninth, LV_STATE_CHECKED);
    lv_event_send(ninth, LV_EVENT_VALUE_CHANGED, NULL);
    require(!lv_obj_has_state(ninth, LV_STATE_CHECKED), "full Home rejects extra selection");
    select_group(picker, 7);
    last = find_widget(lv_scr_act(), &lv_checkbox_class, NULL);
    require(last && lv_obj_has_state(last, LV_STATE_CHECKED), "fill retains last group selection");
    lv_obj_t *save = touch_target("Save controls");
    lv_event_send(save, LV_EVENT_CLICKED, NULL);
    lv_event_send(save, LV_EVENT_CLICKED, NULL);
    require(save_requests == 1 && saved_count == 9 && !strcmp(saved_choices[8].id, "item_64"),
            "save includes the last feature exactly once");
    panel_ui_apply_dashboard_save_result("board-b", NULL, 0, true, NULL);
    label("Saving dashboard...");
    panel_ui_apply_dashboard_save_result("board-a", saved_choices, saved_count, true, NULL);
    label("Catalogue");
    open_setting("Time");
    panel_ui_apply_dashboard_save_result("board-b", NULL, 0, true, NULL);
    label("Panel time");
    panel_ui_apply_dashboard_save_result("board-b", NULL, 0, false, "Save failed");
    label("Panel time");
    advance(5250);
}

static unsigned diagnostics_requests;

static void request_sample(void *context)
{
    (void)context;
    ++diagnostics_requests;
}

static void check_diagnostics_refresh(void)
{
    panel_ui_actions_t actions = {.diagnostics_requested = request_sample};
    panel_ui_set_actions(&actions);
    open_setting("Diagnostics");
    require(diagnostics_requests == 1, "opening Diagnostics requests a sample");
    label("Reading panel status...");
    require(!find_widget(lv_scr_act(), &lv_label_class, "SAFE"), "wait for first sample");
    panel_ui_diagnostics_t sample = {.firmware_version = "0.3.5",
        .wifi_state = PANEL_WIFI_ONLINE, .active_sessions = 2, .saved_devices = 2,
        .environment_link_state = PANEL_ENVIRONMENT_LINK_LIVE, .environment_fresh_kind_count = 4};
    panel_ui_apply_diagnostics(&sample);
    label("SAFE");
    lv_obj_t *sensors = label("Local sensors: 4 of 4 readings fresh");
    lv_obj_t *boards = label("2/8 active | 2 saved");
    advance(3050);
    require(diagnostics_requests == 2, "refresh an open diagnostics screen");
    sample.active_sessions = 1;
    sample.environment_link_state = PANEL_ENVIRONMENT_LINK_STALE;
    panel_ui_apply_diagnostics(&sample);
    require(label("1/8 active | 2 saved") == boards &&
            label("Local sensor readings are stale") == sensors, "diagnostic labels update in place");
    advance(2250);
    label("Desk light");
    panel_ui_apply_diagnostics(&sample);
    require(!find_widget(lv_scr_act(), &lv_label_class, "SAFE"), "ignore late diagnostics on Home");
    advance(4000);
    require(diagnostics_requests == 2, "polling stops on leaving Diagnostics");
}

static unsigned deletions;

static void count_deletion(lv_event_t *event)
{
    (void)event;
    ++deletions;
}

static lv_point_t finger_point;
static lv_indev_state_t finger_state;
static unsigned order_requests;

static void read_finger(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    (void)driver;
    data->point = finger_point;
    data->state = finger_state;
}

static void finger(int x, int y, bool down)
{
    finger_point = (lv_point_t){x, y};
    finger_state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    advance(60);
}

static panel_ui_dashboard_save_request_t capture_order(const panel_dashboard_order_item_t *items,
                                                        size_t count, void *context)
{
    (void)context;
    require(count == 6, "six arranged controls");
    for (size_t i = 0; i < count; ++i) {
        char id[16];
        snprintf(id, sizeof(id), "slot-%u", (unsigned)i + 1);
        require(!strcmp(items[i].stable_id, id), "preserve control identity");
        unsigned expected = i == 0 ? 6 : (i == 5 ? 1 : (unsigned)i + 1);
        require(items[i].slot == expected, "only source and destination swap");
    }
    ++order_requests;
    return PANEL_UI_DASHBOARD_SAVE_QUEUED;
}

static void check_arrange_gesture(const easyiot_feature_t *light)
{
    panel_ui_actions_t actions = {.dashboard_order_saved = capture_order};
    panel_ui_set_actions(&actions);
    easyiot_feature_t controls[6];
    for (size_t i = 0; i < 6; ++i) {
        controls[i] = *light;
        snprintf(controls[i].id, sizeof(controls[i].id), "slot-%u", (unsigned)i + 1);
        snprintf(controls[i].name, sizeof(controls[i].name), "Light %u", (unsigned)i + 1);
    }
    panel_ui_refresh_dashboard("board-a", controls, 6);
    lv_event_send(touch_target("Light 6"), LV_EVENT_LONG_PRESSED, NULL);
    advance(30000);
    label("Arrange controls");
    static lv_indev_drv_t input;
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = read_finger;
    require(lv_indev_drv_register(&input) != NULL, "register touch input");
    // Right and bottom of the sixth card. A stationary tap must preserve every slot.
    finger(460, 249, true);
    finger(460, 249, false);
    lv_obj_t *save = lv_obj_get_parent(label("Save"));
    require(lv_obj_has_state(save, LV_STATE_DISABLED), "tap near tile edge keeps order");
    lv_obj_t *name = label("Light 6");
    // Cross two occupied positions, then cancel outside the grid.
    finger(415, 218, true);
    finger(245, 218, true);
    label("Release at position 5");
    finger(110, 150, true);
    label("Release at position 1");
    finger(240, 382, true);
    label("Release outside the grid to cancel");
    finger(240, 382, false);
    require(label("Light 6") == name && lv_obj_has_state(save, LV_STATE_DISABLED),
            "cancel drag preserves original widgets and layout");
    // Six to one crosses five and two. The release lies in the lower-right of one.
    finger(415, 218, true);
    finger(245, 218, true);
    finger(245, 130, true);
    finger(143, 159, true);
    label("Release at position 1");
    finger(143, 159, false);
    require(label("Light 6") == name && !lv_obj_has_state(save, LV_STATE_DISABLED),
            "drag changes order without rebuilding the screen");
    lv_event_send(touch_target("Save"), LV_EVENT_CLICKED, NULL);
    require(order_requests == 1, "save changed order");
    panel_ui_apply_dashboard_order_save_result(false, "Save failed");
    require(!lv_obj_has_state(lv_obj_get_parent(label("Cancel")), LV_STATE_DISABLED),
            "failed save permits cancel");
    lv_event_send(touch_target("Save"), LV_EVENT_CLICKED, NULL);
    require(order_requests == 2, "retry keeps intended drop");
    panel_ui_apply_dashboard_order_save_result(true, NULL);
    label("Light 6");
}

static void check_timed_out_tile(const easyiot_feature_t *light)
{
    easyiot_feature_t second = *light;
    strcpy(second.name, "Hall light");
    panel_ui_refresh_dashboard("board-b", &second, 1);
    lv_obj_t *card = touch_target("Desk light");
    easyiot_session_event_t event = {.hardware_id = "board-a", .state = EASYIOT_SESSION_TIMEOUT};
    panel_ui_apply_session_event(&event);
    label("Desk light");
    label("Timed out");
    require(lv_obj_has_state(card, LV_STATE_DISABLED), "timed-out tile remains disabled");
    require(!lv_obj_has_state(touch_target("Hall light"), LV_STATE_DISABLED),
            "unaffected board remains usable");
    require(!find_widget(lv_scr_act(), &lv_label_class, "OFFLINE"), "one timeout is local to its tile");

    event.state = EASYIOT_SESSION_CONFIG_READY;
    panel_ui_apply_session_event(&event);
    require(!lv_obj_has_state(touch_target("Desk light"), LV_STATE_DISABLED) &&
            !find_widget(lv_scr_act(), &lv_label_class, "Timed out"),
            "authenticated configuration clears the timeout even before live events resume");
    event.state = EASYIOT_SESSION_OFFLINE;
    panel_ui_apply_session_event(&event);
    require(!find_widget(lv_scr_act(), &lv_label_class, "Desk light"), "offline tile is hidden");
    label("Hall light");
    event.state = EASYIOT_SESSION_LIVE_ONLINE;
    panel_ui_apply_session_event(&event);
    require(!lv_obj_has_state(touch_target("Desk light"), LV_STATE_DISABLED),
            "live board recovers its saved control without adding it again");
    panel_ui_refresh_dashboard("board-b", NULL, 0);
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
    panel_wifi_event_t wifi = {.state = PANEL_WIFI_ONLINE, .network_id = 1};
    panel_ui_apply_wifi_event(&wifi, PANEL_WIFI_VIEW_HOME);
    easyiot_feature_t light = {.id = "actuator_1", .name = "Desk light",
        .kind = EASYIOT_FEATURE_ACTUATOR, .state_kind = EASYIOT_STATE_NUMBER,
        .milestone_binary_control = true};
    panel_ui_refresh_dashboard("board-a", &light, 1);

    check_timed_out_tile(&light);
    check_idle_page("Wi-Fi", "Wi-Fi setup");
    check_idle_page("Time", "Panel time");
    check_idle_page("Display & menus", "RETURN TO HOME AFTER");
    check_timezone_edit();
    check_diagnostics_refresh();
    check_wifi_navigation();
    check_panel_updates();
    check_board_details(&light);
    check_large_board(&light);
    panel_ui_refresh_dashboard("board-a", &light, 1);

    lv_obj_t *tile = touch_target("Desk light");
    lv_obj_add_event_cb(tile, count_deletion, LV_EVENT_DELETE, NULL);
    for (unsigned i = 0; i < 100; ++i) {
        light.numeric_state = i % 2 ? 100 : 0;
        panel_ui_refresh_dashboard("board-a", &light, 1);
    }
    require(deletions == 0, "metadata refresh preserves the touch target");
    check_arrange_gesture(&light);
    return EXIT_SUCCESS;
}
