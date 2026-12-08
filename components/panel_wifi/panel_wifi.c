#include "panel_wifi.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lwip/ip4_addr.h"
#include "panel_portal.h"
#include "wifi_policy.h"

enum {
    MANAGER_QUEUE_LENGTH = 16,
    EVENT_QUEUE_LENGTH = 6,
    // Saved-network startup can scan several visible APs before selecting the
    // strongest known network.  That path is deeper than the direct reconnect
    // path and overflowed the former 6 KiB stack on a real home-network boot.
    // Keep this task internal (Wi-Fi APIs may run while flash/cache state is
    // constrained) and provide a measured safety margin for both paths.
    MANAGER_TASK_STACK = 8192,
    PORTAL_TIMEOUT_MINUTES = 10,
};

typedef enum {
    MESSAGE_WIFI_STARTED,
    MESSAGE_WIFI_DISCONNECTED,
    MESSAGE_GOT_IP,
    MESSAGE_SCAN_DONE,
    MESSAGE_RETRY,
    MESSAGE_COMMAND_SCAN,
    MESSAGE_COMMAND_CONNECT,
    MESSAGE_COMMAND_FORGET,
    MESSAGE_PORTAL_TIMEOUT,
} manager_message_type_t;

typedef enum {
    DISCONNECT_INTENT_NONE,
    DISCONNECT_INTENT_CONNECT,
    DISCONNECT_INTENT_FORGET,
} disconnect_intent_t;

typedef struct {
    manager_message_type_t type;
    union {
        uint16_t disconnect_reason;
        esp_ip4_addr_t ip;
        uint32_t scan_generation;
        uint64_t expected_network_id;
        panel_wifi_credentials_t credentials;
    } data;
} manager_message_t;

static const char *TAG = "panel_wifi";
static TaskHandle_t s_manager_task;
static QueueHandle_t s_manager_queue;
static QueueHandle_t s_event_queue;
static esp_timer_handle_t s_retry_timer;
static esp_timer_handle_t s_portal_timer;
static panel_wifi_credentials_t s_credentials;
static panel_wifi_registry_t s_saved_networks;
static bool s_has_credentials;
static bool s_save_after_connect;
static bool s_selecting_saved_network;
static volatile uint32_t s_active_scan_generation;
static volatile uint32_t s_inflight_scan_generation;
static char s_rejected_ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
static disconnect_intent_t s_disconnect_intent;
static uint32_t s_reconnect_attempt;
static uint8_t s_auth_failure_count;
static panel_wifi_state_t s_state = PANEL_WIFI_UNCONFIGURED;
static panel_wifi_state_t s_state_before_scan = PANEL_WIFI_UNCONFIGURED;
static bool s_portal_active;
static bool s_portal_timed_out;
static volatile bool s_ignore_portal_scan_done;
static char s_portal_ssid[PANEL_WIFI_PORTAL_SSID_MAX + 1];
static char s_portal_code[PANEL_WIFI_PORTAL_CODE_MAX + 1];
static portMUX_TYPE s_diagnostics_mux = portMUX_INITIALIZER_UNLOCKED;
static uint64_t s_active_network_id;
static panel_wifi_diagnostics_t s_diagnostics = {
    .state = PANEL_WIFI_UNCONFIGURED,
    .last_issue = PANEL_WIFI_ISSUE_NONE,
};

static void schedule_reconnect(panel_wifi_issue_t issue);

static void record_issue(panel_wifi_issue_t issue, bool reconnect)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    s_diagnostics.last_issue = issue;
    if (reconnect && s_diagnostics.reconnect_count != UINT32_MAX)
        ++s_diagnostics.reconnect_count;
    portEXIT_CRITICAL(&s_diagnostics_mux);
}

static void record_saved_network_count(uint8_t count)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    s_diagnostics.saved_network_count = count;
    portEXIT_CRITICAL(&s_diagnostics_mux);
}

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length-- > 0) {
        *bytes++ = 0;
    }
}

static void publish_event(const panel_wifi_event_t *event)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    s_diagnostics.state = event->state;
    if (event->state != PANEL_WIFI_SCANNING)
        s_active_network_id = event->state == PANEL_WIFI_ONLINE ? event->network_id : 0;
    portEXIT_CRITICAL(&s_diagnostics_mux);
    if (xQueueSend(s_event_queue, event, 0) != pdTRUE) {
        panel_wifi_event_t discarded;
        (void)xQueueReceive(s_event_queue, &discarded, 0);
        if (xQueueSend(s_event_queue, event, 0) != pdTRUE) {
            ESP_LOGE(TAG, "Wi-Fi UI event queue remains full");
        }
    }
}

static void add_portal_info(panel_wifi_event_t *event)
{
    if (!event || !s_portal_active) return;
    event->portal_active = true;
    strlcpy(event->portal_ssid, s_portal_ssid,
            sizeof(event->portal_ssid));
    strlcpy(event->portal_code, s_portal_code,
            sizeof(event->portal_code));
}

static void add_network_identity(panel_wifi_event_t *event)
{
    if (!event || event->state != PANEL_WIFI_ONLINE) return;
    event->network_id = wifi_policy_network_id(s_credentials.ssid);
}

static void publish_state(panel_wifi_state_t state, const char *detail)
{
    s_state = state;
    panel_wifi_event_t event = {
        .state = state,
    };
    if (detail != NULL) {
        strlcpy(event.detail, detail, sizeof(event.detail));
    }
    add_network_identity(&event);
    add_portal_info(&event);
    publish_event(&event);
}

static void enqueue_from_callback(const manager_message_t *message)
{
    if (xQueueSend(s_manager_queue, message, 0) != pdTRUE) {
        ESP_LOGE(TAG, "Wi-Fi manager queue full; event type %d", message->type);
    }
}

static void wifi_event_handler(void *context, esp_event_base_t base,
                               int32_t id, void *data)
{
    (void)context;
    manager_message_t message = {0};

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        message.type = MESSAGE_WIFI_STARTED;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnected = data;
        message.type = MESSAGE_WIFI_DISCONNECTED;
        message.data.disconnect_reason = disconnected->reason;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        if (s_ignore_portal_scan_done) {
            s_ignore_portal_scan_done = false;
            return;
        }
        message.type = MESSAGE_SCAN_DONE;
        message.data.scan_generation = s_inflight_scan_generation;
    } else {
        return;
    }
    enqueue_from_callback(&message);
}

static void ip_event_handler(void *context, esp_event_base_t base,
                             int32_t id, void *data)
{
    (void)context;
    if (base != IP_EVENT || id != IP_EVENT_STA_GOT_IP) {
        return;
    }

    const ip_event_got_ip_t *got_ip = data;
    manager_message_t message = {
        .type = MESSAGE_GOT_IP,
        .data.ip = got_ip->ip_info.ip,
    };
    enqueue_from_callback(&message);
}

static void retry_timer_callback(void *context)
{
    (void)context;
    const manager_message_t message = {.type = MESSAGE_RETRY};
    enqueue_from_callback(&message);
}

static void portal_timer_callback(void *context)
{
    (void)context;
    const manager_message_t message = {.type = MESSAGE_PORTAL_TIMEOUT};
    enqueue_from_callback(&message);
}

static esp_err_t portal_submit(const char *ssid, const char *password,
                               void *context)
{
    (void)context;
    return panel_wifi_request_connect(ssid, password);
}

static void generate_portal_identity(void)
{
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    uint32_t random = esp_random();
    char suffix[5];
    for (size_t index = 0; index < sizeof(suffix) - 1; ++index) {
        suffix[index] = alphabet[random % (sizeof(alphabet) - 1)];
        random = (random >> 5) ^ esp_random();
    }
    suffix[sizeof(suffix) - 1] = '\0';
    snprintf(s_portal_ssid, sizeof(s_portal_ssid),
             "EasyIot-Panel-%s", suffix);
    for (size_t index = 0; index < PANEL_WIFI_PORTAL_CODE_MAX; ++index) {
        if ((index & 3U) == 0) random ^= esp_random();
        s_portal_code[index] =
            alphabet[random % (sizeof(alphabet) - 1)];
        random = (random >> 5) ^ (random << 13);
    }
    s_portal_code[PANEL_WIFI_PORTAL_CODE_MAX] = '\0';
}

static bool portal_network_exists(const panel_portal_config_t *config,
                                  const char *ssid)
{
    for (uint8_t index = 0; index < config->network_count; ++index) {
        if (strcmp(config->networks[index].ssid, ssid) == 0) return true;
    }
    return false;
}

static void collect_portal_networks(panel_portal_config_t *portal_config)
{
    const wifi_scan_config_t scan_config = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };
    s_ignore_portal_scan_done = true;
    esp_err_t result = esp_wifi_scan_start(&scan_config, true);
    if (result != ESP_OK) {
        s_ignore_portal_scan_done = false;
        ESP_LOGW(TAG, "Portal network scan unavailable: %s",
                 esp_err_to_name(result));
        return;
    }

    wifi_ap_record_t records[24];
    uint16_t count = 24;
    result = esp_wifi_scan_get_ap_records(&count, records);
    if (result != ESP_OK) {
        ESP_LOGW(TAG, "Portal scan results unavailable: %s",
                 esp_err_to_name(result));
        return;
    }
    for (uint16_t left = 0; left < count; ++left) {
        for (uint16_t right = left + 1; right < count; ++right) {
            if (records[right].rssi > records[left].rssi) {
                const wifi_ap_record_t temporary = records[left];
                records[left] = records[right];
                records[right] = temporary;
            }
        }
    }
    for (uint16_t index = 0;
         index < count &&
         portal_config->network_count < PANEL_PORTAL_NETWORK_MAX;
         ++index) {
        const char *ssid = (const char *)records[index].ssid;
        if (!ssid[0] || portal_network_exists(portal_config, ssid)) continue;
        panel_portal_network_t *network =
            &portal_config->networks[portal_config->network_count++];
        strlcpy(network->ssid, ssid, sizeof(network->ssid));
        network->rssi = records[index].rssi;
        network->secured = records[index].authmode != WIFI_AUTH_OPEN;
    }
}

static void stop_portal(void)
{
    if (!s_portal_active) return;
    (void)esp_timer_stop(s_portal_timer);
    panel_portal_stop();
    s_portal_active = false;
    secure_zero(s_portal_code, sizeof(s_portal_code));
    memset(s_portal_ssid, 0, sizeof(s_portal_ssid));
    const esp_err_t result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result != ESP_OK)
        ESP_LOGE(TAG, "Stopping phone setup AP failed: %s",
                 esp_err_to_name(result));
}

static esp_err_t start_portal(void)
{
    if (s_portal_active) return ESP_OK;
    generate_portal_identity();
    wifi_config_t ap_config = {0};
    strlcpy((char *)ap_config.ap.ssid, s_portal_ssid,
            sizeof(ap_config.ap.ssid));
    ap_config.ap.ssid_len = strlen(s_portal_ssid);
    strlcpy((char *)ap_config.ap.password, s_portal_code,
            sizeof(ap_config.ap.password));
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap_config.ap.max_connection = 2;
    ap_config.ap.channel = 1;

    esp_err_t result = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (result == ESP_OK)
        result = esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    secure_zero(&ap_config, sizeof(ap_config));
    if (result != ESP_OK) goto failed;

    esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    esp_netif_ip_info_t ip = {0};
    if (!ap || esp_netif_get_ip_info(ap, &ip) != ESP_OK || !ip.ip.addr) {
        result = ESP_ERR_INVALID_STATE;
        goto failed;
    }
    panel_portal_config_t portal_config = {
        .ap_ipv4 = ip.ip.addr,
        .ap_netmask = ip.netmask.addr,
        .submit = portal_submit,
    };
    collect_portal_networks(&portal_config);
    result = panel_portal_start(&portal_config);
    if (result != ESP_OK) goto failed;

    s_portal_active = true;
    result = esp_timer_start_once(
        s_portal_timer, PORTAL_TIMEOUT_MINUTES * 60ULL * 1000000ULL);
    if (result == ESP_OK) return ESP_OK;

failed:
    panel_portal_stop();
    s_portal_active = false;
    secure_zero(s_portal_code, sizeof(s_portal_code));
    memset(s_portal_ssid, 0, sizeof(s_portal_ssid));
    (void)esp_wifi_set_mode(WIFI_MODE_STA);
    return result;
}

static esp_err_t apply_credentials_and_connect(void)
{
    wifi_config_t config = {0};
    const size_t ssid_length = strnlen(s_credentials.ssid,
                                       sizeof(s_credentials.ssid));
    const size_t password_length = strnlen(s_credentials.password,
                                           sizeof(s_credentials.password));
    memcpy(config.sta.ssid, s_credentials.ssid, ssid_length);
    memcpy(config.sta.password, s_credentials.password, password_length);
    config.sta.threshold.authmode = WIFI_AUTH_OPEN;
    config.sta.pmf_cfg.capable = true;
    config.sta.pmf_cfg.required = false;

    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &config), TAG,
                        "Applying Wi-Fi configuration failed");
    secure_zero(&config, sizeof(config));
    return esp_wifi_connect();
}

static esp_err_t start_scan(void)
{
    // Treat repeated touchscreen requests as one scan. ESP-IDF returns an
    // error when a second scan is started while the first is active, which
    // previously made harmless repeated taps look like a failed scan.
    if (s_state == PANEL_WIFI_SCANNING) return ESP_OK;

    const wifi_scan_config_t config = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };
    if (s_state != PANEL_WIFI_SCANNING) {
        s_state_before_scan = s_state;
    }
    const uint32_t generation =
        wifi_policy_next_scan_generation(s_active_scan_generation);
    s_active_scan_generation = generation;
    s_inflight_scan_generation = generation;
    const esp_err_t result = esp_wifi_scan_start(&config, false);
    if (result == ESP_OK) {
        publish_state(PANEL_WIFI_SCANNING, "Searching for networks");
    } else {
        ESP_LOGE(TAG, "Wi-Fi scan start failed: %s", esp_err_to_name(result));
        record_issue(PANEL_WIFI_ISSUE_SCAN, false);
        publish_state(PANEL_WIFI_FAILED, "Network scan failed");
    }
    return result;
}

static bool access_point_exists(const panel_wifi_event_t *event,
                                const char *ssid)
{
    for (uint8_t index = 0; index < event->access_point_count; ++index) {
        if (strcmp(event->access_points[index].ssid, ssid) == 0) {
            return true;
        }
    }
    return false;
}

static const panel_wifi_credentials_t *saved_network_for_scan(
    const wifi_ap_record_t *records, uint16_t record_count)
{
    const char *visible_ssids[24] = {0};
    int8_t visible_rssi[24] = {0};
    for (uint16_t record = 0; record < record_count; ++record) {
        visible_ssids[record] = (const char *)records[record].ssid;
        visible_rssi[record] = records[record].rssi;
    }
    const int selected = panel_wifi_registry_select_visible(
        &s_saved_networks, visible_ssids, visible_rssi, record_count,
        s_rejected_ssid);
    return selected >= 0 ? &s_saved_networks.networks[selected] : NULL;
}

static void use_credentials(const panel_wifi_credentials_t *credentials)
{
    secure_zero(&s_credentials, sizeof(s_credentials));
    memcpy(&s_credentials, credentials, sizeof(s_credentials));
    s_has_credentials = true;
    s_reconnect_attempt = 0;
    s_auth_failure_count = 0;
}

static void connect_saved_network(
    const panel_wifi_credentials_t *credentials)
{
    use_credentials(credentials);
    s_save_after_connect = false;
    publish_state(PANEL_WIFI_CONNECTING, "Connecting");
    if (apply_credentials_and_connect() != ESP_OK) {
        // Automatic saved-network recovery must survive a transient driver
        // refusal just as it survives an asynchronous disconnect event.
        schedule_reconnect(PANEL_WIFI_ISSUE_CONNECT_START);
    }
}

static void begin_saved_network_selection(void)
{
    if (s_saved_networks.count == 0) {
        s_selecting_saved_network = false;
        esp_err_t portal = ESP_ERR_INVALID_STATE;
        if (!s_portal_timed_out) {
            portal = start_portal();
            if (portal != ESP_OK)
                record_issue(PANEL_WIFI_ISSUE_SETUP_PORTAL, false);
        }
        publish_state(PANEL_WIFI_UNCONFIGURED,
                      portal == ESP_OK
                          ? "Touchscreen or phone setup available"
                          : "Wi-Fi setup required");
        (void)start_scan();
        return;
    }

    s_selecting_saved_network = true;
    if (start_scan() == ESP_OK) return;

    // A transient scan-start failure must not strand a panel that still has a
    // valid credential. Fall back to the most recently saved network.
    s_selecting_saved_network = false;
    connect_saved_network(&s_saved_networks.networks[0]);
}

static void collect_scan_results(void)
{
    uint16_t record_count = 0;
    esp_err_t result = esp_wifi_scan_get_ap_num(&record_count);
    if (result != ESP_OK) {
        if (s_selecting_saved_network && s_saved_networks.count > 0) {
            s_selecting_saved_network = false;
            connect_saved_network(&s_saved_networks.networks[0]);
            return;
        }
        record_issue(PANEL_WIFI_ISSUE_SCAN, false);
        publish_state(PANEL_WIFI_FAILED, "Reading scan results failed");
        return;
    }

    wifi_ap_record_t records[24];
    uint16_t requested_count = record_count > 24 ? 24 : record_count;
    result = esp_wifi_scan_get_ap_records(&requested_count, records);
    if (result != ESP_OK) {
        if (s_selecting_saved_network && s_saved_networks.count > 0) {
            s_selecting_saved_network = false;
            connect_saved_network(&s_saved_networks.networks[0]);
            return;
        }
        record_issue(PANEL_WIFI_ISSUE_SCAN, false);
        publish_state(PANEL_WIFI_FAILED, "Reading scan results failed");
        return;
    }

    if (s_selecting_saved_network) {
        s_selecting_saved_network = false;
        const panel_wifi_credentials_t *selected =
            saved_network_for_scan(records, requested_count);
        if (selected) {
            connect_saved_network(selected);
            return;
        }

        s_has_credentials = false;
        secure_zero(&s_credentials, sizeof(s_credentials));
        esp_err_t portal = ESP_ERR_INVALID_STATE;
        if (!s_portal_timed_out) {
            portal = start_portal();
            if (portal != ESP_OK)
                record_issue(PANEL_WIFI_ISSUE_SETUP_PORTAL, false);
        }
        const bool authentication_failed = s_rejected_ssid[0] != '\0';
        if (authentication_failed) {
            if (portal == ESP_OK)
                panel_portal_set_status(PANEL_PORTAL_AUTH_FAILED);
            publish_state(PANEL_WIFI_AUTH_FAILED,
                          "Saved network authentication failed");
        } else {
            publish_state(PANEL_WIFI_RECONNECTING,
                          "No saved network is available");
        }
        // Do not strand the panel in setup when an access point is temporarily
        // absent. Keep retrying bounded scans so it can recover when any saved
        // network returns, even after the phone portal's safety timeout.
        record_issue(authentication_failed
                         ? PANEL_WIFI_ISSUE_AUTHENTICATION
                         : PANEL_WIFI_ISSUE_LINK_LOST,
                     true);
        const uint32_t delay_ms =
            wifi_policy_backoff_ms(s_reconnect_attempt++, esp_random());
        (void)esp_timer_stop(s_retry_timer);
        result = esp_timer_start_once(s_retry_timer, delay_ms * 1000ULL);
        if (result != ESP_OK) {
            ESP_LOGE(TAG, "Saved-network scan timer failed: %s",
                     esp_err_to_name(result));
            record_issue(PANEL_WIFI_ISSUE_RETRY_SCHEDULING, false);
            publish_state(PANEL_WIFI_FAILED, "Reconnect scheduling failed");
        }
        return;
    }

    panel_wifi_event_t event = {
        .state = s_state_before_scan,
        .scan_complete = true,
    };
    add_network_identity(&event);
    add_portal_info(&event);
    for (uint16_t index = 0;
         index < requested_count &&
         event.access_point_count < PANEL_WIFI_SCAN_RESULT_MAX;
         ++index) {
        const char *ssid = (const char *)records[index].ssid;
        if (ssid[0] == '\0' || access_point_exists(&event, ssid)) {
            continue;
        }
        panel_wifi_access_point_t *item =
            &event.access_points[event.access_point_count++];
        strlcpy(item->ssid, ssid, sizeof(item->ssid));
        item->rssi = records[index].rssi;
        item->secured = records[index].authmode != WIFI_AUTH_OPEN;
    }
    strlcpy(event.detail, event.access_point_count ? "Select a network" : "No networks found",
            sizeof(event.detail));
    s_state = event.state;
    publish_event(&event);
}

static void schedule_reconnect(panel_wifi_issue_t issue)
{
    record_issue(issue, true);
    if (s_portal_active)
        panel_portal_set_status(PANEL_PORTAL_CONNECTING);
    const uint32_t delay_ms =
        wifi_policy_backoff_ms(s_reconnect_attempt++, esp_random());
    char detail[48];
    snprintf(detail, sizeof(detail), "Retrying in %lu s",
             (unsigned long)((delay_ms + 999U) / 1000U));
    publish_state(PANEL_WIFI_RECONNECTING, detail);

    (void)esp_timer_stop(s_retry_timer);
    const esp_err_t result = esp_timer_start_once(s_retry_timer,
                                                   delay_ms * 1000ULL);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Reconnect timer failed: %s", esp_err_to_name(result));
        record_issue(PANEL_WIFI_ISSUE_RETRY_SCHEDULING, false);
        publish_state(PANEL_WIFI_FAILED, "Reconnect scheduling failed");
    }
}

static void process_connect_command(const panel_wifi_credentials_t *credentials)
{
    // A manual correction supersedes any automatic saved-network scan already
    // in flight. Its delayed SCAN_DONE must never clear or replace the newly
    // submitted credential while the station is associating.
    s_selecting_saved_network = false;
    s_active_scan_generation =
        wifi_policy_next_scan_generation(s_active_scan_generation);
    s_portal_timed_out = false;
    use_credentials(credentials);
    s_save_after_connect = true;
    secure_zero(s_rejected_ssid, sizeof(s_rejected_ssid));
    (void)esp_timer_stop(s_retry_timer);
    publish_state(PANEL_WIFI_CONNECTING, "Connecting");

    wifi_ap_record_t current_ap;
    esp_err_t result;
    if (esp_wifi_sta_get_ap_info(&current_ap) == ESP_OK) {
        // Wait for the intentional disconnect event before applying the new
        // configuration. This prevents it from masking a later auth failure.
        s_disconnect_intent = DISCONNECT_INTENT_CONNECT;
        result = esp_wifi_disconnect();
        if (result != ESP_OK) {
            s_disconnect_intent = DISCONNECT_INTENT_NONE;
            result = apply_credentials_and_connect();
        }
    } else {
        result = apply_credentials_and_connect();
    }
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi connect start failed: %s", esp_err_to_name(result));
        record_issue(PANEL_WIFI_ISSUE_CONNECT_START, false);
        if (s_portal_active)
            panel_portal_set_status(PANEL_PORTAL_CONNECT_FAILED);
        publish_state(PANEL_WIFI_FAILED, "Connection could not start");
    }
}

static void manager_task(void *context)
{
    (void)context;
    // The controller releases the queue after any pending OTA boot check.
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    manager_message_t message;
    for (;;) {
        if (xQueueReceive(s_manager_queue, &message, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        switch (message.type) {
        case MESSAGE_WIFI_STARTED:
            begin_saved_network_selection();
            break;

        case MESSAGE_WIFI_DISCONNECTED:
            if (s_disconnect_intent == DISCONNECT_INTENT_CONNECT) {
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
                if (apply_credentials_and_connect() != ESP_OK) {
                    record_issue(PANEL_WIFI_ISSUE_CONNECT_START, false);
                    if (s_portal_active)
                        panel_portal_set_status(PANEL_PORTAL_CONNECT_FAILED);
                    publish_state(PANEL_WIFI_FAILED,
                                  "Connection could not start");
                }
                break;
            }
            if (s_disconnect_intent == DISCONNECT_INTENT_FORGET) {
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
                begin_saved_network_selection();
                break;
            }
            if (!s_has_credentials) {
                publish_state(PANEL_WIFI_UNCONFIGURED, "Wi-Fi setup required");
            } else if (wifi_policy_is_auth_failure(
                           message.data.disconnect_reason)) {
                if (s_auth_failure_count < UINT8_MAX)
                    ++s_auth_failure_count;
                if (wifi_policy_auth_failure_is_terminal(
                        message.data.disconnect_reason,
                        s_save_after_connect, s_auth_failure_count)) {
                    (void)esp_timer_stop(s_retry_timer);
                    record_issue(PANEL_WIFI_ISSUE_AUTHENTICATION, false);
                    strlcpy(s_rejected_ssid, s_credentials.ssid,
                            sizeof(s_rejected_ssid));
                    s_has_credentials = false;
                    s_save_after_connect = false;
                    secure_zero(&s_credentials, sizeof(s_credentials));
                    begin_saved_network_selection();
                } else {
                    schedule_reconnect(PANEL_WIFI_ISSUE_AUTHENTICATION);
                }
            } else {
                s_auth_failure_count = 0;
                schedule_reconnect(PANEL_WIFI_ISSUE_LINK_LOST);
            }
            break;

        case MESSAGE_GOT_IP: {
            (void)esp_timer_stop(s_retry_timer);
            s_reconnect_attempt = 0;
            s_auth_failure_count = 0;
            secure_zero(s_rejected_ssid, sizeof(s_rejected_ssid));
            s_portal_timed_out = false;
            char address[IP4ADDR_STRLEN_MAX];
            ip4addr_ntoa_r((const ip4_addr_t *)&message.data.ip, address,
                           sizeof(address));
            if (s_save_after_connect) {
                panel_wifi_registry_t updated = {0};
                esp_err_t result = ESP_ERR_INVALID_STATE;
                if (panel_wifi_registry_upsert(&s_saved_networks,
                                               &s_credentials, &updated))
                    result = panel_storage_save_wifi_networks(&updated);
                if (result == ESP_OK) {
                    s_saved_networks = updated;
                    record_saved_network_count(s_saved_networks.count);
                } else {
                    record_issue(PANEL_WIFI_ISSUE_CREDENTIAL_STORAGE, false);
                    ESP_LOGE(TAG, "Saving Wi-Fi settings failed: %s",
                             esp_err_to_name(result));
                    publish_state(PANEL_WIFI_FAILED,
                                  "Connected, but saving failed");
                    if (s_portal_active)
                        panel_portal_set_status(
                            PANEL_PORTAL_CONNECT_FAILED);
                }
                secure_zero(&updated, sizeof(updated));
                s_save_after_connect = false;
                if (result != ESP_OK) {
                    secure_zero(s_credentials.password,
                                sizeof(s_credentials.password));
                    break;
                }
            }
            stop_portal();
            publish_state(PANEL_WIFI_ONLINE, address);
            secure_zero(s_credentials.password,
                        sizeof(s_credentials.password));
            break;
        }

        case MESSAGE_SCAN_DONE:
            if (!wifi_policy_scan_result_is_current(
                    message.data.scan_generation,
                    s_active_scan_generation))
                break;
            collect_scan_results();
            break;

        case MESSAGE_RETRY:
            if (wifi_policy_retry_should_scan_saved(
                    s_has_credentials, s_saved_networks.count,
                    s_reconnect_attempt)) {
                begin_saved_network_selection();
            } else {
                publish_state(PANEL_WIFI_CONNECTING, "Connecting");
                if (esp_wifi_connect() == ESP_OK) break;
                if (s_portal_active)
                    panel_portal_set_status(PANEL_PORTAL_CONNECT_FAILED);
                schedule_reconnect(PANEL_WIFI_ISSUE_CONNECT_START);
            }
            break;

        case MESSAGE_COMMAND_SCAN:
            s_selecting_saved_network = false;
            (void)start_scan();
            break;

        case MESSAGE_COMMAND_CONNECT:
            process_connect_command(&message.data.credentials);
            secure_zero(&message.data.credentials,
                        sizeof(message.data.credentials));
            break;

        case MESSAGE_COMMAND_FORGET:
            if (!wifi_policy_can_forget_network(message.data.expected_network_id,
                                                panel_wifi_active_network_id(),
                                                s_has_credentials ? s_credentials.ssid : NULL))
                break;
            (void)esp_timer_stop(s_retry_timer);
            s_reconnect_attempt = 0;
            s_auth_failure_count = 0;
            s_portal_timed_out = false;
            secure_zero(s_rejected_ssid, sizeof(s_rejected_ssid));
            panel_wifi_registry_t updated = {0};
            bool removed = false;
            if (!panel_wifi_registry_remove(&s_saved_networks,
                                            s_credentials.ssid, &updated,
                                            &removed) || !removed ||
                panel_storage_save_wifi_networks(&updated) != ESP_OK) {
                record_issue(PANEL_WIFI_ISSUE_CREDENTIAL_STORAGE, false);
                publish_state(PANEL_WIFI_FAILED,
                              "Could not clear saved network");
                break;
            }
            s_saved_networks = updated;
            record_saved_network_count(s_saved_networks.count);
            secure_zero(&updated, sizeof(updated));
            s_has_credentials = false;
            s_save_after_connect = false;
            secure_zero(&s_credentials, sizeof(s_credentials));
            wifi_ap_record_t current_ap;
            if (esp_wifi_sta_get_ap_info(&current_ap) == ESP_OK) {
                s_disconnect_intent = DISCONNECT_INTENT_FORGET;
                if (esp_wifi_disconnect() == ESP_OK) {
                    break;
                }
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
            }
            begin_saved_network_selection();
            break;

        case MESSAGE_PORTAL_TIMEOUT:
            // The callback can already be queued when DHCP succeeds and stops
            // the portal timer. Do not let that stale message replace ONLINE.
            if (!s_portal_active) break;
            s_portal_timed_out = true;
            stop_portal();
            publish_state(s_has_credentials ? s_state
                                            : PANEL_WIFI_UNCONFIGURED,
                          "Phone setup expired; use touchscreen setup");
            break;
        }
    }
}

esp_err_t panel_wifi_init(void)
{
    ESP_RETURN_ON_ERROR(panel_storage_load_wifi_networks(&s_saved_networks),
                        TAG, "Loading Wi-Fi settings failed");
    record_saved_network_count(s_saved_networks.count);

    s_manager_queue = xQueueCreate(MANAGER_QUEUE_LENGTH,
                                   sizeof(manager_message_t));
    s_event_queue = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(panel_wifi_event_t));
    ESP_RETURN_ON_FALSE(s_manager_queue != NULL && s_event_queue != NULL,
                        ESP_ERR_NO_MEM, TAG, "Creating Wi-Fi queues failed");

    const esp_timer_create_args_t timer_args = {
        .callback = retry_timer_callback,
        .name = "wifi_retry",
        .skip_unhandled_events = true,
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_retry_timer), TAG,
                        "Creating reconnect timer failed");
    const esp_timer_create_args_t portal_timer_args = {
        .callback = portal_timer_callback,
        .name = "portal_timeout",
        .skip_unhandled_events = true,
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&portal_timer_args, &s_portal_timer),
                        TAG, "Creating portal timer failed");

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Network stack init failed");
    esp_err_t result = esp_event_loop_create_default();
    ESP_RETURN_ON_FALSE(result == ESP_OK || result == ESP_ERR_INVALID_STATE,
                        result, TAG, "Default event loop init failed");
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta() != NULL,
                        ESP_ERR_NO_MEM, TAG, "Creating station interface failed");
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_ap() != NULL,
                        ESP_ERR_NO_MEM, TAG,
                        "Creating phone setup interface failed");

    const wifi_init_config_t wifi_config = WIFI_INIT_CONFIG_DEFAULT();
    // ESP-IDF's Wi-Fi INFO logs include the configured SSID and station MAC.
    // Project diagnostics must remain useful without exposing network identity.
    esp_log_level_set("wifi", ESP_LOG_WARN);
    ESP_RETURN_ON_ERROR(esp_wifi_init(&wifi_config), TAG, "Wi-Fi init failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG,
                        "Selecting volatile driver storage failed");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                    wifi_event_handler, NULL),
                        TAG, "Registering Wi-Fi events failed");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT,
                                                    IP_EVENT_STA_GOT_IP,
                                                    ip_event_handler, NULL),
                        TAG, "Registering IP events failed");

    ESP_RETURN_ON_FALSE(xTaskCreate(manager_task, "panel_wifi", MANAGER_TASK_STACK,
                                    NULL, 5, &s_manager_task) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "Creating Wi-Fi task failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG,
                        "Selecting station mode failed");
    return esp_wifi_start();
}

void panel_wifi_start_processing(void)
{
    xTaskNotifyGive(s_manager_task);
}

uint32_t panel_wifi_task_stack_headroom_bytes(void)
{
    return s_manager_task
               ? (uint32_t)uxTaskGetStackHighWaterMark(s_manager_task)
               : UINT32_MAX;
}

esp_err_t panel_wifi_request_scan(void)
{
    const manager_message_t message = {.type = MESSAGE_COMMAND_SCAN};
    return xQueueSend(s_manager_queue, &message, 0) == pdTRUE
               ? ESP_OK
               : ESP_ERR_NO_MEM;
}

esp_err_t panel_wifi_request_connect(const char *ssid, const char *password)
{
    if (ssid == NULL || password == NULL || ssid[0] == '\0' ||
        strnlen(ssid, PANEL_WIFI_SSID_MAX_LEN + 1) > PANEL_WIFI_SSID_MAX_LEN ||
        strnlen(password, PANEL_WIFI_PASSWORD_MAX_LEN + 1) >
            PANEL_WIFI_PASSWORD_MAX_LEN) {
        return ESP_ERR_INVALID_ARG;
    }

    manager_message_t message = {.type = MESSAGE_COMMAND_CONNECT};
    strlcpy(message.data.credentials.ssid, ssid,
            sizeof(message.data.credentials.ssid));
    strlcpy(message.data.credentials.password, password,
            sizeof(message.data.credentials.password));
    const BaseType_t queued = xQueueSend(s_manager_queue, &message, 0);
    secure_zero(&message.data.credentials, sizeof(message.data.credentials));
    return queued == pdTRUE ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t panel_wifi_forget(uint64_t expected_network_id)
{
    if (!expected_network_id || expected_network_id != panel_wifi_active_network_id())
        return ESP_ERR_INVALID_STATE;
    const manager_message_t message = {.type = MESSAGE_COMMAND_FORGET,
        .data.expected_network_id = expected_network_id};
    return xQueueSend(s_manager_queue, &message, 0) == pdTRUE
               ? ESP_OK
               : ESP_ERR_NO_MEM;
}

bool panel_wifi_receive(panel_wifi_event_t *event, TickType_t timeout)
{
    return event != NULL &&
           xQueueReceive(s_event_queue, event, timeout) == pdTRUE;
}

uint64_t panel_wifi_active_network_id(void)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    const uint64_t id = s_active_network_id;
    portEXIT_CRITICAL(&s_diagnostics_mux);
    return id;
}

void panel_wifi_get_diagnostics(panel_wifi_diagnostics_t *diagnostics)
{
    if (!diagnostics) return;
    portENTER_CRITICAL(&s_diagnostics_mux);
    *diagnostics = s_diagnostics;
    portEXIT_CRITICAL(&s_diagnostics_mux);
}
