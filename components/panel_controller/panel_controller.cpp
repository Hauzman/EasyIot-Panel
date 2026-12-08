#include <atomic>
#include <cstring>
#include <ctime>

#include "esp_err.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "panel_platform.h"
#include "panel_environment.h"
#include "dashboard_model.h"
#include "panel_storage.h"
#include "panel_time.h"
#include "panel_ui.h"
#include "panel_ui_policy.h"
#include "panel_wifi.h"
#include "easyiot_discovery.h"
#include "easyiot_session.h"
#include "panel_controller.h"
#include "panel_debug_trace.h"
#include "panel_ota_boot.h"
#include "panel_clock.h"
#include "panel_board_catalog.hpp"
#include "panel_board_update_policy.hpp"

namespace {
constexpr char kTag[] = "easyiot_panel";
constexpr int64_t kEndpointRecoveryScanIntervalUs = 30000000;
static panel_device_registry_t s_device_registry{};
enum { kDashboardProfileBufferCount = 5 };
static panel_dashboard_profile_store_t *s_dashboard_profile_buffers;
static panel_dashboard_profile_store_t *s_dashboard_profiles;
static panel_dashboard_profile_store_t *s_profile_previous;
static panel_dashboard_profile_store_t *s_profile_updated;
static panel_dashboard_profile_store_t *s_profile_claim;
static panel_dashboard_profile_store_t *s_profile_cache;
static panel_dashboard_registry_t s_dashboard_registry{};
static uint64_t s_dashboard_network_id;
static SemaphoreHandle_t s_device_registry_mutex;
static QueueHandle_t s_persistence_commands;
static QueueHandle_t s_appearance_commands;
static QueueHandle_t s_display_settings_commands;
static QueueHandle_t s_timezone_commands;
static int64_t s_services_ready_us;
static TaskHandle_t s_ui_event_task;
static TaskHandle_t s_discovery_event_task;
static TaskHandle_t s_session_event_task;
static TaskHandle_t s_persistence_task;
static TaskHandle_t s_environment_event_task;

struct dashboard_persist_command_t {
    bool order_only;
    bool remove_saved_device;
    uint64_t network_id;
    panel_dashboard_registry_t previous;
    panel_dashboard_registry_t updated;
    panel_device_credentials_t device;
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    easyiot_feature_t features[PANEL_UI_DASHBOARD_CONTROL_MAX];
    size_t feature_count;
};

bool color_scheme_requested(panel_color_scheme_t scheme, void *)
{
    return panel_color_scheme_valid(scheme) && s_appearance_commands &&
           xQueueSend(s_appearance_commands, &scheme, 0) == pdTRUE;
}

bool timezone_requested(panel_timezone_t timezone, void *)
{
    return panel_timezone_valid(timezone) && s_timezone_commands &&
           xQueueSend(s_timezone_commands, &timezone, 0) == pdTRUE;
}

bool display_settings_requested(panel_display_settings_t settings, void *)
{
    return panel_display_settings_valid(settings) && s_display_settings_commands &&
           xQueueSend(s_display_settings_commands, &settings, 0) == pdTRUE;
}

// Cache public version numbers by release channel only. Access to mutable
// fields is serialized by the LVGL lock, including the worker's completion.
struct board_release_channel_t {
    int64_t next_check_us = 0;
    char latest[PANEL_UPDATE_VERSION_SIZE]{};
};
static board_release_channel_t board_channels[panel_board_catalog::count];
static bool board_release_busy;
// The LVGL lock also serializes confirmation, the HTTP worker callback and
// observations from the session event task. Nothing here resends a request.
static panel_board_update::State board_update{};
// One TLS exchange at a time on the panel's shared internal heap.
static SemaphoreHandle_t s_release_transport;

void board_release_task(void *arg)
{
    auto *channel = static_cast<board_release_channel_t *>(arg);
    char latest[PANEL_UPDATE_VERSION_SIZE]{};
    char clock[PANEL_CLOCK_TEXT_SIZE];
    bool success = false;
    if (panel_clock_format(std::time(nullptr), clock) &&
        xSemaphoreTake(s_release_transport, 0) == pdTRUE) {
        success = panel_board_release_check(panel_board_catalog::variants[channel - board_channels], latest);
        xSemaphoreGive(s_release_transport);
    }
    panel_platform_lock();
    strlcpy(channel->latest, success ? latest : "", sizeof(channel->latest));
    channel->next_check_us = esp_timer_get_time() +
        (success ? 3600LL : 60LL) * 1000000;
    board_release_busy = false;
    panel_platform_unlock();
    vTaskDelete(nullptr);
}

const char *latest_board_release(size_t index)
{
    auto &channel = board_channels[index];
    const int64_t now = esp_timer_get_time();
    if (now < channel.next_check_us) return channel.latest;
    if (!board_release_busy) {
        board_release_busy = xTaskCreate(board_release_task, "board_release",
            8192, &channel, 3, nullptr) == pdPASS;
        if (!board_release_busy) channel.next_check_us = now + 60000000;
    }
    return nullptr;
}

bool refresh_board_releases(bool scan_network)
{
    for (auto &channel : board_channels) {
        channel.next_check_us = 0;
        channel.latest[0] = 0;
    }
    return scan_network && easyiot_discovery_request(panel_wifi_active_network_id()) == ESP_OK;
}

panel_board_check_t check_board_release(const char *id, panel_board_check_offer_t *offer)
{
    auto &fw = offer->firmware;
    if (easyiot_session_board_firmware(id, &fw) != ESP_OK) return PANEL_BOARD_CHECK_OFFLINE;
    const size_t index = panel_board_catalog::find(fw.variant);
    if (index == panel_board_catalog::count || !panel_board_version_valid(fw.installed))
        return PANEL_BOARD_CHECK_UNSUPPORTED;
    const char *latest = latest_board_release(index);
    if (!latest) return PANEL_BOARD_CHECK_PENDING;
    if (!latest[0]) return PANEL_BOARD_CHECK_UNAVAILABLE;
    if (!panel_board_release_newer(latest, fw.installed)) return PANEL_BOARD_CHECK_CURRENT;
    strlcpy(offer->target, latest, sizeof(offer->target));
    return PANEL_BOARD_CHECK_AVAILABLE;
}

bool discovered_board_update_available(const char *installed, const char *mcu)
{
    return panel_board_catalog::discovery_offer(installed, mcu, latest_board_release);
}

void refresh_board_update()
{
    using namespace panel_board_update;
    if (board_update.phase == Phase::idle) return;
    if (board_update.phase == Phase::updating || board_update.phase == Phase::unconfirmed ||
        board_update.phase == Phase::timed_out) {
        easyiot_board_firmware_t fw{};
        int64_t observed_us = 0;
        if (easyiot_session_board_firmware_observed(board_update.hardware_id, &fw,
                                                   &observed_us) == ESP_OK)
            observe(board_update, board_update.hardware_id, fw.installed, fw.variant,
                    observed_us, esp_timer_get_time());
    }
    tick(board_update, esp_timer_get_time());
}

panel_ui_board_update_state_t board_update_status(const char *id)
{
    using namespace panel_board_update;
    refresh_board_update();
    if (!id || std::strcmp(id, board_update.hardware_id) != 0)
        return active(board_update) ? PANEL_UI_BOARD_UPDATE_BUSY : PANEL_UI_BOARD_UPDATE_IDLE;
    switch (board_update.phase) {
        case Phase::requested: return PANEL_UI_BOARD_UPDATE_SENDING;
        case Phase::updating:
        case Phase::unconfirmed: return PANEL_UI_BOARD_UPDATE_VERIFYING;
        case Phase::updated: return PANEL_UI_BOARD_UPDATE_UPDATED;
        case Phase::rejected: return PANEL_UI_BOARD_UPDATE_FAILED;
        case Phase::timed_out: return board_update.other_version_observed
            ? PANEL_UI_BOARD_UPDATE_OTHER_VERSION : PANEL_UI_BOARD_UPDATE_UNCONFIRMED;
        default: return PANEL_UI_BOARD_UPDATE_IDLE;
    }
}

void board_update_dispatched(uint32_t attempt, easyiot_session_update_result_t result)
{
    using namespace panel_board_update;
    Dispatch outcome = Dispatch::uncertain;
    if (result == EASYIOT_SESSION_UPDATE_ACCEPTED) outcome = Dispatch::accepted;
    if (result == EASYIOT_SESSION_UPDATE_REJECTED) outcome = Dispatch::rejected;
    panel_platform_lock();
    dispatched(board_update, attempt, outcome, esp_timer_get_time());
    panel_platform_unlock();
}

void board_release_requested(const char *id, const char *advertised,
                             panel_board_offer_t *offer)
{
    easyiot_board_firmware_t fw{};
    if (easyiot_session_board_firmware(id, &fw) != ESP_OK || !fw.installed[0])
        return;
    // A changed discovery version can precede the next authenticated refresh.
    const bool confirmed_update = board_update.phase == panel_board_update::Phase::updated &&
        std::strcmp(id, board_update.hardware_id) == 0 &&
        std::strcmp(fw.variant, board_update.variant) == 0 &&
        std::strcmp(fw.installed, board_update.target) == 0;
    if (!confirmed_update && advertised && advertised[0] &&
        std::strcmp(advertised, fw.installed) != 0) return;
    strlcpy(offer->installed, fw.installed, sizeof(offer->installed));
    const size_t index = panel_board_catalog::find(fw.variant);
    if (index == panel_board_catalog::count) return;
    const char *latest = latest_board_release(index);
    if (panel_board_release_newer(latest, fw.installed))
        strlcpy(offer->available, latest, sizeof(offer->available));
}

void release_check_task(void *)
{
    char clock[PANEL_CLOCK_TEXT_SIZE];
    panel_update_result_t result{};
    if (panel_clock_format(std::time(nullptr), clock)) {
        xSemaphoreTake(s_release_transport, portMAX_DELAY);
        result = panel_update_check(esp_app_get_description()->version);
        xSemaphoreGive(s_release_transport);
    } else
        result.state = PANEL_UPDATE_CLOCK_UNSET;
    if (!panel_update_can_install()) result.asset_url[0] = 0;
    if (result.state == PANEL_UPDATE_NEWER && result.asset_url[0])
        ESP_LOGI(kTag, "Panel release check found an OTA update");

    panel_platform_lock();
    panel_ui_apply_update_result(&result);
    panel_platform_unlock();
    vTaskDelete(nullptr);
}

bool release_check_requested(void *)
{
    return xTaskCreate(release_check_task, "panel_updates", 8192, nullptr, 3,
                       nullptr) == pdPASS;
}

void report_install(const panel_update_result_t *result)
{
    panel_platform_lock();
    panel_ui_apply_update_result(result);
    panel_platform_unlock();
}

void install_task(void *arg)
{
    auto *release = static_cast<panel_update_result_t *>(arg);
    release->state = PANEL_UPDATE_DOWNLOADING;
    release->percent = 0;
    xSemaphoreTake(s_release_transport, portMAX_DELAY);
    const esp_err_t display_mode = panel_platform_set_update_display_mode(true);
    if (display_mode != ESP_OK)
        ESP_LOGW(kTag, "Could not lower LCD pixel clock for OTA");
    bool ok = panel_update_install(release, report_install);
    if (display_mode == ESP_OK && panel_platform_set_update_display_mode(false) != ESP_OK)
        ESP_LOGW(kTag, "Could not restore LCD pixel clock after OTA");
    xSemaphoreGive(s_release_transport);
    release->state = ok ? PANEL_UPDATE_RESTARTING : PANEL_UPDATE_INSTALL_FAILED;
    report_install(release);
    free(release);
    if (ok) {
        ESP_LOGI(kTag, "Panel OTA image verified. Restarting");
        vTaskDelay(pdMS_TO_TICKS(700));
        esp_restart();
    } else {
        ESP_LOGW(kTag, "Panel OTA stopped before switching firmware");
    }
    vTaskDelete(nullptr);
}

bool install_release(const panel_update_result_t *release)
{
    auto *copy = static_cast<panel_update_result_t *>(malloc(sizeof(*release)));
    if (!copy) return false;
    *copy = *release;
    if (xTaskCreate(install_task, "panel_install", 10240, copy, 3, nullptr) == pdPASS)
        return true;
    free(copy);
    return false;
}

void scan_requested(void *)
{
    if (panel_wifi_request_scan() != ESP_OK) {
        panel_ui_show_wifi_request_error("Scan request queue is full");
    }
}

void device_scan_requested(void *)
{
    const esp_err_t result = easyiot_discovery_request(panel_wifi_active_network_id());
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Discovery request rejected: %s",
                 esp_err_to_name(result));
    }
}

void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes =
        static_cast<volatile unsigned char *>(memory);
    while (length-- > 0) *bytes++ = 0;
}

#ifdef CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS
bool dashboard_trace_selection(const easyiot_session_event_t &event,
                               panel_dashboard_selection_t *selection)
{
    if (!selection || !s_device_registry_mutex || !event.hardware_id[0] ||
        !event.stable_id[0])
        return false;
    bool found = false;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    for (size_t index = 0; index < s_dashboard_registry.count; ++index) {
        const panel_dashboard_selection_t &candidate =
            s_dashboard_registry.items[index];
        if (std::strcmp(candidate.hardware_id, event.hardware_id) == 0 &&
            std::strcmp(candidate.stable_id, event.stable_id) == 0) {
            *selection = candidate;
            found = true;
            break;
        }
    }
    xSemaphoreGive(s_device_registry_mutex);
    return found;
}

void trace_confirmed_actuator(const easyiot_session_event_t &event)
{
    panel_debug_trace_source_t source = PANEL_DEBUG_TRACE_NONE;
    if (!panel_debug_trace_classify(event.state, event.has_actual_state,
                                    &source))
        return;
    panel_dashboard_selection_t selection{};
    if (!dashboard_trace_selection(event, &selection) ||
        !selection.milestone_binary_control)
        return;
    const char *family = selection.presentation_verified && selection.family[0]
                             ? selection.family
                             : "UNVERIFIED";
    ESP_LOGI(kTag, "----------------------------------------------");
    ESP_LOGI(kTag, "[ACTUATOR] Name:     %s", selection.display_name);
    ESP_LOGI(kTag, "[ACTUATOR] State:    %s (%ld)",
             panel_debug_trace_state_label(event.actual_state),
             static_cast<long>(event.actual_state));
    ESP_LOGI(kTag, "[ACTUATOR] Family:   %s", family);
    ESP_LOGI(kTag, "[ACTUATOR] Evidence: %s",
             panel_debug_trace_source_label(source));
    ESP_LOGI(kTag, "[ACTUATOR] Origin:   unavailable (API omits actor)");
}
#endif

esp_err_t queue_device_session(const easyiot_discovered_device_t *device,
                               const char *username, const char *password,
                               bool automatic_restore)
{
    easyiot_session_request_t request{};
    if (device) {
        // A PTR result can contain a usable address even when its advertised
        // hostname is malformed or cannot be resolved by the station. Use the
        // address from this discovery result for the short-lived session and
        // retain hostname as the fallback when no IPv4 address was supplied.
        const char *endpoint_host =
            device->ipv4[0] ? device->ipv4 : device->hostname;
        std::strncpy(request.host, endpoint_host, sizeof(request.host) - 1);
        request.port = device->port;
        std::strncpy(request.advertised_hardware_id, device->hardware_id,
                     sizeof(request.advertised_hardware_id) - 1);
        std::strncpy(request.advertised_firmware, device->firmware,
                     sizeof(request.advertised_firmware) - 1);
    }
    request.automatic_restore = automatic_restore;
    if (username)
        std::strncpy(request.username, username, sizeof(request.username) - 1);
    if (password)
        std::strncpy(request.password, password, sizeof(request.password) - 1);
    const esp_err_t result = easyiot_session_request_config(&request);
    secure_zero(&request, sizeof(request));
    return result;
}

bool request_device_session(const easyiot_discovered_device_t *device,
                            const char *username, const char *password)
{
    const esp_err_t result =
        queue_device_session(device, username, password, false);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Device authentication request rejected: %s",
                 esp_err_to_name(result));
        return false;
    }
    return true;
}

void reconcile_discovered_endpoints(const easyiot_discovery_event_t *event)
{
    if (!event || event->state != EASYIOT_DISCOVERY_RESULTS ||
        !s_device_registry_mutex)
        return;

    for (size_t found = 0; found < event->list.count; ++found) {
        const easyiot_discovered_device_t *device =
            &event->list.devices[found];
        const char *discovered_host =
            device->ipv4[0] ? device->ipv4 : device->hostname;
        if (!device->hardware_id[0] || !discovered_host[0] || !device->port)
            continue;

        panel_device_credentials_t credentials{};
        xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
        for (size_t saved = 0; saved < s_device_registry.count; ++saved) {
            if (std::strcmp(s_device_registry.devices[saved].hardware_id,
                            device->hardware_id) == 0) {
                credentials = s_device_registry.devices[saved];
                break;
            }
        }
        xSemaphoreGive(s_device_registry_mutex);
        if (!credentials.hardware_id[0]) continue;

        easyiot_session_request_t active{};
        const bool active_found = easyiot_session_copy_active_request(
                                      device->hardware_id, &active) == ESP_OK;
        const bool endpoint_matches = easyiot_session_endpoint_matches(
            active_found ? active.host : credentials.host,
            active_found ? active.port : credentials.port,
            discovered_host, device->port);
        secure_zero(&active, sizeof(active));
        // A failed automatic /config restore has no active session. Requeue it
        // even when mDNS reports the same endpoint; endpoint equality alone is
        // not evidence that authentication/configuration succeeded.
        if ((!active_found || !endpoint_matches) &&
            event->network_id == panel_wifi_active_network_id()) {
            const esp_err_t queued = queue_device_session(
                device, credentials.username, credentials.password, true);
            if (queued != ESP_OK)
                ESP_LOGW(kTag,
                         "Changed endpoint authentication queue rejected: %s",
                         esp_err_to_name(queued));
        }
        secure_zero(&credentials, sizeof(credentials));
    }
}

bool copy_saved_credentials(const char *id, panel_device_credentials_t &credentials)
{
    if (!id || !id[0] || !s_device_registry_mutex) return false;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    for (size_t index = 0; index < s_device_registry.count; ++index) {
        if (std::strcmp(s_device_registry.devices[index].hardware_id, id) == 0) {
            credentials = s_device_registry.devices[index];
            break;
        }
    }
    xSemaphoreGive(s_device_registry_mutex);
    return credentials.hardware_id[0];
}

bool prepare_saved_board_check(const easyiot_discovered_device_t *device)
{
    panel_device_credentials_t credentials{};
    if (!device || !copy_saved_credentials(device->hardware_id, credentials)) return false;
    const auto result = queue_device_session(device, credentials.username, credentials.password, true);
    secure_zero(&credentials, sizeof(credentials));
    return result == ESP_OK;
}

bool saved_device_login_requested(const easyiot_discovered_device_t *device, void *)
{
    panel_device_credentials_t credentials{};
    if (!device || !copy_saved_credentials(device->hardware_id, credentials)) return false;

    const char *discovered_host =
        device->ipv4[0] ? device->ipv4 : device->hostname;
    easyiot_session_request_t active{};
    const bool active_found = easyiot_session_copy_active_request(
                                  device->hardware_id, &active) == ESP_OK;
    const bool discovered_endpoint_changed =
        discovered_host[0] &&
        !easyiot_session_endpoint_matches(
            active_found ? active.host : credentials.host,
            active_found ? active.port : credentials.port,
            discovered_host, device->port);
    secure_zero(&active, sizeof(active));

    // Cached config belongs to a particular endpoint. When mDNS reports a new
    // DHCP address, authenticate that address and require /config to confirm
    // the advertised hardware ID before it replaces the live/saved endpoint.
    if (!discovered_endpoint_changed &&
        easyiot_session_request_cached_config(device->hardware_id,
                                              device->firmware) == ESP_OK) {
        secure_zero(&credentials, sizeof(credentials));
        return true;
    }
    const bool queued = request_device_session(
        device, credentials.username, credentials.password);
    secure_zero(&credentials, sizeof(credentials));
    return queued;
}

bool dashboard_has_device(const panel_dashboard_registry_t &dashboard,
                          const char *hardware_id)
{
    if (!hardware_id || !hardware_id[0]) return false;
    for (size_t index = 0; index < dashboard.count; ++index)
        if (std::strcmp(dashboard.items[index].hardware_id,
                        hardware_id) == 0)
            return true;
    return false;
}

bool activate_dashboard_profile(uint64_t network_id,
                                panel_dashboard_registry_t *dashboard)
{
    if (!network_id || !dashboard) return false;
    bool changed = false;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    if (s_dashboard_network_id != network_id) {
        if (panel_dashboard_profile_get(s_dashboard_profiles, network_id,
                                        dashboard)) {
            s_dashboard_network_id = network_id;
            s_dashboard_registry = *dashboard;
            changed = true;
        }
    }
    *dashboard = s_dashboard_registry;
    xSemaphoreGive(s_device_registry_mutex);
    return changed;
}

bool device_summary_requested(const char *hardware_id,
                              panel_ui_device_summary_t *summary, void *)
{
    if (!hardware_id || !hardware_id[0] || !summary) return false;
    panel_device_management_summary_t stored{};
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    const bool saved = panel_device_management_summary(
        &s_device_registry, &s_dashboard_registry, hardware_id, &stored);
    xSemaphoreGive(s_device_registry_mutex);
    summary->saved = stored.saved;
    summary->dashboard_configured = stored.dashboard_control_count > 0;
    summary->dashboard_control_count = stored.dashboard_control_count;
    return saved;
}

bool board_update_requested(const char *id, const char *installed, const char *target,
                            const char *expected_variant)
{
    using namespace panel_board_update;
    refresh_board_update();
    panel_ui_device_summary_t summary{};
    easyiot_board_firmware_t fw{};
    if (active(board_update) || !installed || !target ||
        !device_summary_requested(id, &summary, nullptr) ||
        easyiot_session_board_firmware(id, &fw) != ESP_OK ||
        std::strcmp(fw.installed, installed) != 0 ||
        (expected_variant && std::strcmp(fw.variant, expected_variant) != 0)) return false;
    const size_t index = panel_board_catalog::find(fw.variant);
    if (index == panel_board_catalog::count) return false;
    const char *latest = latest_board_release(index);
    if (!latest || std::strcmp(latest, target) != 0 ||
        !begin(board_update, id, installed, fw.variant, target, esp_timer_get_time()))
        return false;
    if (easyiot_session_request_board_update(id, &fw, board_update.attempt,
                                            board_update_dispatched) == ESP_OK) return true;
    dispatched(board_update, board_update.attempt, Dispatch::rejected, esp_timer_get_time());
    return false;
}

size_t saved_devices_requested(panel_saved_device_view_t *devices,
                               size_t capacity, void *)
{
    if ((!devices && capacity > 0) || !s_device_registry_mutex) return 0;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    const size_t count = panel_saved_device_views(
        &s_device_registry, &s_dashboard_registry, devices, capacity);
    xSemaphoreGive(s_device_registry_mutex);
    return count;
}

void restore_saved_dashboard_sessions()
{
    // These bounded registries contain credentials and feature records and are
    // several kilobytes together. This function runs only in ui_event_task, so
    // static scratch ownership prevents a Wi-Fi-online event from exhausting
    // that task's 4 KiB stack.
    static EXT_RAM_BSS_ATTR panel_device_registry_t devices;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t dashboard;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t unassigned;
    secure_zero(&devices, sizeof(devices));
    std::memset(&dashboard, 0, sizeof(dashboard));
    std::memset(&unassigned, 0, sizeof(unassigned));
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    devices = s_device_registry;
    dashboard = s_dashboard_registry;
    unassigned = s_dashboard_profiles->unassigned;
    xSemaphoreGive(s_device_registry_mutex);
    size_t queued_count = 0;
    for (size_t index = 0; index < devices.count &&
                           queued_count < EASYIOT_SESSION_ACTIVE_MAX;
         ++index) {
        const panel_device_credentials_t *saved = &devices.devices[index];
        if (!saved->host[0] || !saved->port)
            continue;
        const bool selected = dashboard_has_device(dashboard,
                                                   saved->hardware_id) ||
                              dashboard_has_device(unassigned,
                                                   saved->hardware_id);
        if (!selected) continue;
        easyiot_session_request_t request{};
        std::strncpy(request.host, saved->host, sizeof(request.host) - 1);
        request.port = saved->port;
        std::strncpy(request.advertised_hardware_id, saved->hardware_id,
                     sizeof(request.advertised_hardware_id) - 1);
        std::strncpy(request.advertised_firmware, saved->firmware,
                     sizeof(request.advertised_firmware) - 1);
        std::strncpy(request.username, saved->username,
                     sizeof(request.username) - 1);
        std::strncpy(request.password, saved->password,
                     sizeof(request.password) - 1);
        request.automatic_restore = true;
        if (easyiot_session_request_config(&request) == ESP_OK) ++queued_count;
        secure_zero(&request, sizeof(request));
    }
    secure_zero(&devices, sizeof(devices));
    secure_zero(&dashboard, sizeof(dashboard));
    secure_zero(&unassigned, sizeof(unassigned));
}

void release_saved_sessions()
{
    static EXT_RAM_BSS_ATTR panel_device_registry_t devices;
    secure_zero(&devices, sizeof(devices));
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    devices = s_device_registry;
    xSemaphoreGive(s_device_registry_mutex);
    for (size_t index = 0; index < devices.count; ++index) {
        const esp_err_t result =
            easyiot_session_release(devices.devices[index].hardware_id);
        if (result != ESP_OK && result != ESP_ERR_NOT_FOUND)
            ESP_LOGW(kTag, "Releasing previous-network session failed: %s",
                     esp_err_to_name(result));
    }
    secure_zero(&devices, sizeof(devices));
}

void recover_pending_saved_device_removal()
{
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1]{};
    bool pending = false;
    const esp_err_t loaded = panel_storage_load_pending_device_removal(
        hardware_id, sizeof(hardware_id), &pending);
    if (loaded != ESP_OK || !pending) {
        if (loaded != ESP_OK)
            ESP_LOGE(kTag, "Loading saved-board removal journal failed: %s",
                     esp_err_to_name(loaded));
        secure_zero(hardware_id, sizeof(hardware_id));
        return;
    }
    static EXT_RAM_BSS_ATTR panel_device_registry_t updated_devices;
    secure_zero(&updated_devices, sizeof(updated_devices));
    bool device_removed = false;
    bool dashboard_removed = false;
    const bool valid = panel_device_registry_remove(
                           &s_device_registry, hardware_id,
                           &updated_devices, &device_removed) &&
                       panel_dashboard_profile_remove_device(
                           s_dashboard_profiles, hardware_id,
                           s_profile_updated, &dashboard_removed);
    esp_err_t result = valid
                           ? panel_storage_save_dashboard_profiles(
                                 s_profile_updated)
                           : ESP_ERR_INVALID_STATE;
    if (result == ESP_OK)
        result = panel_storage_finish_device_removal(&updated_devices);
    if (result == ESP_OK) {
        s_device_registry = updated_devices;
        *s_dashboard_profiles = *s_profile_updated;
        ESP_LOGW(kTag, "Completed interrupted saved-board removal");
    } else {
        ESP_LOGE(kTag, "Completing saved-board removal failed: %s",
                 esp_err_to_name(result));
    }
    secure_zero(hardware_id, sizeof(hardware_id));
    secure_zero(&updated_devices, sizeof(updated_devices));
    secure_zero(s_profile_updated, sizeof(*s_profile_updated));
    (void)device_removed;
    (void)dashboard_removed;
}

bool device_login_requested(const easyiot_discovered_device_t *device,
                            const char *username, const char *password, void *)
{
    return request_device_session(device, username, password);
}

void device_session_release_requested(const char *hardware_id, void *)
{
    if (!hardware_id || !hardware_id[0]) return;
    const esp_err_t released = easyiot_session_release(hardware_id);
    if (released != ESP_OK && released != ESP_ERR_NOT_FOUND)
        ESP_LOGW(kTag, "Releasing unused device session failed: %s",
                 esp_err_to_name(released));
}

void device_control_requested(const char *hardware_id, const char *stable_id,
                              int32_t requested_state, void *)
{
    const esp_err_t result =
        easyiot_session_request_control(hardware_id, stable_id,
                                        requested_state);
    if (result == ESP_OK) return;
    easyiot_session_event_t event{};
    event.state = EASYIOT_SESSION_COMMAND_UNCONFIRMED;
    event.requested_state = requested_state;
    if (hardware_id)
        std::strncpy(event.hardware_id, hardware_id,
                     sizeof(event.hardware_id) - 1);
    if (stable_id)
        std::strncpy(event.stable_id, stable_id,
                     sizeof(event.stable_id) - 1);
    std::strncpy(event.detail, "Control request queue is busy",
                 sizeof(event.detail) - 1);
    panel_ui_apply_session_event(&event);
}

panel_ui_dashboard_save_request_t dashboard_selection_saved(
    const char *hardware_id, const easyiot_feature_t *features,
    size_t feature_count, void *)
{
    if (!hardware_id || !hardware_id[0] || !s_persistence_commands ||
        feature_count > PANEL_UI_DASHBOARD_CONTROL_MAX ||
        (feature_count > 0 && !features))
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    static EXT_RAM_BSS_ATTR dashboard_persist_command_t command;
    secure_zero(&command, sizeof(command));
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    command.network_id = s_dashboard_network_id;
    command.previous = s_dashboard_registry;
    for (size_t index = 0; index < s_device_registry.count; ++index) {
        if (std::strcmp(s_device_registry.devices[index].hardware_id,
                        hardware_id) == 0) {
            command.device = s_device_registry.devices[index];
            command.device.dashboard_configured = true;
            break;
        }
    }
    xSemaphoreGive(s_device_registry_mutex);
    if (!panel_ui_uses_network(command.network_id)) {
        secure_zero(&command, sizeof(command));
        return PANEL_UI_DASHBOARD_SAVE_BUSY;
    }
    const panel_dashboard_update_result_t update =
        panel_dashboard_replace_device(&command.previous, hardware_id,
                                       features, feature_count,
                                       &command.updated);
    if (update != PANEL_DASHBOARD_UPDATE_OK) {
        if (update == PANEL_DASHBOARD_UPDATE_CAPACITY)
            ESP_LOGW(kTag, "Dashboard selection exceeds capacity");
        else
            ESP_LOGE(kTag, "Dashboard selection is invalid");
        secure_zero(&command, sizeof(command));
        return update == PANEL_DASHBOARD_UPDATE_CAPACITY
                   ? PANEL_UI_DASHBOARD_SAVE_CAPACITY
                   : PANEL_UI_DASHBOARD_SAVE_INVALID;
    }
    if (!command.device.hardware_id[0]) {
        secure_zero(&command, sizeof(command));
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    }
    std::strncpy(command.hardware_id, hardware_id,
                 sizeof(command.hardware_id) - 1);
    command.feature_count = feature_count;
    for (size_t index = 0; index < feature_count; ++index)
        command.features[index] = features[index];
    const bool queued =
        xQueueSend(s_persistence_commands, &command, 0) == pdTRUE;
    secure_zero(&command, sizeof(command));
    return queued ? PANEL_UI_DASHBOARD_SAVE_QUEUED
                  : PANEL_UI_DASHBOARD_SAVE_BUSY;
}

panel_ui_dashboard_save_request_t dashboard_order_saved(
    const panel_dashboard_order_item_t *order, size_t order_count, void *)
{
    if (!s_persistence_commands || order_count > PANEL_DASHBOARD_SELECTION_MAX ||
        (order_count > 0 && !order))
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    static EXT_RAM_BSS_ATTR dashboard_persist_command_t command;
    secure_zero(&command, sizeof(command));
    command.order_only = true;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    command.network_id = s_dashboard_network_id;
    command.previous = s_dashboard_registry;
    xSemaphoreGive(s_device_registry_mutex);
    if (!panel_ui_uses_network(command.network_id)) {
        secure_zero(&command, sizeof(command));
        return PANEL_UI_DASHBOARD_SAVE_BUSY;
    }
    const panel_dashboard_update_result_t update = panel_dashboard_reorder(
        &command.previous, order, order_count, &command.updated);
    if (update != PANEL_DASHBOARD_UPDATE_OK) {
        secure_zero(&command, sizeof(command));
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    }
    const bool queued =
        xQueueSend(s_persistence_commands, &command, 0) == pdTRUE;
    secure_zero(&command, sizeof(command));
    return queued ? PANEL_UI_DASHBOARD_SAVE_QUEUED
                  : PANEL_UI_DASHBOARD_SAVE_BUSY;
}

panel_ui_dashboard_save_request_t saved_device_remove_requested(
    const char *hardware_id, void *)
{
    if (!hardware_id || !hardware_id[0] || !s_persistence_commands)
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    dashboard_persist_command_t command{};
    command.remove_saved_device = true;
    std::strncpy(command.hardware_id, hardware_id,
                 sizeof(command.hardware_id) - 1);
    bool found = false;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    for (size_t index = 0; index < s_device_registry.count; ++index)
        if (std::strcmp(s_device_registry.devices[index].hardware_id,
                        hardware_id) == 0) {
            found = true;
            break;
        }
    xSemaphoreGive(s_device_registry_mutex);
    if (!found) {
        secure_zero(&command, sizeof(command));
        return PANEL_UI_DASHBOARD_SAVE_INVALID;
    }
    const bool queued =
        xQueueSend(s_persistence_commands, &command, 0) == pdTRUE;
    secure_zero(&command, sizeof(command));
    return queued ? PANEL_UI_DASHBOARD_SAVE_QUEUED
                  : PANEL_UI_DASHBOARD_SAVE_BUSY;
}

bool dashboard_identity_order_equal(
    const panel_dashboard_registry_t &left,
    const panel_dashboard_registry_t &right)
{
    if (left.count != right.count) return false;
    for (size_t index = 0; index < left.count; ++index)
        if (std::strcmp(left.items[index].hardware_id,
                        right.items[index].hardware_id) != 0 ||
            std::strcmp(left.items[index].stable_id,
                        right.items[index].stable_id) != 0 ||
            left.items[index].slot != right.items[index].slot)
            return false;
    return true;
}

void apply_saved_device_removal(dashboard_persist_command_t &command)
{
    static EXT_RAM_BSS_ATTR panel_device_registry_t previous_devices;
    static EXT_RAM_BSS_ATTR panel_device_registry_t updated_devices;
    secure_zero(&previous_devices, sizeof(previous_devices));
    secure_zero(&updated_devices, sizeof(updated_devices));
    bool device_removed = false;
    bool dashboard_removed = false;
    bool journal_started = false;
    bool journal_pending = false;
    bool profiles_saved = false;
    uint64_t removal_network_id = 0;
    size_t remaining_controls = 0;
    bool completed = false;
    esp_err_t result = ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    previous_devices = s_device_registry;
    *s_profile_previous = *s_dashboard_profiles;
    if (panel_device_registry_remove(
            &previous_devices, command.hardware_id, &updated_devices,
            &device_removed) &&
        panel_dashboard_profile_remove_device(
            s_profile_previous, command.hardware_id, s_profile_updated,
            &dashboard_removed) &&
        device_removed) {
        result = panel_storage_begin_device_removal(command.hardware_id);
        journal_started = result == ESP_OK;
        if (result == ESP_OK) {
            result = panel_storage_save_dashboard_profiles(s_profile_updated);
            profiles_saved = result == ESP_OK;
        }
        if (profiles_saved) {
            result = panel_storage_finish_device_removal(&updated_devices);
            completed = result == ESP_OK;
            *s_dashboard_profiles = *s_profile_updated;
            if (!s_dashboard_network_id ||
                !panel_dashboard_profile_get(
                    s_dashboard_profiles, s_dashboard_network_id,
                    &s_dashboard_registry))
                std::memset(&s_dashboard_registry, 0,
                            sizeof(s_dashboard_registry));
            removal_network_id = s_dashboard_network_id;
            remaining_controls = s_dashboard_registry.count;
            if (completed) s_device_registry = updated_devices;
        } else if (journal_started) {
            const esp_err_t cancelled = panel_storage_cancel_device_removal();
            journal_pending = cancelled != ESP_OK;
            if (journal_pending)
                ESP_LOGE(kTag,
                         "Cancelling failed saved-board removal journal failed: %s",
                         esp_err_to_name(cancelled));
        }
    }
    xSemaphoreGive(s_device_registry_mutex);

    if (profiles_saved) {
        const esp_err_t released =
            easyiot_session_release(command.hardware_id);
        if (released != ESP_OK && released != ESP_ERR_NOT_FOUND)
            ESP_LOGW(kTag, "Releasing removed saved-board session failed: %s",
                     esp_err_to_name(released));
    }
    if (result != ESP_OK)
        ESP_LOGE(kTag, "Removing saved board failed: %s",
                 esp_err_to_name(result));

    panel_platform_lock();
    if (profiles_saved && panel_ui_uses_network(removal_network_id))
        panel_ui_set_dashboard_available(remaining_controls > 0);
    panel_ui_apply_saved_device_remove_result(
        command.hardware_id, completed,
        completed ? "Board removed"
                  : ((profiles_saved || journal_pending)
                         ? "Removal pending - restart panel"
                                    : "Board removal failed"));
    panel_platform_unlock();

    secure_zero(&previous_devices, sizeof(previous_devices));
    secure_zero(&updated_devices, sizeof(updated_devices));
    secure_zero(s_profile_previous, sizeof(*s_profile_previous));
    secure_zero(s_profile_updated, sizeof(*s_profile_updated));
    (void)dashboard_removed;
}

void persistence_task(void *)
{
    static EXT_RAM_BSS_ATTR dashboard_persist_command_t command;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t active_at_save;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t effective_update;
    for (;;) {
        panel_color_scheme_t scheme = PANEL_COLOR_SCHEME_DARK;
        if (xQueueReceive(s_appearance_commands, &scheme, 0) == pdTRUE) {
            const esp_err_t result =
                panel_storage_save_color_scheme(scheme);
            if (result != ESP_OK)
                ESP_LOGE(kTag, "Saving appearance preference failed: %s",
                         esp_err_to_name(result));
            panel_platform_lock();
            panel_ui_apply_color_scheme_result(
                scheme, result == ESP_OK,
                result == ESP_OK ? nullptr : "Theme save failed");
            panel_platform_unlock();
            continue;
        }
        panel_timezone_t timezone = PANEL_TIMEZONE_UTC;
        panel_display_settings_t display_settings{};
        if (xQueueReceive(s_display_settings_commands, &display_settings, 0) ==
            pdTRUE) {
            esp_err_t result =
                panel_storage_save_display_settings(display_settings);
            if (result == ESP_OK)
                result = panel_platform_set_display_timeout(display_settings.screen);
            if (result != ESP_OK)
                ESP_LOGE(kTag, "Saving display preference failed: %s",
                         esp_err_to_name(result));
            panel_platform_lock();
            panel_ui_apply_display_settings_result(
                display_settings, result == ESP_OK,
                result == ESP_OK ? nullptr : "Display save failed");
            panel_platform_unlock();
            continue;
        }
        if (xQueueReceive(s_timezone_commands, &timezone, 0) == pdTRUE) {
            esp_err_t result = panel_storage_save_timezone(timezone);
            if (result == ESP_OK) result = panel_time_set_timezone(timezone);
            if (result != ESP_OK)
                ESP_LOGE(kTag, "Saving time-zone preference failed: %s",
                         esp_err_to_name(result));
            panel_platform_lock();
            panel_ui_apply_timezone_result(
                timezone, result == ESP_OK,
                result == ESP_OK ? nullptr : "Time-zone save failed");
            panel_platform_unlock();
            continue;
        }
        if (xQueueReceive(s_persistence_commands, &command,
                          pdMS_TO_TICKS(50)) != pdTRUE)
            continue;
        if (command.remove_saved_device) {
            apply_saved_device_removal(command);
            secure_zero(&command, sizeof(command));
            continue;
        }
        // Serialize the complete NVS read-modify-write transaction with login
        // credential saves. Otherwise two individually valid saves can race and
        // the later writer can unknowingly restore an older device registry.
        xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
        const bool applies_to_active_profile =
            s_dashboard_network_id == command.network_id;
        *s_profile_previous = *s_dashboard_profiles;
        panel_dashboard_update_result_t dashboard_update =
            panel_dashboard_profile_get(s_profile_previous,
                                        command.network_id,
                                        &active_at_save)
                ? PANEL_DASHBOARD_UPDATE_OK
                : PANEL_DASHBOARD_UPDATE_INVALID;
        if (dashboard_update == PANEL_DASHBOARD_UPDATE_OK) {
            if (command.order_only) {
                if (dashboard_identity_order_equal(command.previous,
                                                   active_at_save))
                    effective_update = command.updated;
                else
                    dashboard_update = PANEL_DASHBOARD_UPDATE_INVALID;
            } else {
                dashboard_update = panel_dashboard_replace_device(
                    &active_at_save, command.hardware_id, command.features,
                    command.feature_count, &effective_update);
            }
        }
        panel_dashboard_update_result_t profile_update = dashboard_update;
        if (dashboard_update == PANEL_DASHBOARD_UPDATE_OK)
            profile_update = panel_dashboard_profile_set(
                s_profile_previous, command.network_id, &effective_update,
                s_profile_updated);
        esp_err_t result = profile_update == PANEL_DASHBOARD_UPDATE_OK
                               ? panel_storage_save_dashboard_profiles(
                                     s_profile_updated)
                               : (profile_update ==
                                          PANEL_DASHBOARD_UPDATE_CAPACITY
                                      ? ESP_ERR_NO_MEM
                                      : ESP_ERR_INVALID_STATE);
        if (result == ESP_OK && !command.order_only)
            result = panel_storage_save_device(&command.device);
        if (result != ESP_OK) {
            // Device and dashboard live in separate NVS namespaces. Restore the
            // previous dashboard registry if the second write failed so reboot
            // never observes a half-applied selection.
            if (!command.order_only)
                (void)panel_storage_save_dashboard_profiles(
                    s_profile_previous);
            ESP_LOGE(kTag, "Saving dashboard %s failed: %s",
                     command.order_only ? "order" : "selection",
                     esp_err_to_name(result));
        } else {
            command.updated = effective_update;
            *s_dashboard_profiles = *s_profile_updated;
            if (applies_to_active_profile)
                s_dashboard_registry = command.updated;
            for (size_t index = 0;
                 !command.order_only && index < s_device_registry.count;
                 ++index)
                if (std::strcmp(s_device_registry.devices[index].hardware_id,
                                command.hardware_id) == 0) {
                    s_device_registry.devices[index].dashboard_configured = true;
                    break;
                }
        }
        xSemaphoreGive(s_device_registry_mutex);
        if (!command.order_only && result == ESP_OK && applies_to_active_profile &&
            command.feature_count == 0 && command.network_id == panel_wifi_active_network_id()) {
            const esp_err_t released =
                easyiot_session_release(command.hardware_id);
            if (released != ESP_OK && released != ESP_ERR_NOT_FOUND)
                ESP_LOGW(kTag, "Releasing removed dashboard session failed: %s",
                         esp_err_to_name(released));
        }
        panel_platform_lock();
        if (panel_ui_uses_network(command.network_id)) {
            if (result == ESP_OK)
                panel_ui_set_dashboard_available(command.updated.count > 0);
            if (command.order_only)
                panel_ui_apply_dashboard_order_save_result(
                    result == ESP_OK, result == ESP_OK ? "Order saved" : "Order save failed");
            else
                panel_ui_apply_dashboard_save_result(
                    command.hardware_id, command.features, command.feature_count,
                    result == ESP_OK, result == ESP_OK ? "Dashboard saved" : "Dashboard save failed");
        }
        panel_platform_unlock();
        secure_zero(s_profile_previous, sizeof(*s_profile_previous));
        secure_zero(s_profile_updated, sizeof(*s_profile_updated));
        secure_zero(&active_at_save, sizeof(active_at_save));
        secure_zero(&effective_update, sizeof(effective_update));
        secure_zero(&command, sizeof(command));
    }
}

static std::atomic<bool> s_diagnostics_pending{false};

void diagnostics_requested(void *)
{
    s_diagnostics_pending.store(true, std::memory_order_relaxed);
}

void collect_diagnostics(panel_ui_diagnostics_t *diagnostics)
{
    diagnostics->firmware_version = esp_app_get_description()->version;
    diagnostics->uptime_seconds =
        static_cast<uint32_t>(esp_timer_get_time() / 1000000ULL);
    const uint32_t internal_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    diagnostics->internal_free_bytes =
        heap_caps_get_free_size(internal_caps);
    diagnostics->internal_largest_block_bytes =
        heap_caps_get_largest_free_block(internal_caps);
    struct task_stack_sample_t {
        const char *name;
        TaskHandle_t handle;
        uint32_t headroom;
    } samples[] = {
        {"ui", s_ui_event_task, UINT32_MAX},
        {"discovery", s_discovery_event_task, UINT32_MAX},
        {"session", s_session_event_task, UINT32_MAX},
        {"storage", s_persistence_task, UINT32_MAX},
        {"env_ui", s_environment_event_task, UINT32_MAX},
        {"lvgl", nullptr, panel_platform_task_stack_headroom_bytes()},
        {"wifi", nullptr, panel_wifi_task_stack_headroom_bytes()},
        {"sensor", nullptr,
         panel_environment_task_stack_headroom_bytes()},
        {"mdns", nullptr, easyiot_discovery_task_stack_headroom_bytes()},
    };
    diagnostics->internal_task_min_headroom_bytes = UINT32_MAX;
    for (auto &sample : samples) {
        if (sample.handle)
            sample.headroom = static_cast<uint32_t>(
                uxTaskGetStackHighWaterMark(sample.handle));
        if (sample.headroom == UINT32_MAX) continue;
        diagnostics->internal_task_stack_headroom_bytes += sample.headroom;
        ++diagnostics->internal_task_count;
        if (sample.headroom < diagnostics->internal_task_min_headroom_bytes) {
            diagnostics->internal_task_min_headroom_bytes = sample.headroom;
            std::strncpy(diagnostics->internal_task_min_name, sample.name,
                         sizeof(diagnostics->internal_task_min_name) - 1);
        }
    }
    if (diagnostics->internal_task_count == 0)
        diagnostics->internal_task_min_headroom_bytes = 0;
    static bool warned_low_stack = false;
    const bool low_stack = diagnostics->internal_task_count &&
        diagnostics->internal_task_min_headroom_bytes < 1024U;
    if (low_stack && !warned_low_stack) {
        ESP_LOGW(kTag,
                 "Measured task stack below 1024-byte safety floor");
        for (const auto &sample : samples) {
            if (sample.headroom != UINT32_MAX)
                ESP_LOGW(kTag, "Task stack headroom: %s=%lu B",
                         sample.name, (unsigned long)sample.headroom);
        }
    }
    warned_low_stack = low_stack;
    diagnostics->active_sessions = easyiot_session_active_count();
    panel_wifi_diagnostics_t wifi{};
    panel_wifi_get_diagnostics(&wifi);
    diagnostics->wifi_state = wifi.state;
    diagnostics->wifi_reconnect_count = wifi.reconnect_count;
    diagnostics->wifi_last_issue = wifi.last_issue;
    diagnostics->wifi_saved_network_count = wifi.saved_network_count;
    easyiot_session_diagnostics_t local{};
    easyiot_session_get_diagnostics(&local);
    diagnostics->local_reconnect_count = local.reconnect_count;
    diagnostics->local_busy_recovery_count = local.busy_recovery_count;
    diagnostics->local_last_issue = local.last_issue;
    panel_environment_diagnostics_t environment{};
    panel_environment_get_diagnostics(&environment);
    diagnostics->environment_link_state = environment.state;
    diagnostics->environment_fresh_kind_count =
        environment.fresh_kind_count;
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    diagnostics->saved_devices = s_device_registry.count;
    diagnostics->dashboard_controls = s_dashboard_registry.count;
    xSemaphoreGive(s_device_registry_mutex);
#ifdef CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS
    diagnostics->verbose_enabled =
        CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS != 0;
#endif
}

bool connect_requested(const char *ssid, const char *password, void *)
{
    return panel_wifi_request_connect(ssid, password) == ESP_OK;
}

void forget_requested(uint64_t network_id, void *)
{
    const esp_err_t result = panel_wifi_forget(network_id);
    if (result != ESP_OK) {
        panel_ui_show_wifi_request_error(result == ESP_ERR_INVALID_STATE ?
            "Connection changed. Open Wi-Fi settings again." : "Forget request queue is full");
    }
}

void ui_event_task(void *)
{
    panel_wifi_event_t event{};
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t active_dashboard;
    bool showing_devices = false;
    bool showing_wifi_setup = false;
    bool have_wifi_state = false;
    for (;;) {
        const bool received = panel_wifi_receive(&event, pdMS_TO_TICKS(250));
        if (s_diagnostics_pending.exchange(false, std::memory_order_relaxed)) {
            panel_ui_diagnostics_t snapshot{};
            collect_diagnostics(&snapshot);
            panel_platform_lock();
            panel_ui_apply_diagnostics(&snapshot);
            panel_platform_unlock();
        }
        const bool at_startup = !showing_devices && !showing_wifi_setup;
        bool open_setup = false;
        panel_startup_stage_t stage = PANEL_STARTUP_SESSION_READY;
        if (at_startup) {
            if (received) have_wifi_state = true;
            const uint32_t elapsed_ms = (esp_timer_get_time() - s_services_ready_us) / 1000;
            stage = panel_startup_network_stage(have_wifi_state, event.state, elapsed_ms);
            open_setup = stage == PANEL_STARTUP_OPEN_SETUP;
            if (!open_setup && stage != PANEL_STARTUP_OPEN_HOME) {
                panel_platform_lock();
                panel_ui_apply_startup_stage(stage);
                panel_platform_unlock();
                continue;
            }
            if (!have_wifi_state || event.state == PANEL_WIFI_SCANNING ||
                event.state == PANEL_WIFI_CONNECTING || event.state == PANEL_WIFI_RECONNECTING) {
                event.state = PANEL_WIFI_RECONNECTING;
                std::strncpy(event.detail, "Still connecting; settings are available",
                             sizeof(event.detail) - 1);
            }
        } else {
            if (!received) continue;
            open_setup = event.state == PANEL_WIFI_UNCONFIGURED ||
                         event.state == PANEL_WIFI_AUTH_FAILED ||
                         event.state == PANEL_WIFI_FAILED;
        }
        bool dashboard_selected = false;
        bool dashboard_profile_changed = false;
        std::memset(&active_dashboard, 0, sizeof(active_dashboard));
        if (event.state == PANEL_WIFI_ONLINE) {
            dashboard_profile_changed =
                activate_dashboard_profile(event.network_id,
                                             &active_dashboard);
            dashboard_selected = active_dashboard.count > 0;
        }
        panel_platform_lock();
        if (dashboard_profile_changed) {
            panel_ui_set_dashboard_available(dashboard_selected);
            (void)panel_ui_restore_dashboard_cache(&active_dashboard);
        }
        if (at_startup) panel_ui_apply_startup_stage(stage);
        panel_wifi_view_t destination = PANEL_WIFI_VIEW_KEEP;
        if (event.state == PANEL_WIFI_ONLINE &&
            (!showing_devices || dashboard_profile_changed)) {
            destination = PANEL_WIFI_VIEW_HOME;
            showing_devices = true;
            showing_wifi_setup = false;
        } else if (open_setup && !showing_wifi_setup) {
            destination = PANEL_WIFI_VIEW_SETUP;
            showing_wifi_setup = true;
            showing_devices = false;
        }
        panel_ui_apply_wifi_event(&event, destination);
        panel_platform_unlock();
        if (at_startup)
            ESP_LOGI(kTag, "Startup opened %s at %lu ms",
                     showing_devices ? "Home" : "Wi-Fi setup",
                     (unsigned long)(esp_timer_get_time() / 1000));

        if (event.state == PANEL_WIFI_ONLINE) {
            if (dashboard_profile_changed) release_saved_sessions();
            device_scan_requested(nullptr);
            restore_saved_dashboard_sessions();
        }
    }
}


void discovery_event_task(void *)
{
    // The queue payload is intentionally bounded but large. This task is the
    // sole consumer, so static ownership avoids a multi-kilobyte stack frame.
    static EXT_RAM_BSS_ATTR easyiot_discovery_event_t event;
    for (;;) {
        if (!easyiot_discovery_receive(&event, portMAX_DELAY)) {
            continue;
        }
        // Discovery is also a recovery signal. Re-authenticate a changed
        // saved endpoint outside LVGL and persist it only after /config proves
        // the same hardware identity.
        if (event.network_id != panel_wifi_active_network_id()) continue;
        reconcile_discovered_endpoints(&event);
        panel_platform_lock();
        panel_ui_apply_discovery_event(&event);
        panel_platform_unlock();
    }
}

void session_event_task(void *)
{
    easyiot_session_event_t event;
    // This task is the only consumer. Keep the large bounded config model out
    // of its stack and copy it before taking the LVGL lock.
    static EXT_RAM_BSS_ATTR easyiot_config_t config;
    static EXT_RAM_BSS_ATTR easyiot_session_request_t active_request;
    static EXT_RAM_BSS_ATTR panel_device_credentials_t credentials;
    static EXT_RAM_BSS_ATTR panel_device_registry_t refreshed;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t dashboard_snapshot;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t dashboard_cache_update;
    static EXT_RAM_BSS_ATTR panel_dashboard_registry_t dashboard_active_update;
    static int64_t last_endpoint_recovery_scan_us;
    for (;;) {
        if (!easyiot_session_receive(&event, portMAX_DELAY)) continue;
#ifdef CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS
        trace_confirmed_actuator(event);
#endif
        if (easyiot_session_state_needs_discovery(event.state)) {
            const int64_t now = esp_timer_get_time();
            if (last_endpoint_recovery_scan_us == 0 ||
                now - last_endpoint_recovery_scan_us >=
                    kEndpointRecoveryScanIntervalUs) {
                if (easyiot_discovery_request(panel_wifi_active_network_id()) == ESP_OK)
                    last_endpoint_recovery_scan_us = now;
            }
        }
        size_t dashboard_feature_count = 0;
        easyiot_session_event_t rendered_event = event;
        const bool metadata_refresh =
            event.state == EASYIOT_SESSION_CONFIG_REFRESHED;
        const bool config_snapshot =
            event.state == EASYIOT_SESSION_CONFIG_READY || metadata_refresh;
        const bool restored = event.state == EASYIOT_SESSION_CONFIG_READY &&
                              event.automatic_restore;
        bool config_loaded = false;
        uint64_t snapshot_network_id = 0;
        bool configured = false;
        bool dashboard_profile_saved = false;
        if (config_snapshot) {
            if (easyiot_session_copy_config(event.hardware_id, &config) ==
                ESP_OK) {
                config_loaded = true;
                if (!metadata_refresh) {
                    secure_zero(&active_request, sizeof(active_request));
                    if (easyiot_session_copy_active_request(
                            event.hardware_id, &active_request) == ESP_OK) {
                        secure_zero(&credentials, sizeof(credentials));
                        std::strncpy(credentials.hardware_id, config.chip_id,
                                     sizeof(credentials.hardware_id) - 1);
                        std::strncpy(credentials.display_name, config.node_id,
                                     sizeof(credentials.display_name) - 1);
                        std::strncpy(credentials.host, active_request.host,
                                     sizeof(credentials.host) - 1);
                        std::strncpy(credentials.firmware,
                                     active_request.advertised_firmware,
                                     sizeof(credentials.firmware) - 1);
                        credentials.port = active_request.port;
                        std::strncpy(credentials.username,
                                     active_request.username,
                                     sizeof(credentials.username) - 1);
                        std::strncpy(credentials.password,
                                     active_request.password,
                                     sizeof(credentials.password) - 1);
                        xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
                        const esp_err_t saved =
                            panel_storage_save_device(&credentials);
                        if (saved == ESP_OK) {
                            secure_zero(&refreshed, sizeof(refreshed));
                            const esp_err_t loaded =
                                panel_storage_load_devices(&refreshed);
                            if (loaded == ESP_OK) {
                                s_device_registry = refreshed;
                                secure_zero(&refreshed, sizeof(refreshed));
                            } else {
                                ESP_LOGE(kTag,
                                         "Reloading saved device registry failed: %s",
                                         esp_err_to_name(loaded));
                            }
                        } else {
                            ESP_LOGE(kTag,
                                     "Saving local device credentials failed: %s",
                                     esp_err_to_name(saved));
                        }
                        xSemaphoreGive(s_device_registry_mutex);
                        secure_zero(&credentials, sizeof(credentials));
                        secure_zero(&active_request, sizeof(active_request));
                    }
                }
                // Filter the worker-owned snapshot in place. The nine-slot limit
                // applies after the user selects from the full feature catalog.
                dashboard_feature_count = dashboard_collect_supported_features(
                    config.features, config.feature_count, config.features, EASYIOT_FEATURE_MAX);
            }
            if (!metadata_refresh && dashboard_feature_count == 0) {
                rendered_event.state = EASYIOT_SESSION_UNSUPPORTED_FEATURES;
                std::strncpy(rendered_event.detail,
                             "No supported dashboard feature returned",
                             sizeof(rendered_event.detail) - 1);
            }
        }
        if (config_loaded) {
            bool profile_changed = false;
            xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
            panel_dashboard_profile_store_t *working_profiles =
                s_dashboard_profiles;
            if (s_dashboard_network_id) {
                bool claimed = false;
                const panel_dashboard_update_result_t claim =
                    panel_dashboard_profile_claim_device(
                        s_dashboard_profiles, s_dashboard_network_id,
                        event.hardware_id, s_profile_claim, &claimed);
                if (claim == PANEL_DASHBOARD_UPDATE_OK && claimed) {
                    working_profiles = s_profile_claim;
                    profile_changed = true;
                } else if (claim == PANEL_DASHBOARD_UPDATE_CAPACITY) {
                    ESP_LOGW(kTag,
                             "Legacy dashboard entries exceed this network profile capacity");
                } else if (claim != PANEL_DASHBOARD_UPDATE_OK) {
                    ESP_LOGE(kTag,
                             "Assigning legacy dashboard entries failed");
                }

                bool cache_changed = false;
                if (!panel_dashboard_profile_get(
                        working_profiles, s_dashboard_network_id,
                        &dashboard_active_update) ||
                    !panel_dashboard_refresh_presentations(
                        &dashboard_active_update, event.hardware_id,
                        config.features,
                        dashboard_feature_count, &dashboard_cache_update,
                        &cache_changed)) {
                    ESP_LOGE(kTag,
                             "Refreshing dashboard presentation cache failed");
                } else if (cache_changed) {
                    const panel_dashboard_update_result_t cached =
                        panel_dashboard_profile_set(
                            working_profiles, s_dashboard_network_id,
                            &dashboard_cache_update, s_profile_cache);
                    if (cached == PANEL_DASHBOARD_UPDATE_OK) {
                        working_profiles = s_profile_cache;
                        profile_changed = true;
                    } else {
                        ESP_LOGE(kTag,
                                 "Updating dashboard presentation profile failed");
                    }
                }
            }
            if (profile_changed) {
                const esp_err_t saved = panel_storage_save_dashboard_profiles(
                    working_profiles);
                if (saved == ESP_OK) {
                    *s_dashboard_profiles = *working_profiles;
                    (void)panel_dashboard_profile_get(
                        s_dashboard_profiles, s_dashboard_network_id,
                        &s_dashboard_registry);
                    dashboard_profile_saved = true;
                } else {
                    ESP_LOGE(kTag,
                             "Saving dashboard profile update failed: %s",
                             esp_err_to_name(saved));
                }
            }
            snapshot_network_id = s_dashboard_network_id;
            dashboard_snapshot = s_dashboard_registry;
            configured = dashboard_has_device(dashboard_snapshot,
                                              event.hardware_id);
            xSemaphoreGive(s_device_registry_mutex);
            std::memset(&dashboard_cache_update, 0,
                        sizeof(dashboard_cache_update));
            std::memset(&dashboard_active_update, 0,
                        sizeof(dashboard_active_update));
            std::memset(s_profile_claim, 0, sizeof(*s_profile_claim));
            std::memset(s_profile_cache, 0, sizeof(*s_profile_cache));
        }
        panel_platform_lock();
        if (config_loaded) refresh_board_update();
        panel_ui_apply_session_event(&rendered_event);
        if (config_loaded && panel_ui_uses_network(snapshot_network_id)) {
            const bool foreground_feature_selection =
                panel_ui_config_opens_feature_selection(
                    metadata_refresh, restored, dashboard_feature_count);
            if (dashboard_profile_saved)
                panel_ui_set_dashboard_available(
                    dashboard_snapshot.count > 0);
            if (configured) {
                easyiot_feature_t chosen[PANEL_UI_DASHBOARD_CONTROL_MAX]{};
                size_t chosen_count = 0;
                for (size_t item = 0; item < dashboard_snapshot.count;
                     ++item) {
                    if (std::strcmp(
                            dashboard_snapshot.items[item].hardware_id,
                            event.hardware_id) != 0)
                        continue;
                    for (size_t feature = 0;
                         feature < dashboard_feature_count; ++feature)
                        if (std::strcmp(
                                dashboard_snapshot.items[item].stable_id,
                                config.features[feature].id) == 0 &&
                            chosen_count < PANEL_UI_DASHBOARD_CONTROL_MAX)
                            chosen[chosen_count++] =
                                config.features[feature];
                }
                // Restored/background sessions may refresh the dashboard model,
                // but must not pull the user out of an active setup or settings
                // screen. Only an explicit foreground login may navigate.
                if (metadata_refresh || restored ||
                    foreground_feature_selection)
                    panel_ui_refresh_dashboard(event.hardware_id, chosen,
                                               chosen_count);
                else
                    panel_ui_merge_dashboard(event.hardware_id, chosen,
                                             chosen_count);
            }
            if (foreground_feature_selection) {
                size_t other_controls = 0;
                for (size_t item = 0; item < dashboard_snapshot.count;
                     ++item)
                    if (std::strcmp(
                            dashboard_snapshot.items[item].hardware_id,
                            event.hardware_id) != 0)
                        ++other_controls;
                const size_t selection_limit =
                    other_controls < PANEL_UI_DASHBOARD_CONTROL_MAX
                        ? PANEL_UI_DASHBOARD_CONTROL_MAX - other_controls
                        : 0;
                panel_ui_show_device_features(event.hardware_id, config.node_id,
                                              config.features,
                                              dashboard_feature_count,
                                              configured, selection_limit);
            }
            std::memset(&dashboard_snapshot, 0, sizeof(dashboard_snapshot));
        }
        panel_platform_unlock();
    }
}

void environment_event_task(void *)
{
    panel_environment_event_t event{};
    for (;;) {
        if (!panel_environment_receive(&event, portMAX_DELAY)) continue;
        panel_platform_lock();
        panel_ui_apply_environment_event(&event);
        panel_platform_unlock();
    }
}
}  // namespace

extern "C" void panel_controller_start(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(kTag,
             "Onofre EasyIot Panel v%s | ESP32-S3 | diagnostics %s",
             app->version,
#ifdef CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS
             "VERBOSE (redacted)"
#else
             "SAFE"
#endif
    );
    esp_timer_handle_t ota_boot_deadline = nullptr;
    ESP_ERROR_CHECK(panel_ota_boot_begin(&ota_boot_deadline));
    ESP_LOGI(kTag, "Starting local Wi-Fi setup");
    ESP_ERROR_CHECK(panel_platform_init());
    s_dashboard_profile_buffers =
        static_cast<panel_dashboard_profile_store_t *>(heap_caps_calloc(
            kDashboardProfileBufferCount,
            sizeof(panel_dashboard_profile_store_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    ESP_ERROR_CHECK(s_dashboard_profile_buffers ? ESP_OK : ESP_ERR_NO_MEM);
    s_dashboard_profiles = &s_dashboard_profile_buffers[0];
    s_profile_previous = &s_dashboard_profile_buffers[1];
    s_profile_updated = &s_dashboard_profile_buffers[2];
    s_profile_claim = &s_dashboard_profile_buffers[3];
    s_profile_cache = &s_dashboard_profile_buffers[4];
    s_release_transport = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_release_transport ? ESP_OK : ESP_ERR_NO_MEM);
    s_device_registry_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_device_registry_mutex ? ESP_OK : ESP_ERR_NO_MEM);
    s_persistence_commands =
        xQueueCreate(2, sizeof(dashboard_persist_command_t));
    ESP_ERROR_CHECK(s_persistence_commands ? ESP_OK : ESP_ERR_NO_MEM);
    s_appearance_commands = xQueueCreate(2, sizeof(panel_color_scheme_t));
    ESP_ERROR_CHECK(s_appearance_commands ? ESP_OK : ESP_ERR_NO_MEM);
    s_display_settings_commands =
        xQueueCreate(2, sizeof(panel_display_settings_t));
    ESP_ERROR_CHECK(s_display_settings_commands ? ESP_OK : ESP_ERR_NO_MEM);
    s_timezone_commands = xQueueCreate(2, sizeof(panel_timezone_t));
    ESP_ERROR_CHECK(s_timezone_commands ? ESP_OK : ESP_ERR_NO_MEM);

    const panel_ui_actions_t actions = {
        .scan_requested = scan_requested,
        .device_scan_requested = device_scan_requested,
        .saved_device_login_requested = saved_device_login_requested,
        .device_summary_requested = device_summary_requested,
        .saved_devices_requested = saved_devices_requested,
        .saved_device_remove_requested = saved_device_remove_requested,
        .device_login_requested = device_login_requested,
        .device_session_release_requested = device_session_release_requested,
        .device_control_requested = device_control_requested,
        .dashboard_selection_saved = dashboard_selection_saved,
        .dashboard_order_saved = dashboard_order_saved,
        .diagnostics_requested = diagnostics_requested,
        .board_release_requested = board_release_requested,
        .refresh_board_releases = refresh_board_releases,
        .prepare_saved_board_check = prepare_saved_board_check,
        .check_board_release = check_board_release,
        .discovered_board_update_available = discovered_board_update_available,
        .board_update_requested = board_update_requested,
        .board_update_status = board_update_status,
        .release_check_requested = release_check_requested,
        .install_release = install_release,
        .color_scheme_requested = color_scheme_requested,
        .display_settings_requested = display_settings_requested,
        .timezone_requested = timezone_requested,
        .connect_requested = connect_requested,
        .forget_requested = forget_requested,
        .context = nullptr,
    };
    ESP_ERROR_CHECK(panel_storage_init(!ota_boot_deadline));
    panel_color_scheme_t color_scheme = PANEL_COLOR_SCHEME_DARK;
    bool color_scheme_found = false;
    const esp_err_t color_scheme_loaded = panel_storage_load_color_scheme(
        &color_scheme, &color_scheme_found);
    if (color_scheme_loaded != ESP_OK) {
        ESP_LOGE(kTag, "Loading appearance preference failed: %s",
                 esp_err_to_name(color_scheme_loaded));
        color_scheme = PANEL_COLOR_SCHEME_DARK;
    }
    panel_platform_lock();
    panel_ui_set_color_scheme(color_scheme_found
                                  ? color_scheme
                                  : PANEL_COLOR_SCHEME_DARK);
    panel_ui_set_actions(&actions);
    panel_ui_create_startup(esp_app_get_description()->version);
    panel_ui_apply_startup_stage(PANEL_STARTUP_DISPLAY_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(panel_environment_init());
    ESP_ERROR_CHECK(panel_wifi_init());
    if (!ota_boot_deadline) panel_wifi_start_processing();
    panel_display_settings_t display_settings{};
    bool display_settings_found = false;
    const esp_err_t display_settings_loaded =
        panel_storage_load_display_settings(&display_settings,
                                           &display_settings_found);
    if (display_settings_loaded != ESP_OK) {
        ESP_LOGE(kTag, "Loading display preference failed: %s",
                 esp_err_to_name(display_settings_loaded));
        display_settings = {};
    }
    if (!display_settings_found)
        display_settings = {};
    if (display_settings_found && display_settings_loaded == ESP_OK)
        ESP_LOGI(kTag, "Saved idle timers: screen %lu s, Home %lu s",
                 (unsigned long)panel_display_timeout_seconds(display_settings.screen),
                 (unsigned long)panel_menu_timeout_seconds(display_settings.menu));
    ESP_ERROR_CHECK(panel_platform_set_display_timeout(display_settings.screen));
    panel_platform_lock();
    panel_ui_set_display_settings(display_settings);
    panel_platform_unlock();
    panel_timezone_t timezone = PANEL_TIMEZONE_UTC;
    bool timezone_found = false;
    const esp_err_t timezone_loaded =
        panel_storage_load_timezone(&timezone, &timezone_found);
    if (timezone_loaded != ESP_OK) {
        ESP_LOGE(kTag, "Loading time-zone preference failed: %s",
                 esp_err_to_name(timezone_loaded));
        timezone = PANEL_TIMEZONE_UTC;
    }
    if (!timezone_found) timezone = PANEL_TIMEZONE_UTC;
    const esp_err_t time_initialized = panel_time_init(timezone);
    if (time_initialized != ESP_OK)
        ESP_LOGW(kTag, "Optional network clock unavailable: %s",
                 esp_err_to_name(time_initialized));
    panel_platform_lock();
    panel_ui_set_timezone(timezone);
    panel_platform_unlock();
    const esp_err_t devices_loaded =
        panel_storage_load_devices(&s_device_registry);
    if (devices_loaded != ESP_OK) {
        secure_zero(&s_device_registry, sizeof(s_device_registry));
        ESP_LOGE(kTag, "Loading saved local devices failed: %s",
                 esp_err_to_name(devices_loaded));
    }
    const esp_err_t dashboard_loaded =
        panel_storage_load_dashboard_profiles(s_dashboard_profiles);
    if (dashboard_loaded != ESP_OK) {
        std::memset(s_dashboard_profiles, 0,
                    sizeof(*s_dashboard_profiles));
        std::memset(&s_dashboard_registry, 0, sizeof(s_dashboard_registry));
        ESP_LOGE(kTag, "Loading dashboard selection failed: %s",
                 esp_err_to_name(dashboard_loaded));
    }
    if (ota_boot_deadline) {
        ESP_ERROR_CHECK(color_scheme_loaded);
        ESP_ERROR_CHECK(display_settings_loaded);
        ESP_ERROR_CHECK(timezone_loaded);
        ESP_ERROR_CHECK(devices_loaded);
        ESP_ERROR_CHECK(dashboard_loaded);
    } else if (devices_loaded == ESP_OK && dashboard_loaded == ESP_OK) {
        recover_pending_saved_device_removal();
    }
    panel_platform_lock();
    // The active dashboard is selected only after Wi-Fi provides its private
    // network identity. Never render a mixed legacy registry at startup.
    panel_ui_set_dashboard_available(false);
    (void)panel_ui_restore_dashboard_cache(&s_dashboard_registry);
    panel_ui_apply_startup_stage(PANEL_STARTUP_WIFI_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(easyiot_discovery_init());
    panel_platform_lock();
    panel_ui_apply_startup_stage(PANEL_STARTUP_DISCOVERY_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(easyiot_session_init());
    panel_platform_lock();
    panel_ui_apply_startup_stage(PANEL_STARTUP_SESSION_READY);
    panel_platform_unlock();
    s_services_ready_us = esp_timer_get_time();

    // Physical Diagnostics measured only 244 bytes of lifetime headroom after
    // normal dashboard/settings work. Keep this event bridge internal and give
    // it a bounded margin for the heaviest LVGL event application path.
    const BaseType_t created =
        xTaskCreate(ui_event_task, "ui_events", 6144, nullptr, 4,
                    &s_ui_event_task);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t discovery_created =
        xTaskCreate(discovery_event_task, "discovery_ui", 6144, nullptr, 4,
                    &s_discovery_event_task);
    ESP_ERROR_CHECK(discovery_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    // Normal multi-device/settings use measured only 292 bytes free. This task
    // is a controller/UI bridge and remains internal with a bounded 2 KiB
    // increase; the runtime internal-heap reserve still stays above 64 KiB.
    const BaseType_t session_created =
        xTaskCreate(session_event_task, "session_ui", 8192, nullptr, 4,
                    &s_session_event_task);
    ESP_ERROR_CHECK(session_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    // NVS writes may disable the external-memory cache, so this task must keep
    // an internal stack. Hardware diagnostics measured only 24 bytes of
    // lifetime headroom at 4096 after dashboard/profile work; retain a real
    // safety margin instead of risking an intermittent storage-time overflow.
    const BaseType_t persistence_created =
        xTaskCreate(persistence_task, "panel_storage", 7168, nullptr, 3,
                    &s_persistence_task);
    ESP_ERROR_CHECK(persistence_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t environment_created =
        xTaskCreate(environment_event_task, "environment_ui", 3072, nullptr,
                    4, &s_environment_event_task);
    ESP_ERROR_CHECK(environment_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    if (ota_boot_deadline) {
        ESP_ERROR_CHECK(panel_platform_verify_display_refresh(1000));
        ESP_ERROR_CHECK(panel_ota_boot_confirm(ota_boot_deadline));
        recover_pending_saved_device_removal();
        panel_wifi_start_processing();
    }
    ESP_LOGI(kTag, "Panel UI tasks ready");
}
