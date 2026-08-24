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
#include "wifi_policy.h"

enum {
    MANAGER_QUEUE_LENGTH = 16,
    EVENT_QUEUE_LENGTH = 6,
    MANAGER_TASK_STACK = 6144,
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
        panel_wifi_credentials_t credentials;
    } data;
} manager_message_t;

static const char *TAG = "panel_wifi";
static QueueHandle_t s_manager_queue;
static QueueHandle_t s_event_queue;
static esp_timer_handle_t s_retry_timer;
static panel_wifi_credentials_t s_credentials;
static bool s_has_credentials;
static bool s_save_after_connect;
static disconnect_intent_t s_disconnect_intent;
static uint32_t s_reconnect_attempt;
static panel_wifi_state_t s_state = PANEL_WIFI_UNCONFIGURED;
static panel_wifi_state_t s_state_before_scan = PANEL_WIFI_UNCONFIGURED;

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length-- > 0) {
        *bytes++ = 0;
    }
}

static void publish_event(const panel_wifi_event_t *event)
{
    if (xQueueSend(s_event_queue, event, 0) != pdTRUE) {
        panel_wifi_event_t discarded;
        (void)xQueueReceive(s_event_queue, &discarded, 0);
        if (xQueueSend(s_event_queue, event, 0) != pdTRUE) {
            ESP_LOGE(TAG, "Wi-Fi UI event queue remains full");
        }
    }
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
        message.type = MESSAGE_SCAN_DONE;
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

static void start_scan(void)
{
    const wifi_scan_config_t config = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };
    if (s_state != PANEL_WIFI_SCANNING) {
        s_state_before_scan = s_state;
    }
    const esp_err_t result = esp_wifi_scan_start(&config, false);
    if (result == ESP_OK) {
        publish_state(PANEL_WIFI_SCANNING, "Searching for networks");
    } else {
        ESP_LOGE(TAG, "Wi-Fi scan start failed: %s", esp_err_to_name(result));
        publish_state(PANEL_WIFI_FAILED, "Network scan failed");
    }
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

static void collect_scan_results(void)
{
    uint16_t record_count = 0;
    esp_err_t result = esp_wifi_scan_get_ap_num(&record_count);
    if (result != ESP_OK) {
        publish_state(PANEL_WIFI_FAILED, "Reading scan results failed");
        return;
    }

    wifi_ap_record_t records[24];
    uint16_t requested_count = record_count > 24 ? 24 : record_count;
    result = esp_wifi_scan_get_ap_records(&requested_count, records);
    if (result != ESP_OK) {
        publish_state(PANEL_WIFI_FAILED, "Reading scan results failed");
        return;
    }

    panel_wifi_event_t event = {
        .state = s_state_before_scan,
    };
    strlcpy(event.detail,
            requested_count == 0 ? "No networks found" : "Select a network",
            sizeof(event.detail));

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
    s_state = event.state;
    publish_event(&event);
}

static void schedule_reconnect(void)
{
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
        publish_state(PANEL_WIFI_FAILED, "Reconnect scheduling failed");
    }
}

static void process_connect_command(const panel_wifi_credentials_t *credentials)
{
    secure_zero(&s_credentials, sizeof(s_credentials));
    memcpy(&s_credentials, credentials, sizeof(s_credentials));
    s_has_credentials = true;
    s_save_after_connect = true;
    s_reconnect_attempt = 0;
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
        publish_state(PANEL_WIFI_FAILED, "Connection could not start");
    }
}

static void manager_task(void *context)
{
    (void)context;
    manager_message_t message;
    for (;;) {
        if (xQueueReceive(s_manager_queue, &message, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        switch (message.type) {
        case MESSAGE_WIFI_STARTED:
            if (s_has_credentials) {
                publish_state(PANEL_WIFI_CONNECTING, "Connecting");
                if (apply_credentials_and_connect() != ESP_OK) {
                    publish_state(PANEL_WIFI_FAILED,
                                  "Connection could not start");
                }
            } else {
                publish_state(PANEL_WIFI_UNCONFIGURED, "Wi-Fi setup required");
                start_scan();
            }
            break;

        case MESSAGE_WIFI_DISCONNECTED:
            if (s_disconnect_intent == DISCONNECT_INTENT_CONNECT) {
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
                if (apply_credentials_and_connect() != ESP_OK) {
                    publish_state(PANEL_WIFI_FAILED,
                                  "Connection could not start");
                }
                break;
            }
            if (s_disconnect_intent == DISCONNECT_INTENT_FORGET) {
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
                publish_state(PANEL_WIFI_UNCONFIGURED,
                              "Wi-Fi setup required");
                start_scan();
                break;
            }
            if (!s_has_credentials) {
                publish_state(PANEL_WIFI_UNCONFIGURED, "Wi-Fi setup required");
            } else if (wifi_policy_is_auth_failure(
                           message.data.disconnect_reason)) {
                s_has_credentials = false;
                s_save_after_connect = false;
                secure_zero(&s_credentials, sizeof(s_credentials));
                publish_state(PANEL_WIFI_AUTH_FAILED,
                              "Authentication failed");
            } else {
                schedule_reconnect();
            }
            break;

        case MESSAGE_GOT_IP: {
            s_reconnect_attempt = 0;
            char address[IP4ADDR_STRLEN_MAX];
            ip4addr_ntoa_r((const ip4_addr_t *)&message.data.ip, address,
                           sizeof(address));
            publish_state(PANEL_WIFI_ONLINE, address);
            if (s_save_after_connect) {
                const esp_err_t result = panel_storage_save_wifi(&s_credentials);
                if (result != ESP_OK) {
                    ESP_LOGE(TAG, "Saving Wi-Fi settings failed: %s",
                             esp_err_to_name(result));
                    publish_state(PANEL_WIFI_FAILED,
                                  "Connected, but saving failed");
                }
                s_save_after_connect = false;
            }
            secure_zero(s_credentials.password,
                        sizeof(s_credentials.password));
            break;
        }

        case MESSAGE_SCAN_DONE:
            collect_scan_results();
            break;

        case MESSAGE_RETRY:
            publish_state(PANEL_WIFI_CONNECTING, "Connecting");
            if (esp_wifi_connect() != ESP_OK) {
                schedule_reconnect();
            }
            break;

        case MESSAGE_COMMAND_SCAN:
            start_scan();
            break;

        case MESSAGE_COMMAND_CONNECT:
            process_connect_command(&message.data.credentials);
            secure_zero(&message.data.credentials,
                        sizeof(message.data.credentials));
            break;

        case MESSAGE_COMMAND_FORGET:
            (void)esp_timer_stop(s_retry_timer);
            s_has_credentials = false;
            s_save_after_connect = false;
            secure_zero(&s_credentials, sizeof(s_credentials));
            if (panel_storage_clear_wifi() != ESP_OK) {
                publish_state(PANEL_WIFI_FAILED,
                              "Could not clear saved network");
                break;
            }
            wifi_ap_record_t current_ap;
            if (esp_wifi_sta_get_ap_info(&current_ap) == ESP_OK) {
                s_disconnect_intent = DISCONNECT_INTENT_FORGET;
                if (esp_wifi_disconnect() == ESP_OK) {
                    break;
                }
                s_disconnect_intent = DISCONNECT_INTENT_NONE;
            }
            publish_state(PANEL_WIFI_UNCONFIGURED, "Wi-Fi setup required");
            start_scan();
            break;
        }
    }
}

esp_err_t panel_wifi_init(void)
{
    ESP_RETURN_ON_ERROR(panel_storage_init(), TAG, "Storage init failed");
    ESP_RETURN_ON_ERROR(panel_storage_load_wifi(&s_credentials,
                                                &s_has_credentials),
                        TAG, "Loading Wi-Fi settings failed");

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

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Network stack init failed");
    esp_err_t result = esp_event_loop_create_default();
    ESP_RETURN_ON_FALSE(result == ESP_OK || result == ESP_ERR_INVALID_STATE,
                        result, TAG, "Default event loop init failed");
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta() != NULL,
                        ESP_ERR_NO_MEM, TAG, "Creating station interface failed");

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
                                    NULL, 5, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "Creating Wi-Fi task failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG,
                        "Selecting station mode failed");
    return esp_wifi_start();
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

esp_err_t panel_wifi_forget(void)
{
    const manager_message_t message = {.type = MESSAGE_COMMAND_FORGET};
    return xQueueSend(s_manager_queue, &message, 0) == pdTRUE
               ? ESP_OK
               : ESP_ERR_NO_MEM;
}

bool panel_wifi_receive(panel_wifi_event_t *event, TickType_t timeout)
{
    return event != NULL &&
           xQueueReceive(s_event_queue, event, timeout) == pdTRUE;
}
