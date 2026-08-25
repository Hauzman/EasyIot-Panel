#include <cstring>

#include "esp_err.h"
#include "esp_app_desc.h"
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
#include "panel_ui.h"
#include "panel_wifi.h"
#include "easyiot_discovery.h"
#include "easyiot_session.h"
#include "panel_controller.h"

namespace {
constexpr char kTag[] = "easyiot_panel";
static panel_device_registry_t s_device_registry{};
static panel_dashboard_registry_t s_dashboard_registry{};
static SemaphoreHandle_t s_device_registry_mutex;
static QueueHandle_t s_persistence_commands;
static int64_t s_startup_minimum_end_us;
static int64_t s_startup_connection_deadline_us;

struct dashboard_persist_command_t {
    panel_dashboard_registry_t previous;
    panel_dashboard_registry_t updated;
    panel_device_credentials_t device;
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    easyiot_feature_t features[PANEL_UI_DASHBOARD_CONTROL_MAX];
    size_t feature_count;
};

void show_request_error(const char *detail)
{
    panel_wifi_event_t event{};
    event.state = PANEL_WIFI_FAILED;
    std::strncpy(event.detail, detail, sizeof(event.detail) - 1);
    panel_ui_apply_wifi_event(&event);
}

void scan_requested(void *)
{
    if (panel_wifi_request_scan() != ESP_OK) {
        show_request_error("Scan request queue is full");
    }
}

void device_scan_requested(void *)
{
    const esp_err_t result = easyiot_discovery_request();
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

bool request_device_session(const easyiot_discovered_device_t *device,
                            const char *username, const char *password)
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
    }
    if (username)
        std::strncpy(request.username, username, sizeof(request.username) - 1);
    if (password)
        std::strncpy(request.password, password, sizeof(request.password) - 1);
    const esp_err_t result = easyiot_session_request_config(&request);
    secure_zero(request.password, sizeof(request.password));
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Device authentication request rejected: %s",
                 esp_err_to_name(result));
        easyiot_session_event_t event{};
        event.state = EASYIOT_SESSION_PROTOCOL_ERROR;
        std::strncpy(event.detail, "Authentication request was rejected",
                     sizeof(event.detail) - 1);
        panel_ui_apply_session_event(&event);
        return false;
    }
    return true;
}

bool saved_device_login_requested(const easyiot_discovered_device_t *device,
                                  void *)
{
    if (!device || !device->hardware_id[0] || !s_device_registry_mutex)
        return false;
    // Selecting an already active board is a local navigation request. Reuse
    // its authenticated config instead of opening a duplicate HTTP/SSE session
    // or asking for credentials again.
    if (easyiot_session_request_cached_config(device->hardware_id) == ESP_OK)
        return true;
    panel_device_credentials_t credentials{};
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    for (size_t index = 0; index < s_device_registry.count; ++index) {
        if (std::strcmp(s_device_registry.devices[index].hardware_id,
                        device->hardware_id) == 0) {
            credentials = s_device_registry.devices[index];
            break;
        }
    }
    xSemaphoreGive(s_device_registry_mutex);
    if (!credentials.hardware_id[0]) return false;
    const bool queued = request_device_session(
        device, credentials.username, credentials.password);
    secure_zero(&credentials, sizeof(credentials));
    return queued;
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
    summary->dashboard_configured = stored.dashboard_configured;
    summary->dashboard_control_count = stored.dashboard_control_count;
    return saved;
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
    static panel_device_registry_t devices;
    static panel_dashboard_registry_t dashboard;
    secure_zero(&devices, sizeof(devices));
    std::memset(&dashboard, 0, sizeof(dashboard));
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    devices = s_device_registry;
    dashboard = s_dashboard_registry;
    xSemaphoreGive(s_device_registry_mutex);
    size_t queued_count = 0;
    for (size_t index = 0; index < devices.count &&
                           queued_count < EASYIOT_SESSION_ACTIVE_MAX;
         ++index) {
        const panel_device_credentials_t *saved = &devices.devices[index];
        if (!saved->dashboard_configured || !saved->host[0] || !saved->port)
            continue;
        bool selected = false;
        for (size_t item = 0; item < dashboard.count; ++item)
            if (std::strcmp(dashboard.items[item].hardware_id,
                            saved->hardware_id) == 0) {
                selected = true;
                break;
            }
        if (!selected) continue;
        easyiot_session_request_t request{};
        std::strncpy(request.host, saved->host, sizeof(request.host) - 1);
        request.port = saved->port;
        std::strncpy(request.advertised_hardware_id, saved->hardware_id,
                     sizeof(request.advertised_hardware_id) - 1);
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
}

void device_login_requested(const easyiot_discovered_device_t *device,
                            const char *username, const char *password, void *)
{
    (void)request_device_session(device, username, password);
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
    static dashboard_persist_command_t command;
    secure_zero(&command, sizeof(command));
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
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

void persistence_task(void *)
{
    static dashboard_persist_command_t command;
    for (;;) {
        if (xQueueReceive(s_persistence_commands, &command,
                          portMAX_DELAY) != pdTRUE)
            continue;
        // Serialize the complete NVS read-modify-write transaction with login
        // credential saves. Otherwise two individually valid saves can race and
        // the later writer can unknowingly restore an older device registry.
        xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
        esp_err_t result = panel_storage_save_dashboard(&command.updated);
        if (result == ESP_OK)
            result = panel_storage_save_device(&command.device);
        if (result != ESP_OK) {
            // Device and dashboard live in separate NVS namespaces. Restore the
            // previous dashboard registry if the second write failed so reboot
            // never observes a half-applied selection.
            (void)panel_storage_save_dashboard(&command.previous);
            ESP_LOGE(kTag, "Saving dashboard selection failed: %s",
                     esp_err_to_name(result));
        } else {
            s_dashboard_registry = command.updated;
            for (size_t index = 0; index < s_device_registry.count; ++index)
                if (std::strcmp(s_device_registry.devices[index].hardware_id,
                                command.hardware_id) == 0) {
                    s_device_registry.devices[index].dashboard_configured = true;
                    break;
                }
        }
        xSemaphoreGive(s_device_registry_mutex);
        if (result == ESP_OK && command.feature_count == 0) {
            const esp_err_t released =
                easyiot_session_release(command.hardware_id);
            if (released != ESP_OK && released != ESP_ERR_NOT_FOUND)
                ESP_LOGW(kTag, "Releasing removed dashboard session failed: %s",
                         esp_err_to_name(released));
        }
        panel_platform_lock();
        if (result == ESP_OK)
            panel_ui_set_dashboard_available(command.updated.count > 0);
        panel_ui_apply_dashboard_save_result(
            command.hardware_id, command.features, command.feature_count,
            result == ESP_OK,
            result == ESP_OK ? "Dashboard saved" : "Dashboard save failed");
        panel_platform_unlock();
        secure_zero(&command, sizeof(command));
    }
}

void diagnostics_requested(panel_ui_diagnostics_t *diagnostics, void *)
{
    if (!diagnostics) return;
    diagnostics->firmware_version = esp_app_get_description()->version;
    diagnostics->uptime_seconds =
        static_cast<uint32_t>(esp_timer_get_time() / 1000000ULL);
    diagnostics->free_heap_bytes = esp_get_free_heap_size();
    diagnostics->active_sessions = easyiot_session_active_count();
    xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
    diagnostics->saved_devices = s_device_registry.count;
    diagnostics->dashboard_controls = s_dashboard_registry.count;
    xSemaphoreGive(s_device_registry_mutex);
#ifdef CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS
    diagnostics->verbose_enabled =
        CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS != 0;
#endif
}

void connect_requested(const char *ssid, const char *password, void *)
{
    if (panel_wifi_request_connect(ssid, password) != ESP_OK) {
        show_request_error("Connect request was rejected");
    }
}

void forget_requested(void *)
{
    if (panel_wifi_forget() != ESP_OK) {
        show_request_error("Forget request queue is full");
    }
}

void ui_event_task(void *)
{
    panel_wifi_event_t event{};
    bool showing_devices = false;
    bool showing_wifi_setup = false;
    for (;;) {
        const bool received = panel_wifi_receive(&event, pdMS_TO_TICKS(250));
        const int64_t now = esp_timer_get_time();
        if (!received) {
            if (!showing_devices && !showing_wifi_setup &&
                now >= s_startup_connection_deadline_us) {
                panel_platform_lock();
                panel_ui_create_wifi_setup(nullptr);
                panel_wifi_event_t timeout{};
                timeout.state = PANEL_WIFI_RECONNECTING;
                std::strncpy(timeout.detail,
                             "Still connecting; settings are available",
                             sizeof(timeout.detail) - 1);
                panel_ui_apply_wifi_event(&timeout);
                panel_platform_unlock();
                showing_wifi_setup = true;
            }
            continue;
        }
        const bool needs_setup = event.state == PANEL_WIFI_UNCONFIGURED ||
                                 event.state == PANEL_WIFI_AUTH_FAILED ||
                                 event.state == PANEL_WIFI_FAILED;
        if (!showing_devices && !showing_wifi_setup && !needs_setup &&
            event.state != PANEL_WIFI_ONLINE &&
            now >= s_startup_connection_deadline_us) {
            panel_platform_lock();
            panel_ui_create_wifi_setup(nullptr);
            panel_ui_apply_wifi_event(&event);
            panel_platform_unlock();
            showing_wifi_setup = true;
            continue;
        }
        if ((event.state == PANEL_WIFI_ONLINE || needs_setup) &&
            now < s_startup_minimum_end_us)
            vTaskDelay(pdMS_TO_TICKS(
                (s_startup_minimum_end_us - now + 999) / 1000));
        panel_platform_lock();
        if (event.state == PANEL_WIFI_ONLINE && !showing_devices) {
            panel_ui_create_device_discovery(nullptr);
            showing_devices = true;
            showing_wifi_setup = false;
        } else if (needs_setup && !showing_wifi_setup) {
            panel_ui_create_wifi_setup(nullptr);
            showing_wifi_setup = true;
            showing_devices = false;
        }
        if (showing_devices || showing_wifi_setup)
            panel_ui_apply_wifi_event(&event);
        panel_platform_unlock();

        if (event.state == PANEL_WIFI_ONLINE) {
            device_scan_requested(nullptr);
            restore_saved_dashboard_sessions();
        }
    }
}


void discovery_event_task(void *)
{
    // The queue payload is intentionally bounded but large. This task is the
    // sole consumer, so static ownership avoids a multi-kilobyte stack frame.
    static easyiot_discovery_event_t event;
    for (;;) {
        if (!easyiot_discovery_receive(&event, portMAX_DELAY)) {
            continue;
        }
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
    static easyiot_config_t config;
    static easyiot_feature_t
        dashboard_features[PANEL_UI_DASHBOARD_CONTROL_MAX];
    static easyiot_session_request_t active_request;
    static panel_device_credentials_t credentials;
    static panel_device_registry_t refreshed;
    static panel_dashboard_registry_t dashboard_snapshot;
    for (;;) {
        if (!easyiot_session_receive(&event, portMAX_DELAY)) continue;
        std::memset(dashboard_features, 0, sizeof(dashboard_features));
        size_t dashboard_feature_count = 0;
        easyiot_session_event_t rendered_event = event;
        const bool metadata_refresh =
            event.state == EASYIOT_SESSION_CONFIG_REFRESHED;
        const bool config_snapshot =
            event.state == EASYIOT_SESSION_CONFIG_READY || metadata_refresh;
        const bool restored = event.state == EASYIOT_SESSION_CONFIG_READY &&
                              event.automatic_restore;
        bool config_loaded = false;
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
                for (size_t index = 0; index < config.feature_count; ++index) {
                    if (!dashboard_feature_supported(&config.features[index]))
                        continue;
                    if (dashboard_feature_count >=
                        PANEL_UI_DASHBOARD_CONTROL_MAX)
                        break;
                    dashboard_features[dashboard_feature_count++] =
                        config.features[index];
                }
            }
            if (!metadata_refresh && dashboard_feature_count == 0) {
                rendered_event.state = EASYIOT_SESSION_PROTOCOL_ERROR;
                std::strncpy(rendered_event.detail,
                             "No supported dashboard feature returned",
                             sizeof(rendered_event.detail) - 1);
            }
        }
        panel_platform_lock();
        panel_ui_apply_session_event(&rendered_event);
        if (config_loaded) {
            bool configured = false;
            xSemaphoreTake(s_device_registry_mutex, portMAX_DELAY);
            dashboard_snapshot = s_dashboard_registry;
            for (size_t index = 0; index < s_device_registry.count; ++index)
                if (std::strcmp(s_device_registry.devices[index].hardware_id,
                                event.hardware_id) == 0) {
                    configured = s_device_registry.devices[index]
                                     .dashboard_configured;
                    break;
                }
            xSemaphoreGive(s_device_registry_mutex);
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
                                dashboard_features[feature].id) == 0 &&
                            chosen_count < PANEL_UI_DASHBOARD_CONTROL_MAX)
                            chosen[chosen_count++] =
                                dashboard_features[feature];
                }
                if (metadata_refresh)
                    panel_ui_refresh_dashboard(event.hardware_id, chosen,
                                               chosen_count);
                else
                    panel_ui_merge_dashboard(event.hardware_id, chosen,
                                             chosen_count);
            }
            if (!metadata_refresh && !restored &&
                dashboard_feature_count > 0) {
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
                                              dashboard_features,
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
    ESP_LOGI(kTag, "Starting local Wi-Fi setup");
    ESP_ERROR_CHECK(panel_platform_init());
    s_device_registry_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_device_registry_mutex ? ESP_OK : ESP_ERR_NO_MEM);
    s_persistence_commands =
        xQueueCreate(2, sizeof(dashboard_persist_command_t));
    ESP_ERROR_CHECK(s_persistence_commands ? ESP_OK : ESP_ERR_NO_MEM);

    const panel_ui_actions_t actions = {
        .scan_requested = scan_requested,
        .device_scan_requested = device_scan_requested,
        .saved_device_login_requested = saved_device_login_requested,
        .device_summary_requested = device_summary_requested,
        .saved_devices_requested = saved_devices_requested,
        .device_login_requested = device_login_requested,
        .device_session_release_requested = device_session_release_requested,
        .device_control_requested = device_control_requested,
        .dashboard_selection_saved = dashboard_selection_saved,
        .diagnostics_requested = diagnostics_requested,
        .connect_requested = connect_requested,
        .forget_requested = forget_requested,
        .context = nullptr,
    };
    panel_platform_lock();
    panel_ui_set_actions(&actions);
    panel_ui_create_startup(esp_app_get_description()->version);
    panel_ui_apply_startup_stage(PANEL_STARTUP_DISPLAY_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(panel_environment_init());

    ESP_ERROR_CHECK(panel_wifi_init());
    const esp_err_t devices_loaded =
        panel_storage_load_devices(&s_device_registry);
    if (devices_loaded != ESP_OK) {
        secure_zero(&s_device_registry, sizeof(s_device_registry));
        ESP_LOGE(kTag, "Loading saved local devices failed: %s",
                 esp_err_to_name(devices_loaded));
    }
    const esp_err_t dashboard_loaded =
        panel_storage_load_dashboard(&s_dashboard_registry);
    if (dashboard_loaded != ESP_OK) {
        std::memset(&s_dashboard_registry, 0, sizeof(s_dashboard_registry));
        ESP_LOGE(kTag, "Loading dashboard selection failed: %s",
                 esp_err_to_name(dashboard_loaded));
    }
    panel_platform_lock();
    panel_ui_set_dashboard_available(s_dashboard_registry.count > 0);
    panel_ui_apply_startup_stage(PANEL_STARTUP_WIFI_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(easyiot_discovery_init());
    panel_platform_lock();
    panel_ui_apply_startup_stage(PANEL_STARTUP_DISCOVERY_READY);
    panel_platform_unlock();

    ESP_ERROR_CHECK(easyiot_session_init());
    panel_platform_lock();
    panel_ui_apply_startup_stage(PANEL_STARTUP_SESSION_READY);
    panel_ui_apply_startup_stage(PANEL_STARTUP_COMPLETE);
    panel_platform_unlock();
    const int64_t startup_complete_us = esp_timer_get_time();
    s_startup_minimum_end_us = startup_complete_us + 900000;
    s_startup_connection_deadline_us = startup_complete_us + 15000000;

    const BaseType_t created =
        xTaskCreate(ui_event_task, "ui_events", 4096, nullptr, 4, nullptr);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t discovery_created =
        xTaskCreate(discovery_event_task, "discovery_ui", 6144, nullptr, 4,
                    nullptr);
    ESP_ERROR_CHECK(discovery_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t session_created =
        xTaskCreate(session_event_task, "session_ui", 6144, nullptr, 4, nullptr);
    ESP_ERROR_CHECK(session_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t persistence_created =
        xTaskCreate(persistence_task, "panel_storage", 4096, nullptr, 3,
                    nullptr);
    ESP_ERROR_CHECK(persistence_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    const BaseType_t environment_created =
        xTaskCreate(environment_event_task, "environment_ui", 3072, nullptr,
                    4, nullptr);
    ESP_ERROR_CHECK(environment_created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_LOGI(kTag, "Panel UI tasks ready");
}
