#include "easyiot_session.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "cJSON.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_tls.h"
#include "esp_tls_errors.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/inet.h"

enum {
    COMMAND_QUEUE_LENGTH = 16,
    EVENT_QUEUE_LENGTH = 48,
    SESSION_TASK_STACK = 8192,
    SSE_TASK_STACK = 6144,
    METADATA_TASK_STACK = 3072,
    HTTP_TIMEOUT_MS = 5000,
    SSE_READ_TIMEOUT_MS = 300000,
    SSE_KEEPALIVE_IDLE_SECONDS = 20,
    SSE_KEEPALIVE_INTERVAL_SECONDS = 10,
    SSE_KEEPALIVE_PROBE_COUNT = 3,
    METADATA_REFRESH_INTERVAL_MS = 15000,
    RESTORE_RETRY_POLL_INTERVAL_MS = 1000,
    CONFIG_BUSY_RETRY_WINDOW_MS = 2000,
    BOARD_UPDATE_MAX_QUEUE_AGE_US = 15000000,
};

typedef enum {
    COMMAND_LOAD_CONFIG,
    COMMAND_CONTROL,
    COMMAND_REFRESH_METADATA,
    COMMAND_BOARD_UPDATE,
} command_type_t;
typedef struct {
    char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
    easyiot_board_firmware_t expected;
    int64_t deadline_us;
    uint32_t generation;
    uint8_t slot_index;
    uint32_t token;
    easyiot_session_update_callback_t done;
} board_update_command_t;
typedef struct {
    command_type_t type;
    union {
        easyiot_session_request_t config;
        struct {
            char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
            char stable_id[24];
            int32_t requested_state;
        } control;
        char refresh_hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
        board_update_command_t board_update;
    } data;
} session_command_t;
typedef struct {
    char *data;
    size_t used;
    size_t data_event_ends[4];
    size_t data_event_lengths[4];
    uint8_t data_event_count;
    size_t incoming_nul_count;
    uint8_t data_events_with_nul;
    int64_t declared_length;
    int64_t request_started_us;
    bool too_large;
    bool chunked;
    bool content_type_seen;
    bool content_type_json;
    esp_tls_error_handle_t transport_error;
} response_buffer_t;
typedef struct {
    esp_err_t tls_error;
    int socket_errno;
} transport_failure_info_t;
typedef struct {
    easyiot_session_request_t request;
    easyiot_config_t config;
    int64_t firmware_observed_us;
    uint32_t generation;
    TaskHandle_t sse_task;
    uint8_t index;
    easyiot_session_refresh_health_t refresh_health;
    bool active;
} session_slot_t;
typedef struct {
    easyiot_session_request_t request;
    int64_t due_us;
    bool active;
} restore_retry_t;
typedef struct {
    easyiot_sse_parser_t parser;
    uint32_t generation;
    uint8_t slot_index;
    bool content_type_valid;
    bool online_published;
    bool parse_failed;
} sse_connection_t;

static const char *TAG = "easyiot_session";
static QueueHandle_t s_commands, s_events;
static SemaphoreHandle_t s_slots_mutex;
static session_slot_t *s_slots;
static restore_retry_t *s_restore_retries;
static char *s_response_data;
static easyiot_config_t s_parsed_config;
static portMUX_TYPE s_diagnostics_mux = portMUX_INITIALIZER_UNLOCKED;
static easyiot_session_diagnostics_t s_diagnostics;
static void secure_zero(void *memory, size_t length);

static bool restore_request_matches(const easyiot_session_request_t *left,
                                    const easyiot_session_request_t *right)
{
    if (left->advertised_hardware_id[0] &&
        right->advertised_hardware_id[0])
        return strcmp(left->advertised_hardware_id,
                      right->advertised_hardware_id) == 0;
    return easyiot_session_endpoint_matches(left->host, left->port,
                                            right->host, right->port);
}

static void clear_restore_retry_locked(
    const easyiot_session_request_t *request)
{
    for (size_t index = 0; index < EASYIOT_SESSION_ACTIVE_MAX; ++index) {
        restore_retry_t *retry = &s_restore_retries[index];
        if (!retry->active || !restore_request_matches(&retry->request,
                                                       request))
            continue;
        secure_zero(&retry->request, sizeof(retry->request));
        retry->due_us = 0;
        retry->active = false;
    }
}

static void clear_restore_retry(const easyiot_session_request_t *request)
{
    if (!request || !s_slots_mutex || !s_restore_retries) return;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    clear_restore_retry_locked(request);
    xSemaphoreGive(s_slots_mutex);
}

static void schedule_restore_retry(const easyiot_session_request_t *request)
{
    if (!request || !request->automatic_restore || !s_slots_mutex ||
        !s_restore_retries)
        return;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    int available = -1;
    for (size_t index = 0; index < EASYIOT_SESSION_ACTIVE_MAX; ++index) {
        if (s_restore_retries[index].active &&
            restore_request_matches(&s_restore_retries[index].request,
                                    request)) {
            available = (int)index;
            break;
        }
        if (available < 0 && !s_restore_retries[index].active)
            available = (int)index;
    }
    if (available >= 0) {
        restore_retry_t *retry = &s_restore_retries[available];
        secure_zero(&retry->request, sizeof(retry->request));
        retry->request = *request;
        const uint32_t delay_ms =
            easyiot_session_automatic_restore_retry_delay_ms(
                request->automatic_restore_attempt);
        if (retry->request.automatic_restore_attempt < UINT8_MAX)
            ++retry->request.automatic_restore_attempt;
        retry->due_us = esp_timer_get_time() + (int64_t)delay_ms * 1000;
        retry->active = true;
        ESP_LOGW(TAG, "Automatic device restore retry %u scheduled in %u ms",
                 (unsigned)retry->request.automatic_restore_attempt,
                 (unsigned)delay_ms);
    } else {
        ESP_LOGW(TAG, "Automatic device restore retry capacity reached");
    }
    xSemaphoreGive(s_slots_mutex);
}

static bool take_due_restore_retry(easyiot_session_request_t *request)
{
    if (!request || !s_slots_mutex || !s_restore_retries) return false;
    bool found = false;
    const int64_t now = esp_timer_get_time();
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    for (size_t index = 0; index < EASYIOT_SESSION_ACTIVE_MAX; ++index) {
        restore_retry_t *retry = &s_restore_retries[index];
        if (!retry->active || retry->due_us > now) continue;
        *request = retry->request;
        secure_zero(&retry->request, sizeof(retry->request));
        retry->due_us = 0;
        retry->active = false;
        found = true;
        break;
    }
    xSemaphoreGive(s_slots_mutex);
    return found;
}

static void log_memory(const char *stage)
{
    ESP_LOGI(TAG,
             "Memory %s: internal free=%u largest=%u, PSRAM free=%u",
             stage,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL |
                                                MALLOC_CAP_8BIT),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL |
                                                         MALLOC_CAP_8BIT),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM |
                                                MALLOC_CAP_8BIT));
}

static BaseType_t create_session_task(TaskFunction_t function,
                                      const char *name,
                                      uint32_t stack_size, void *context,
                                      UBaseType_t priority,
                                      TaskHandle_t *handle)
{
    // The Indicator always provides 8 MiB PSRAM and explicitly permits external
    // task stacks. Keeping the long-lived HTTP/SSE stacks there preserves scarce
    // internal RAM for Wi-Fi sockets, mDNS, DMA, and the touch-controller I2C
    // command links. TCBs remain internal by ESP-IDF design.
    return xTaskCreateWithCaps(function, name, stack_size, context, priority,
                               handle, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length--) *bytes++ = 0;
}

static void set_hardware_id(easyiot_session_event_t *event, const char *id)
{
    if (id) strlcpy(event->hardware_id, id, sizeof(event->hardware_id));
}

static void record_diagnostics(easyiot_session_state_t state)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    s_diagnostics =
        easyiot_session_diagnostics_after_state(s_diagnostics, state);
    portEXIT_CRITICAL(&s_diagnostics_mux);
}

static void record_busy_recovery(void)
{
    portENTER_CRITICAL(&s_diagnostics_mux);
    s_diagnostics =
        easyiot_session_diagnostics_after_busy_recovery(s_diagnostics);
    portEXIT_CRITICAL(&s_diagnostics_mux);
}

static void publish_event(const easyiot_session_event_t *event)
{
    if (xQueueSend(s_events, event, 0) == pdTRUE) return;
    easyiot_session_event_t discarded;
    (void)xQueueReceive(s_events, &discarded, 0);
    if (xQueueSend(s_events, event, 0) != pdTRUE)
        ESP_LOGE(TAG, "Session event queue remains full");
}

static void publish(const char *id, easyiot_session_state_t state,
                    const char *detail, size_t features, size_t controls)
{
    easyiot_session_event_t event = {
        .state = state, .feature_count = features,
        .milestone_binary_count = controls,
    };
    set_hardware_id(&event, id);
    if (detail) strlcpy(event.detail, detail, sizeof(event.detail));
    record_diagnostics(state);
    publish_event(&event);
}

static void publish_config(const easyiot_session_request_t *request,
                           const char *id, easyiot_session_state_t state,
                           const char *detail)
{
    easyiot_session_event_t event = {
        .state = state,
        .automatic_restore = request && request->automatic_restore,
    };
    set_hardware_id(&event, id);
    if (detail) strlcpy(event.detail, detail, sizeof(event.detail));
    record_diagnostics(state);
    publish_event(&event);
}

static size_t dashboard_feature_count(const easyiot_config_t *config)
{
    size_t count = 0;
    if (!config) return 0;
    for (size_t index = 0; index < config->feature_count; ++index)
        if (config->features[index].milestone_binary_control ||
            easyiot_feature_is_climate_sensor(&config->features[index]))
            ++count;
    return count;
}

static void publish_control(const char *id, easyiot_session_state_t state,
                            const char *detail, const char *stable_id,
                            int32_t requested, bool has_actual, int32_t actual)
{
    easyiot_session_event_t event = {
        .state = state, .requested_state = requested,
        .has_actual_state = has_actual, .actual_state = actual,
    };
    set_hardware_id(&event, id);
    if (detail) strlcpy(event.detail, detail, sizeof(event.detail));
    if (stable_id) strlcpy(event.stable_id, stable_id, sizeof(event.stable_id));
    record_diagnostics(state);
    publish_event(&event);
}

static void publish_climate(const char *id, const char *stable_id,
                            const easyiot_climate_reading_t *reading)
{
    easyiot_session_event_t event = {
        .state = EASYIOT_SESSION_LIVE_UPDATE,
        .has_temperature = reading->has_temperature,
        .has_humidity = reading->has_humidity,
        .temperature = reading->temperature,
        .humidity = reading->humidity,
    };
    set_hardware_id(&event, id);
    strlcpy(event.stable_id, stable_id, sizeof(event.stable_id));
    strlcpy(event.detail, "Live climate reading received",
            sizeof(event.detail));
    publish_event(&event);
}

static int find_slot_locked(const char *id)
{
    if (!id || !id[0]) return -1;
    for (size_t i = 0; i < EASYIOT_SESSION_ACTIVE_MAX; ++i)
        if (s_slots[i].active && strcmp(s_slots[i].config.chip_id, id) == 0)
            return (int)i;
    return -1;
}

static bool generation_current(uint8_t index, uint32_t generation)
{
    bool current = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    if (index < EASYIOT_SESSION_ACTIVE_MAX)
        current = s_slots[index].active &&
                  s_slots[index].generation == generation;
    xSemaphoreGive(s_slots_mutex);
    return current;
}

static bool copy_slot(uint8_t index, easyiot_session_request_t *request,
                      uint32_t *generation, char *id, size_t id_size)
{
    bool found = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    if (index < EASYIOT_SESSION_ACTIVE_MAX && s_slots[index].active) {
        *request = s_slots[index].request;
        *generation = s_slots[index].generation;
        strlcpy(id, s_slots[index].config.chip_id, id_size);
        found = true;
    }
    xSemaphoreGive(s_slots_mutex);
    return found;
}

static bool copy_next_active_id(size_t *cursor, char *id, size_t id_size)
{
    if (!cursor || !id || id_size == 0) return false;
    bool found = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    for (size_t offset = 0; offset < EASYIOT_SESSION_ACTIVE_MAX; ++offset) {
        const size_t index = (*cursor + offset) % EASYIOT_SESSION_ACTIVE_MAX;
        if (!s_slots[index].active) continue;
        strlcpy(id, s_slots[index].config.chip_id, id_size);
        *cursor = (index + 1U) % EASYIOT_SESSION_ACTIVE_MAX;
        found = true;
        break;
    }
    xSemaphoreGive(s_slots_mutex);
    return found;
}

static int install_session(const easyiot_session_request_t *request,
                           const easyiot_config_t *config, int64_t observed_us)
{
    int index;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    index = find_slot_locked(config->chip_id);
    if (index < 0) {
        for (size_t i = 0; i < EASYIOT_SESSION_ACTIVE_MAX; ++i)
            if (!s_slots[i].active) { index = (int)i; break; }
    }
    if (index >= 0) {
        session_slot_t *slot = &s_slots[index];
        secure_zero(&slot->request, sizeof(slot->request));
        slot->request = *request;
        slot->config = *config;
        slot->firmware_observed_us = observed_us;
        memset(&slot->refresh_health, 0, sizeof(slot->refresh_health));
        slot->active = true;
        ++slot->generation;
    }
    xSemaphoreGive(s_slots_mutex);
    if (index >= 0 && s_slots[index].sse_task)
        xTaskNotifyGive(s_slots[index].sse_task);
    return index;
}

static void apply_sse_event(const easyiot_sse_event_t *event, void *context)
{
    sse_connection_t *connection = context;
    if (!generation_current(connection->slot_index, connection->generation))
        return;
    easyiot_feature_t matched = {0};
    bool found = false;
    char id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1] = {0};
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    session_slot_t *slot = &s_slots[connection->slot_index];
    if (slot->active && slot->generation == connection->generation) {
        strlcpy(id, slot->config.chip_id, sizeof(id));
        for (size_t i = 0; i < slot->config.feature_count; ++i) {
            easyiot_feature_t *feature = &slot->config.features[i];
            if (strcmp(feature->id, event->event) == 0) {
                matched = *feature;
                found = true;
                break;
            }
        }
    }
    xSemaphoreGive(s_slots_mutex);
    if (!found) return;

    int32_t actual;
    if (matched.milestone_binary_control &&
        (strcmp(event->data, "0") == 0 || strcmp(event->data, "100") == 0)) {
        actual = event->data[0] == '0' ? 0 : 100;
        xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
        slot = &s_slots[connection->slot_index];
        if (slot->active && slot->generation == connection->generation) {
            for (size_t i = 0; i < slot->config.feature_count; ++i)
                if (strcmp(slot->config.features[i].id, event->event) == 0) {
                    slot->config.features[i].numeric_state = actual;
                    break;
                }
        }
        xSemaphoreGive(s_slots_mutex);
        publish_control(id, EASYIOT_SESSION_LIVE_UPDATE,
                        "Live state received from device", event->event, 0,
                        true, actual);
        return;
    }

    easyiot_climate_reading_t reading = {0};
    if (easyiot_feature_is_climate_sensor(&matched) &&
        easyiot_parse_climate_state(event->data, strlen(event->data), &reading))
        publish_climate(id, event->event, &reading);
}

static esp_err_t http_event(esp_http_client_event_t *event)
{
    response_buffer_t *response = event->user_data;
    if (event->event_id == HTTP_EVENT_ERROR) {
        response->transport_error = event->data;
        return ESP_OK;
    }
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key &&
        event->header_value &&
        strcasecmp(event->header_key, "Content-Type") == 0) {
        response->content_type_seen = true;
        response->content_type_json =
            strncasecmp(event->header_value, "application/json", 16) == 0;
        return ESP_OK;
    }
    if (event->event_id == HTTP_EVENT_ON_FINISH &&
        esp_http_client_get_status_code(event->client) == 401) {
        response->used = 0;
        response->data_event_count = 0;
        memset(response->data_event_ends, 0,
               sizeof(response->data_event_ends));
        memset(response->data_event_lengths, 0,
               sizeof(response->data_event_lengths));
        response->incoming_nul_count = 0;
        response->data_events_with_nul = 0;
        response->too_large = false;
        response->data[0] = '\0';
        return ESP_OK;
    }
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0)
        return ESP_OK;
    const size_t incoming = (size_t)event->data_len;
    size_t incoming_nuls = 0;
    for (size_t index = 0; index < incoming; ++index)
        if (((const char *)event->data)[index] == '\0') ++incoming_nuls;
    response->incoming_nul_count += incoming_nuls;
    if (incoming_nuls && response->data_events_with_nul < UINT8_MAX)
        ++response->data_events_with_nul;
    if (response->used > EASYIOT_CONFIG_MAX_BYTES ||
        incoming > EASYIOT_CONFIG_MAX_BYTES - response->used) {
        response->too_large = true;
        return ESP_OK;
    }
    memcpy(response->data + response->used, event->data, incoming);
    response->used += incoming;
    if (response->data_event_count <
        sizeof(response->data_event_ends) / sizeof(response->data_event_ends[0])) {
        response->data_event_ends[response->data_event_count] = response->used;
        response->data_event_lengths[response->data_event_count] = incoming;
    }
    if (response->data_event_count < UINT8_MAX)
        ++response->data_event_count;
    response->data[response->used] = '\0';
    return ESP_OK;
}

static void announce_sse_online(sse_connection_t *connection)
{
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    if (connection->slot_index < EASYIOT_SESSION_ACTIVE_MAX) {
        session_slot_t *slot = &s_slots[connection->slot_index];
        if (slot->active && slot->generation == connection->generation) {
            /* Every stream chunk is current reachability evidence, including
             * after the one-time LIVE_ONLINE announcement. Queue that first
             * announcement while holding the health-state lock so it is
             * ordered after any accepted OFFLINE event. A concurrently
             * finishing older refresh then sees a stale evidence epoch. */
            (void)easyiot_session_reachability_confirmed(
                &slot->refresh_health);
            if (!connection->online_published) {
                publish(slot->config.chip_id, EASYIOT_SESSION_LIVE_ONLINE,
                        "Live updates connected", 0, 0);
                connection->online_published = true;
            }
        }
    }
    xSemaphoreGive(s_slots_mutex);
}

static esp_err_t sse_http_event(esp_http_client_event_t *event)
{
    sse_connection_t *connection = event->user_data;
    if (event->event_id == HTTP_EVENT_ON_CONNECTED) {
        easyiot_sse_parser_init(&connection->parser);
        connection->content_type_valid = false;
        connection->online_published = false;
        connection->parse_failed = false;
        return ESP_OK;
    }
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key &&
        event->header_value &&
        strcasecmp(event->header_key, "Content-Type") == 0) {
        connection->content_type_valid =
            strncasecmp(event->header_value, "text/event-stream", 17) == 0;
        if (connection->content_type_valid) announce_sse_online(connection);
        return ESP_OK;
    }
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0 ||
        esp_http_client_get_status_code(event->client) != 200 ||
        !connection->content_type_valid ||
        !generation_current(connection->slot_index, connection->generation))
        return ESP_OK;
    announce_sse_online(connection);
    if (easyiot_sse_feed(&connection->parser, event->data,
                         (size_t)event->data_len, apply_sse_event,
                         connection) != EASYIOT_SSE_OK) {
        connection->parse_failed = true;
        return ESP_FAIL;
    }
    return ESP_OK;
}

static esp_err_t perform_sse(const easyiot_session_request_t *session,
                             sse_connection_t *connection, int *status)
{
    char url[128];
    int written = snprintf(url, sizeof(url), "http://%s:%u/events",
                           session->host, (unsigned)session->port);
    if (written < 0 || (size_t)written >= sizeof(url))
        return ESP_ERR_INVALID_SIZE;
    const esp_http_client_config_t config = {
        .url = url, .username = session->username,
        .password = session->password, .auth_type = HTTP_AUTH_TYPE_NONE,
        .timeout_ms = SSE_READ_TIMEOUT_MS, .disable_auto_redirect = true,
        .event_handler = sse_http_event, .user_data = connection,
        .buffer_size = 512, .max_authorization_retries = 1,
        .keep_alive_enable = true,
        .keep_alive_idle = SSE_KEEPALIVE_IDLE_SECONDS,
        .keep_alive_interval = SSE_KEEPALIVE_INTERVAL_SECONDS,
        .keep_alive_count = SSE_KEEPALIVE_PROBE_COUNT,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return ESP_ERR_NO_MEM;
    esp_err_t result = esp_http_client_perform(client);
    *status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    return result;
}

static esp_err_t perform_authenticated(
    const easyiot_session_request_t *session, const char *path,
    esp_http_client_method_t method, const char *body,
    response_buffer_t *response, int *status,
    transport_failure_info_t *failure, bool close_after_response)
{
    memset(s_response_data, 0, EASYIOT_CONFIG_MAX_BYTES + 1);
    *response = (response_buffer_t){.data = s_response_data};
    *status = 0;
    *failure = (transport_failure_info_t){0};
    char url[128];
    int written = snprintf(url, sizeof(url), "http://%s:%u%s", session->host,
                           (unsigned)session->port, path);
    if (written < 0 || (size_t)written >= sizeof(url))
        return ESP_ERR_INVALID_SIZE;
    const esp_http_client_config_t config = {
        .url = url, .username = session->username,
        .password = session->password, .auth_type = HTTP_AUTH_TYPE_NONE,
        .timeout_ms = HTTP_TIMEOUT_MS, .disable_auto_redirect = true,
        .event_handler = http_event, .user_data = response,
        .buffer_size = 1024, .max_authorization_retries = 1,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return ESP_ERR_NO_MEM;
    esp_err_t result = esp_http_client_set_method(client, method);
    if (result == ESP_OK && body) {
        result = esp_http_client_set_header(client, "Content-Type",
                                            "application/json");
        if (result == ESP_OK)
            result = esp_http_client_set_post_field(client, body,
                                                     (int)strlen(body));
    }
    if (result == ESP_OK && close_after_response)
        result = esp_http_client_set_header(client, "Connection", "close");
    response->request_started_us = esp_timer_get_time();
    if (result == ESP_OK) result = esp_http_client_perform(client);
    if (result == ESP_OK && close_after_response &&
        !esp_http_client_is_complete_data_received(client))
        result = ESP_ERR_INVALID_RESPONSE;
    *status = esp_http_client_get_status_code(client);
    response->declared_length = esp_http_client_get_content_length(client);
    response->chunked = esp_http_client_is_chunked_response(client);
    failure->socket_errno = esp_http_client_get_errno(client);
    if (response->transport_error)
        failure->tls_error = esp_tls_get_and_clear_last_error(
            response->transport_error, NULL, NULL);
    esp_http_client_cleanup(client);
    return result;
}

static esp_err_t perform_authenticated_with_busy_retry(
    const easyiot_session_request_t *session, const char *path,
    esp_http_client_method_t method, const char *body,
    response_buffer_t *response, int *status,
    transport_failure_info_t *failure, bool allow_busy_retry)
{
    uint8_t attempt = 0;
    int64_t deadline_us = 0;
    bool retry_logged = false;
    for (;;) {
        const esp_err_t result = perform_authenticated(
            session, path, method, body, response, status, failure, false);
        const easyiot_session_state_t response_state =
            result == ESP_OK && !response->too_large
                ? easyiot_session_state_for_http_status(*status)
                : EASYIOT_SESSION_HTTP_ERROR;
        if (result != ESP_OK || response->too_large || !allow_busy_retry ||
            response_state != EASYIOT_SESSION_BUSY) {
            if (retry_logged && result == ESP_OK && !response->too_large &&
                response_state == EASYIOT_SESSION_CONFIG_READY)
                record_busy_recovery();
            return result;
        }

        const int64_t now = esp_timer_get_time();
        if (deadline_us == 0)
            deadline_us = now + CONFIG_BUSY_RETRY_WINDOW_MS * 1000LL;
        if (now >= deadline_us ||
            !easyiot_session_http_busy_retry_allowed(attempt))
            return result;
        if (!retry_logged) {
            ESP_LOGW(TAG,
                     "Local device API is busy; retrying for up to two seconds");
            retry_logged = true;
        }
        ++attempt;
        vTaskDelay(pdMS_TO_TICKS(
            easyiot_session_http_busy_retry_delay_ms()));
    }
}

static easyiot_session_state_t transport_state(
    esp_err_t performed, const transport_failure_info_t *failure)
{
    const bool name_resolution_failed =
        failure->tls_error == ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME;
    const bool timed_out =
        performed == ESP_ERR_TIMEOUT || performed == ESP_ERR_HTTP_EAGAIN ||
        failure->tls_error == ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT;
    return easyiot_session_state_for_transport(
        name_resolution_failed, timed_out, failure->socket_errno);
}

static const char *transport_detail(easyiot_session_state_t state,
                                    bool command)
{
    switch (state) {
    case EASYIOT_SESSION_TIMEOUT:
        return command ? "Request timed out; state unchanged"
                       : "Device request timed out";
    case EASYIOT_SESSION_NAME_RESOLUTION_FAILED:
        return command ? "Device name was not found; state unchanged"
                       : "Device name could not be resolved";
    case EASYIOT_SESSION_CONNECTION_REFUSED:
        return command ? "Device refused connection; state unchanged"
                       : "Device refused the local connection";
    case EASYIOT_SESSION_OFFLINE:
    default:
        return command ? "Device is not reachable; state unchanged"
                       : "Device is not reachable";
    }
}

static const char *http_detail(easyiot_session_state_t state)
{
    if (state == EASYIOT_SESSION_AUTH_FAILED)
        return "Device credentials rejected";
    if (state == EASYIOT_SESSION_BUSY)
        return "Device configuration is busy";
    return "Device returned an HTTP error";
}

static bool response_ends_with_object(const response_buffer_t *response)
{
    size_t end = response->used;
    while (end > 0 && isspace((unsigned char)response->data[end - 1])) --end;
    return end > 0 && response->data[end - 1] == '}';
}

static const char *safe_config_key_at(const char *data, size_t length,
                                      size_t target, bool *inside_string)
{
    static const char *const safe_keys[] = {
        "nodeId", "chipId", "mqttIpDns", "mqttPort", "mqttUsername",
        "apiUser", "wifiSSID", "dhcp", "backupVariant", "mqttConnected",
        "cloudConfigured", "cloudConnected", "clockSynced", "clockNow",
        "freeHeap", "heapFrag", "maxFreeBlock", "uptime", "resetReason",
        "sketchSize", "freeSketchSpace", "usablePins", "inputOnlyPins",
        "wifiIp", "wifiMask", "wifiGw", "firmware", "buildDate", "mcu",
        "mac", "signal", "outInPins", "inPins", "features", "group", "id",
        "name", "typeControl", "upCourseTime", "downCourseTime", "outputs",
        "inputMode", "family", "driver", "state", "autoOff", "secondsLeft",
        "totalSeconds", "area", "line", "member", "inputs"};
    char last_key[24] = {0};
    size_t string_start = 0;
    bool in_string = false;
    bool escaped = false;
    for (size_t index = 0; index < target && index < length; ++index) {
        const char byte = data[index];
        if (!in_string) {
            if (byte == '"') {
                in_string = true;
                escaped = false;
                string_start = index + 1;
            }
            continue;
        }
        if (escaped) {
            escaped = false;
            continue;
        }
        if (byte == '\\') {
            escaped = true;
            continue;
        }
        if (byte != '"') continue;
        in_string = false;
        size_t next = index + 1;
        while (next < length && isspace((unsigned char)data[next])) ++next;
        const size_t key_length = index - string_start;
        if (next < length && data[next] == ':' && key_length > 0 &&
            key_length < sizeof(last_key)) {
            memcpy(last_key, data + string_start, key_length);
            last_key[key_length] = '\0';
        }
    }
    *inside_string = in_string;
    for (size_t index = 0;
         index < sizeof(safe_keys) / sizeof(safe_keys[0]); ++index)
        if (strcmp(last_key, safe_keys[index]) == 0) return safe_keys[index];
    return "unclassified";
}

static void log_invalid_config_shape(const response_buffer_t *response,
                                     int status,
                                     easyiot_parse_result_t parsed)
{
    const char *first_nul = memchr(response->data, '\0', response->used);
    const size_t first_nul_offset =
        first_nul ? (size_t)(first_nul - response->data) : response->used;
    size_t nul_count = 0;
    for (size_t index = 0; index < response->used; ++index)
        if (response->data[index] == '\0') ++nul_count;
    bool nul_at_event_boundary = false;
    for (size_t index = 0;
         index < response->data_event_count &&
         index < sizeof(response->data_event_ends) /
                     sizeof(response->data_event_ends[0]);
         ++index)
        if (first_nul && response->data_event_ends[index] == first_nul_offset)
            nul_at_event_boundary = true;
    bool nul_inside_string = false;
    const char *nul_key = first_nul
                              ? safe_config_key_at(response->data,
                                                   response->used,
                                                   first_nul_offset,
                                                   &nul_inside_string)
                              : "none";
    ESP_LOGW(TAG,
             "Local config parse failed: %s (status=%d bytes=%u declared=%lld "
             "content_json=%s chunked=%s object_end=%s embedded_nul=%s "
             "first_nul=%u nul_count=%u nul_inside_string=%s nul_key=%s "
             "data_events=%u incoming_nuls=%u events_with_nul=%u "
             "event_lengths=%u/%u/%u/%u event_boundary=%s)",
             easyiot_parse_result_text(parsed), status,
             (unsigned)response->used, (long long)response->declared_length,
             response->content_type_seen && response->content_type_json
                 ? "yes"
                 : "no",
             response->chunked ? "yes" : "no",
             response_ends_with_object(response) ? "yes" : "no",
             first_nul ? "yes" : "no", (unsigned)first_nul_offset,
             (unsigned)nul_count, nul_inside_string ? "yes" : "no", nul_key,
             (unsigned)response->data_event_count,
             (unsigned)response->incoming_nul_count,
             (unsigned)response->data_events_with_nul,
             (unsigned)response->data_event_lengths[0],
             (unsigned)response->data_event_lengths[1],
             (unsigned)response->data_event_lengths[2],
             (unsigned)response->data_event_lengths[3],
             nul_at_event_boundary ? "yes" : "no");
}

static easyiot_session_state_t fetch_config_once(
    const easyiot_session_request_t *session, easyiot_config_t *output,
    const char **detail, bool allow_busy_retry, int64_t *observed_us)
{
    response_buffer_t response;
    int status;
    transport_failure_info_t failure;
    esp_err_t result = perform_authenticated_with_busy_retry(
        session, "/config", HTTP_METHOD_GET, NULL, &response, &status,
        &failure, allow_busy_retry);
    if (result != ESP_OK) {
        ESP_LOGW(TAG, "Local config request failed: %s", esp_err_to_name(result));
        const easyiot_session_state_t state = transport_state(result, &failure);
        *detail = transport_detail(state, false);
        return state;
    }
    if (response.too_large) {
        *detail = "Device response is too large";
        return EASYIOT_SESSION_RESPONSE_TOO_LARGE;
    }
    easyiot_session_state_t state = easyiot_session_state_for_http_status(status);
    if (state != EASYIOT_SESSION_CONFIG_READY) {
        *detail = http_detail(state);
        return state;
    }
    size_t config_length = response.used;
    const easyiot_config_normalize_result_t normalized =
        easyiot_config_normalize(response.data, &config_length);
    if (normalized == EASYIOT_CONFIG_NORMALIZE_REJECTED_NUL) {
        log_invalid_config_shape(&response, status,
                                 EASYIOT_PARSE_MALFORMED_JSON);
        *detail = "Device configuration is invalid";
        return EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR;
    }
    const easyiot_config_payload_kind_t payload_kind =
        easyiot_config_payload_kind(response.data, config_length);
    if (payload_kind == EASYIOT_CONFIG_PAYLOAD_EMPTY) {
        ESP_LOGW(TAG, "Local config rejected: empty response");
        *detail = "Device returned an empty configuration";
        return EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR;
    }
    if (payload_kind == EASYIOT_CONFIG_PAYLOAD_OTHER) {
        ESP_LOGW(TAG, "Local config rejected: non-JSON response");
        *detail = "Device returned a non-JSON configuration";
        return EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR;
    }
    easyiot_parse_result_t parsed =
        easyiot_parse_config(response.data, config_length, output);
    if (parsed != EASYIOT_PARSE_OK) {
        log_invalid_config_shape(&response, status, parsed);
        *detail = "Device configuration is invalid";
        return EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR;
    }
    if (normalized == EASYIOT_CONFIG_NORMALIZE_REMOVED_SEPARATOR_NUL)
        ESP_LOGW(TAG,
                 "Accepted local configuration after removing one "
                 "out-of-string NUL separator byte");
    if (session->advertised_hardware_id[0] &&
        strcmp(session->advertised_hardware_id, output->chip_id) != 0) {
        *detail = "Discovered device identity changed";
        return EASYIOT_SESSION_IDENTITY_MISMATCH;
    }
    *detail = "Device configuration loaded";
    if (observed_us) *observed_us = response.request_started_us;
    return EASYIOT_SESSION_CONFIG_READY;
}

static easyiot_session_state_t fetch_config(
    const easyiot_session_request_t *session, easyiot_config_t *output,
    const char **detail, bool allow_foreground_retries, int64_t *observed_us)
{
    easyiot_session_state_t state = fetch_config_once(
        session, output, detail, allow_foreground_retries, observed_us);
    if (!allow_foreground_retries ||
        !easyiot_session_protocol_retry_allowed(state, 0))
        return state;
    ESP_LOGW(TAG, "Retrying invalid local configuration once");
    vTaskDelay(pdMS_TO_TICKS(150));
    return fetch_config_once(session, output, detail,
                             allow_foreground_retries, observed_us);
}

static void process_config(easyiot_session_request_t *request)
{
    publish_config(request, request->advertised_hardware_id,
                   EASYIOT_SESSION_AUTHENTICATING, "Authenticating");
    const char *detail = NULL;
    int64_t observed_us = 0;
    easyiot_session_state_t state =
        fetch_config(request, &s_parsed_config, &detail, true, &observed_us);
    if (state != EASYIOT_SESSION_CONFIG_READY) {
        if (request->automatic_restore &&
            easyiot_session_automatic_restore_retry_allowed(
                state, request->automatic_restore_attempt))
            schedule_restore_retry(request);
        else {
            clear_restore_retry(request);
            if (request->automatic_restore &&
                state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR &&
                request->automatic_restore_attempt >=
                    EASYIOT_SESSION_CONFIG_RESTORE_RETRY_MAX)
                ESP_LOGW(TAG,
                         "Automatic restore stopped after %u malformed "
                         "configuration retries",
                         (unsigned)request->automatic_restore_attempt);
        }
        publish_config(request, request->advertised_hardware_id, state, detail);
        return;
    }
    clear_restore_retry(request);
    size_t controls = 0;
    for (size_t i = 0; i < s_parsed_config.feature_count; ++i)
        if (s_parsed_config.features[i].milestone_binary_control) ++controls;
    if (install_session(request, &s_parsed_config, observed_us) < 0) {
        publish_config(request, s_parsed_config.chip_id,
                       EASYIOT_SESSION_CAPACITY_REACHED,
                       "Eight active-device limit reached");
        return;
    }
    easyiot_session_event_t event = {
        .state = EASYIOT_SESSION_CONFIG_READY,
        .feature_count = s_parsed_config.feature_count,
        .milestone_binary_count = controls,
        .dashboard_feature_count = dashboard_feature_count(&s_parsed_config),
        .automatic_restore = request->automatic_restore,
    };
    set_hardware_id(&event, s_parsed_config.chip_id);
    strlcpy(event.detail, detail, sizeof(event.detail));
    publish_event(&event);
}

static bool control_context(const char *id, const char *stable_id,
                            easyiot_session_request_t *request,
                            easyiot_feature_t *feature, uint8_t *slot_index,
                            uint32_t *generation)
{
    bool found = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    int index = find_slot_locked(id);
    if (index >= 0) {
        session_slot_t *slot = &s_slots[index];
        for (size_t i = 0; i < slot->config.feature_count; ++i) {
            if (slot->config.features[i].milestone_binary_control &&
                strcmp(slot->config.features[i].id, stable_id) == 0) {
                *request = slot->request;
                *feature = slot->config.features[i];
                *slot_index = (uint8_t)index;
                *generation = slot->generation;
                found = true;
                break;
            }
        }
    }
    xSemaphoreGive(s_slots_mutex);
    return found;
}

static void process_control(const char *id, const char *stable_id,
                            int32_t requested)
{
    easyiot_session_request_t request = {0};
    easyiot_feature_t previous = {0};
    uint8_t slot_index = 0;
    uint32_t generation = 0;
    if (!control_context(id, stable_id, &request, &previous, &slot_index,
                         &generation)) {
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        "Control is not part of the active device", stable_id,
                        requested, false, 0);
        return;
    }
    publish_control(id, EASYIOT_SESSION_COMMAND_PENDING,
                    "Waiting for device confirmation", stable_id, requested,
                    true, previous.numeric_state);
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddStringToObject(json, "id", stable_id) ||
        !cJSON_AddNumberToObject(json, "state", requested)) {
        cJSON_Delete(json);
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        "Could not create the control request", stable_id,
                        requested, false, 0);
        secure_zero(&request, sizeof(request));
        return;
    }
    char *body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (!body) {
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        "Could not create the control request", stable_id,
                        requested, false, 0);
        secure_zero(&request, sizeof(request));
        return;
    }
    response_buffer_t response;
    int status;
    transport_failure_info_t failure;
    esp_err_t performed = perform_authenticated_with_busy_retry(
        &request, "/actuators/control", HTTP_METHOD_POST, body, &response,
        &status, &failure, true);
    cJSON_free(body);
    if (performed != ESP_OK || response.too_large) {
        const easyiot_session_state_t transport =
            transport_state(performed, &failure);
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        performed != ESP_OK
                            ? transport_detail(transport, true)
                            : "Device response is too large",
                        stable_id, requested, false, 0);
        record_diagnostics(performed != ESP_OK
                               ? transport
                               : EASYIOT_SESSION_RESPONSE_TOO_LARGE);
        secure_zero(&request, sizeof(request));
        return;
    }
    easyiot_session_state_t post = easyiot_session_state_for_http_status(status);
    if (post != EASYIOT_SESSION_CONFIG_READY) {
        publish_control(id, post, http_detail(post), stable_id, requested,
                        false, 0);
        secure_zero(&request, sizeof(request));
        return;
    }
    const char *detail = NULL;
    int64_t observed_us = 0;
    easyiot_session_state_t refresh =
        fetch_config(&request, &s_parsed_config, &detail, true, &observed_us);
    secure_zero(&request, sizeof(request));
    if (refresh != EASYIOT_SESSION_CONFIG_READY ||
        strcmp(s_parsed_config.chip_id, id) != 0) {
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        refresh == EASYIOT_SESSION_CONFIG_READY
                            ? "Device identity changed during confirmation"
                            : detail,
                        stable_id, requested, false, 0);
        record_diagnostics(refresh == EASYIOT_SESSION_CONFIG_READY
                               ? EASYIOT_SESSION_IDENTITY_MISMATCH
                               : refresh);
        return;
    }
    if (!generation_current(slot_index, generation)) {
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        "Device session changed during confirmation",
                        stable_id, requested, false, 0);
        return;
    }
    easyiot_feature_t actual = {0};
    bool found = false;
    for (size_t i = 0; i < s_parsed_config.feature_count; ++i) {
        if (s_parsed_config.features[i].milestone_binary_control &&
            strcmp(s_parsed_config.features[i].id, stable_id) == 0) {
            actual = s_parsed_config.features[i]; found = true; break;
        }
    }
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    if (s_slots[slot_index].active &&
        s_slots[slot_index].generation == generation) {
        s_slots[slot_index].config = s_parsed_config;
        s_slots[slot_index].firmware_observed_us = observed_us;
    }
    xSemaphoreGive(s_slots_mutex);
    if (!found) {
        publish_control(id, EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                        "Control disappeared from the device", stable_id,
                        requested, false, 0);
        return;
    }
    easyiot_session_state_t result = easyiot_session_command_state(
        true, actual.numeric_state, requested);
    publish_control(id, result,
                    result == EASYIOT_SESSION_COMMAND_CONFIRMED
                        ? "State confirmed by fresh device data"
                        : "Device reported a different state",
                    stable_id, requested, true, actual.numeric_state);
}

static void process_metadata_refresh(const char *id)
{
    easyiot_session_request_t request = {0};
    uint32_t generation = 0;
    uint32_t refresh_epoch = 0;
    uint8_t slot_index = 0;
    bool found = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    const int index = find_slot_locked(id);
    if (index >= 0) {
        request = s_slots[index].request;
        generation = s_slots[index].generation;
        refresh_epoch = easyiot_session_refresh_begin(
            &s_slots[index].refresh_health);
        slot_index = (uint8_t)index;
        found = true;
    }
    xSemaphoreGive(s_slots_mutex);
    if (!found) return;

    const char *detail = NULL;
    int64_t observed_us = 0;
    const easyiot_session_state_t state =
        fetch_config(&request, &s_parsed_config, &detail, false, &observed_us);
    secure_zero(&request, sizeof(request));
    const easyiot_session_background_refresh_action_t action =
        easyiot_session_background_refresh_action(state);
    if (action == EASYIOT_SESSION_BACKGROUND_REFRESH_DEFER) {
        /* The board deliberately returned HTTP 409 because its feature model
         * is in use. The round-robin scheduler will try this board again; do
         * not spam the normal log or replace truthful Diagnostics evidence. */
        ESP_LOGD(TAG, "Background metadata refresh deferred by device");
        return;
    }
    if (action != EASYIOT_SESSION_BACKGROUND_REFRESH_ACCEPT) {
        ESP_LOGW(TAG, "Background metadata refresh skipped: %s",
                 detail ? detail : "unknown error");
        if (action ==
            EASYIOT_SESSION_BACKGROUND_REFRESH_REACHABILITY_FAILURE) {
            xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
            session_slot_t *slot = &s_slots[slot_index];
            if (slot->active && slot->generation == generation) {
                const easyiot_session_refresh_failure_result_t result =
                    easyiot_session_refresh_failed(&slot->refresh_health,
                                                   refresh_epoch);
                if (result == EASYIOT_SESSION_REFRESH_FAILURE_COUNTED)
                    record_diagnostics(state);
                else if (result == EASYIOT_SESSION_REFRESH_FAILURE_OFFLINE)
                    publish(id, EASYIOT_SESSION_OFFLINE,
                            "Device failed consecutive local health checks",
                            0, 0);
            }
            xSemaphoreGive(s_slots_mutex);
        } else {
            record_diagnostics(state);
        }
        return;
    }
    if (!generation_current(slot_index, generation) ||
        strcmp(s_parsed_config.chip_id, id) != 0)
        return;

    bool changed = false;
    bool recovered = false;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    if (s_slots[slot_index].active &&
        s_slots[slot_index].generation == generation) {
        recovered = easyiot_session_reachability_confirmed(
            &s_slots[slot_index].refresh_health);
        changed = memcmp(&s_slots[slot_index].config, &s_parsed_config,
                         sizeof(s_parsed_config)) != 0;
        s_slots[slot_index].config = s_parsed_config;
        s_slots[slot_index].firmware_observed_us = observed_us;
    } else {
        found = false;
    }
    xSemaphoreGive(s_slots_mutex);
    if (!found || (!changed && !recovered)) return;

    size_t controls = 0;
    for (size_t feature = 0; feature < s_parsed_config.feature_count; ++feature)
        if (s_parsed_config.features[feature].milestone_binary_control)
            ++controls;
    publish(id, EASYIOT_SESSION_CONFIG_REFRESHED,
            recovered ? "Device reachable again"
                      : "Device metadata refreshed",
            s_parsed_config.feature_count,
            controls);
}

// Resolve a hostname once so the version/identity check and the update POST
// address the same IPv4 endpoint even if its mDNS answer changes between them.
static bool pin_update_address(easyiot_session_request_t *request)
{
    struct in_addr address;
    if (inet_pton(AF_INET, request->host, &address) == 1) return true;
    const struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *resolved = NULL;
    if (getaddrinfo(request->host, NULL, &hints, &resolved) != 0 || !resolved)
        return false;
    const struct sockaddr_in *peer = (const struct sockaddr_in *)resolved->ai_addr;
    bool ok = peer && resolved->ai_addrlen >= sizeof(*peer) &&
              inet_ntop(AF_INET, &peer->sin_addr, request->host, sizeof(request->host));
    freeaddrinfo(resolved);
    return ok;
}

static easyiot_session_update_result_t send_board_update(
    const board_update_command_t *command, easyiot_session_request_t *request)
{
    if (esp_timer_get_time() >= command->deadline_us ||
        !pin_update_address(request)) return EASYIOT_SESSION_UPDATE_REJECTED;

    const char *detail = NULL;
    if (fetch_config(request, &s_parsed_config, &detail, false, NULL) !=
            EASYIOT_SESSION_CONFIG_READY ||
        strcmp(s_parsed_config.chip_id, command->hardware_id) ||
        strcmp(s_parsed_config.firmware.installed, command->expected.installed) ||
        strcmp(s_parsed_config.firmware.variant, command->expected.variant) ||
        !generation_current(command->slot_index, command->generation) ||
        esp_timer_get_time() >= command->deadline_us)
        return EASYIOT_SESSION_UPDATE_REJECTED;

    // The board starts its own OTA after the HTTP connection closes. Only a
    // 401 Digest challenge may resend the POST. Never replay a busy response,
    // timeout, dropped connection or ambiguous server response.
    response_buffer_t response;
    transport_failure_info_t failure;
    int status;
    esp_err_t err = perform_authenticated(request, "/auto-update", HTTP_METHOD_POST,
                                          NULL, &response, &status, &failure, true);
    ESP_LOGI(TAG, "Board update POST: HTTP %d, transport %s", status, esp_err_to_name(err));
    return easyiot_session_update_http_result(err == ESP_OK, status);
}

static void process_board_update(const board_update_command_t *command)
{
    easyiot_session_request_t request = {0};
    uint32_t generation = 0;
    char id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1] = {0};
    easyiot_session_update_result_t result = EASYIOT_SESSION_UPDATE_REJECTED;
    if (copy_slot(command->slot_index, &request, &generation, id, sizeof(id)) &&
        generation == command->generation && !strcmp(id, command->hardware_id))
        result = send_board_update(command, &request);
    secure_zero(&request, sizeof(request));
    command->done(command->token, result);
}

static void session_task(void *context)
{
    (void)context;
    session_command_t command;
    for (;;) {
        if (xQueueReceive(s_commands, &command, portMAX_DELAY) != pdTRUE)
            continue;
        if (command.type == COMMAND_LOAD_CONFIG)
            process_config(&command.data.config);
        else if (command.type == COMMAND_CONTROL)
            process_control(command.data.control.hardware_id,
                            command.data.control.stable_id,
                            command.data.control.requested_state);
        else if (command.type == COMMAND_BOARD_UPDATE)
            process_board_update(&command.data.board_update);
        else
            process_metadata_refresh(command.data.refresh_hardware_id);
        secure_zero(&command, sizeof(command));
    }
}

static void metadata_refresh_task(void *context)
{
    (void)context;
    size_t cursor = 0;
    TickType_t last_metadata_refresh = xTaskGetTickCount();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(RESTORE_RETRY_POLL_INTERVAL_MS));
        easyiot_session_request_t retry = {0};
        if (take_due_restore_retry(&retry)) {
            session_command_t command = {.type = COMMAND_LOAD_CONFIG};
            command.data.config = retry;
            if (xQueueSend(s_commands, &command, 0) != pdTRUE) {
                ESP_LOGW(TAG, "Automatic restore queue is full");
                schedule_restore_retry(&retry);
            }
            secure_zero(&command, sizeof(command));
            secure_zero(&retry, sizeof(retry));
        }
        const TickType_t now = xTaskGetTickCount();
        if ((now - last_metadata_refresh) <
            pdMS_TO_TICKS(METADATA_REFRESH_INTERVAL_MS))
            continue;
        last_metadata_refresh = now;
        char id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1] = {0};
        if (!copy_next_active_id(&cursor, id, sizeof(id))) continue;
        session_command_t command = {.type = COMMAND_REFRESH_METADATA};
        strlcpy(command.data.refresh_hardware_id, id,
                sizeof(command.data.refresh_hardware_id));
        if (xQueueSend(s_commands, &command, 0) != pdTRUE)
            ESP_LOGW(TAG, "Metadata refresh queue is full");
    }
}

static void sse_task(void *context)
{
    uint8_t index = ((session_slot_t *)context)->index;
    uint8_t attempt = 0;
    bool had_live_stream = false;
    for (;;) {
        easyiot_session_request_t request = {0};
        char id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1] = {0};
        uint32_t generation = 0;
        if (!copy_slot(index, &request, &generation, id, sizeof(id))) {
            attempt = 0;
            had_live_stream = false;
            (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        if (!had_live_stream && attempt == 0)
            publish(id, EASYIOT_SESSION_LIVE_CONNECTING,
                    "Connecting live updates", 0, 0);
        sse_connection_t connection = {
            .generation = generation, .slot_index = index,
        };
        easyiot_sse_parser_init(&connection.parser);
        int status = 0;
        esp_err_t result = perform_sse(&request, &connection, &status);
        secure_zero(&request, sizeof(request));
        if (!generation_current(index, generation)) {
            attempt = 0;
            had_live_stream = false;
            continue;
        }
        if (status == 401) {
            publish(id, EASYIOT_SESSION_AUTH_FAILED,
                    "Live-update credentials were rejected", 0, 0);
            (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            attempt = 0;
            had_live_stream = false;
            continue;
        }
        if (status == 200 && !connection.content_type_valid)
            publish(id, EASYIOT_SESSION_PROTOCOL_ERROR,
                    "Device returned an invalid live-update stream", 0, 0);
        else if (connection.parse_failed)
            publish(id, EASYIOT_SESSION_PROTOCOL_ERROR,
                    "Live-update data exceeded protocol limits", 0, 0);
        else if (connection.online_published) {
            /* EasyIot sends SSE only when a feature changes and currently has
             * no heartbeat. Keep TCP probes substantially shorter than the
             * application read timeout so a dead peer is still detected while
             * a healthy quiet stream avoids frequent Digest reconnects. If the
             * read bound expires anyway, reconnect without presenting normal
             * silence as a user-visible failure. A following connection failure
             * still enters explicit bounded recovery. */
            had_live_stream = true;
            attempt = easyiot_session_retry_attempt_after_stream(true,
                                                                  attempt);
            continue;
        }
        else {
            if (result != ESP_OK)
                ESP_LOGW(TAG, "Live-update connection ended: %s",
                         esp_err_to_name(result));
            publish(id, EASYIOT_SESSION_LIVE_RECONNECTING,
                    "Live updates interrupted; state may be stale", 0, 0);
        }
        uint32_t delay = easyiot_session_retry_delay_ms(attempt, esp_random());
        attempt = easyiot_session_retry_attempt_after_stream(false, attempt);
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(delay)) > 0) {
            attempt = 0;
            had_live_stream = false;
        }
    }
}

esp_err_t easyiot_session_init(void)
{
    if (s_commands || s_events || s_slots_mutex || s_slots ||
        s_restore_retries || s_response_data)
        return ESP_ERR_INVALID_STATE;
    log_memory("before session init");
    s_commands = xQueueCreate(COMMAND_QUEUE_LENGTH, sizeof(session_command_t));
    s_events = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(easyiot_session_event_t));
    s_slots_mutex = xSemaphoreCreateMutex();
    s_slots = heap_caps_calloc(EASYIOT_SESSION_ACTIVE_MAX,
                               sizeof(session_slot_t),
                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_slots)
        s_slots = heap_caps_calloc(EASYIOT_SESSION_ACTIVE_MAX,
                                   sizeof(session_slot_t), MALLOC_CAP_8BIT);
    s_restore_retries = heap_caps_calloc(EASYIOT_SESSION_ACTIVE_MAX,
                                         sizeof(restore_retry_t),
                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_restore_retries)
        s_restore_retries = heap_caps_calloc(EASYIOT_SESSION_ACTIVE_MAX,
                                             sizeof(restore_retry_t),
                                             MALLOC_CAP_8BIT);
    s_response_data = heap_caps_calloc(1, EASYIOT_CONFIG_MAX_BYTES + 1,
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_response_data)
        s_response_data = heap_caps_calloc(1, EASYIOT_CONFIG_MAX_BYTES + 1,
                                           MALLOC_CAP_8BIT);
    ESP_RETURN_ON_FALSE(s_commands && s_events && s_slots_mutex && s_slots &&
                            s_restore_retries && s_response_data,
                        ESP_ERR_NO_MEM, TAG, "Creating session resources failed");
    ESP_RETURN_ON_FALSE(create_session_task(
                            session_task, "easyiot_http", SESSION_TASK_STACK,
                            NULL, 4, NULL) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "Creating session task failed");
    ESP_RETURN_ON_FALSE(
        create_session_task(metadata_refresh_task, "easyiot_metadata",
                            METADATA_TASK_STACK, NULL, 3, NULL) == pdPASS,
        ESP_ERR_NO_MEM, TAG, "Creating metadata refresh task failed");
    for (uint8_t i = 0; i < EASYIOT_SESSION_ACTIVE_MAX; ++i) {
        s_slots[i].index = i;
        char name[16];
        snprintf(name, sizeof(name), "easyiot_sse_%u", (unsigned)i);
        ESP_RETURN_ON_FALSE(
            create_session_task(sse_task, name, SSE_TASK_STACK, &s_slots[i],
                                4, &s_slots[i].sse_task) == pdPASS,
            ESP_ERR_NO_MEM, TAG, "Creating SSE task failed");
    }
    log_memory("after session init");
    return ESP_OK;
}

esp_err_t easyiot_session_request_config(const easyiot_session_request_t *request)
{
    if (!s_commands) return ESP_ERR_INVALID_STATE;
    if (!request || !easyiot_session_host_valid(request->host) ||
        !request->port ||
        !easyiot_session_credentials_valid(request->username, request->password))
        return ESP_ERR_INVALID_ARG;
    session_command_t command = {.type = COMMAND_LOAD_CONFIG};
    command.data.config = *request;
    esp_err_t result = xQueueSend(s_commands, &command, 0) == pdTRUE
                           ? ESP_OK : ESP_ERR_NO_MEM;
    secure_zero(&command, sizeof(command));
    return result;
}

esp_err_t easyiot_session_request_control(const char *hardware_id,
                                          const char *stable_id,
                                          int32_t requested_state)
{
    if (!s_commands) return ESP_ERR_INVALID_STATE;
    if (!hardware_id || !hardware_id[0] ||
        strnlen(hardware_id, EASYIOT_SESSION_HARDWARE_ID_MAX + 1) >
            EASYIOT_SESSION_HARDWARE_ID_MAX ||
        !easyiot_session_control_input_valid(stable_id, requested_state))
        return ESP_ERR_INVALID_ARG;
    session_command_t command = {.type = COMMAND_CONTROL};
    strlcpy(command.data.control.hardware_id, hardware_id,
            sizeof(command.data.control.hardware_id));
    strlcpy(command.data.control.stable_id, stable_id,
            sizeof(command.data.control.stable_id));
    command.data.control.requested_state = requested_state;
    return xQueueSend(s_commands, &command, 0) == pdTRUE
               ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t easyiot_session_request_board_update(
    const char *hardware_id, const easyiot_board_firmware_t *expected,
    uint32_t token, easyiot_session_update_callback_t done)
{
    if (!hardware_id || !hardware_id[0] ||
        strnlen(hardware_id, EASYIOT_SESSION_HARDWARE_ID_MAX + 1) >
            EASYIOT_SESSION_HARDWARE_ID_MAX || !done || !expected ||
        !expected->installed[0] || !expected->variant[0] ||
        !memchr(expected->installed, 0, sizeof(expected->installed)) ||
        !memchr(expected->variant, 0, sizeof(expected->variant)))
        return ESP_ERR_INVALID_ARG;
    if (!s_commands || !s_slots_mutex) return ESP_ERR_INVALID_STATE;

    session_command_t command = {.type = COMMAND_BOARD_UPDATE};
    board_update_command_t *update = &command.data.board_update;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    const int index = find_slot_locked(hardware_id);
    if (index >= 0) {
        update->slot_index = (uint8_t)index;
        update->generation = s_slots[index].generation;
    }
    xSemaphoreGive(s_slots_mutex);
    if (index < 0) return ESP_ERR_NOT_FOUND;
    strlcpy(update->hardware_id, hardware_id, sizeof(update->hardware_id));
    update->expected = *expected;
    update->token = token;
    update->done = done;
    update->deadline_us = esp_timer_get_time() + BOARD_UPDATE_MAX_QUEUE_AGE_US;
    return xQueueSend(s_commands, &command, 0) == pdTRUE ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t easyiot_session_request_cached_config(const char *hardware_id,
                                                const char *firmware)
{
    if (!hardware_id || !hardware_id[0] ||
        strnlen(hardware_id, EASYIOT_SESSION_HARDWARE_ID_MAX + 1) >
            EASYIOT_SESSION_HARDWARE_ID_MAX ||
        (firmware && strnlen(firmware, 24) >= 24))
        return ESP_ERR_INVALID_ARG;
    if (!s_slots_mutex) return ESP_ERR_INVALID_STATE;

    easyiot_session_event_t event = {
        .state = EASYIOT_SESSION_CONFIG_READY,
    };
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    const int index = find_slot_locked(hardware_id);
    if (index < 0) {
        xSemaphoreGive(s_slots_mutex);
        return ESP_ERR_NOT_FOUND;
    }
    const easyiot_config_t *config = &s_slots[index].config;
    if (firmware && firmware[0])
        strlcpy(s_slots[index].request.advertised_firmware, firmware,
                sizeof(s_slots[index].request.advertised_firmware));
    event.feature_count = config->feature_count;
    for (size_t feature = 0; feature < config->feature_count; ++feature)
        if (config->features[feature].milestone_binary_control)
            ++event.milestone_binary_count;
    event.dashboard_feature_count = dashboard_feature_count(config);
    set_hardware_id(&event, config->chip_id);
    strlcpy(event.detail, "Using active local session", sizeof(event.detail));
    xSemaphoreGive(s_slots_mutex);
    publish_event(&event);
    return ESP_OK;
}

esp_err_t easyiot_session_release(const char *hardware_id)
{
    if (!hardware_id || !hardware_id[0] ||
        strnlen(hardware_id, EASYIOT_SESSION_HARDWARE_ID_MAX + 1) >
            EASYIOT_SESSION_HARDWARE_ID_MAX)
        return ESP_ERR_INVALID_ARG;
    if (!s_slots_mutex) return ESP_ERR_INVALID_STATE;

    easyiot_session_request_t retry_key = {0};
    strlcpy(retry_key.advertised_hardware_id, hardware_id,
            sizeof(retry_key.advertised_hardware_id));
    clear_restore_retry(&retry_key);
    secure_zero(&retry_key, sizeof(retry_key));

    TaskHandle_t sse_task = NULL;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    const int index = find_slot_locked(hardware_id);
    if (index < 0) {
        xSemaphoreGive(s_slots_mutex);
        return ESP_ERR_NOT_FOUND;
    }
    session_slot_t *slot = &s_slots[index];
    slot->active = false;
    ++slot->generation;
    memset(&slot->refresh_health, 0, sizeof(slot->refresh_health));
    secure_zero(&slot->request, sizeof(slot->request));
    memset(&slot->config, 0, sizeof(slot->config));
    sse_task = slot->sse_task;
    xSemaphoreGive(s_slots_mutex);
    if (sse_task) xTaskNotifyGive(sse_task);
    return ESP_OK;
}

bool easyiot_session_receive(easyiot_session_event_t *event, TickType_t timeout)
{
    return event && s_events && xQueueReceive(s_events, event, timeout) == pdTRUE;
}

esp_err_t easyiot_session_board_firmware(const char *hardware_id,
                                         easyiot_board_firmware_t *out)
{
    return easyiot_session_board_firmware_observed(hardware_id, out, NULL);
}

esp_err_t easyiot_session_board_firmware_observed(const char *hardware_id,
    easyiot_board_firmware_t *out, int64_t *observed_us)
{
    if (!hardware_id || !out || !s_slots_mutex) return ESP_ERR_INVALID_ARG;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    const int index = find_slot_locked(hardware_id);
    if (index >= 0) {
        *out = s_slots[index].config.firmware;
        if (observed_us) *observed_us = s_slots[index].firmware_observed_us;
    }
    xSemaphoreGive(s_slots_mutex);
    return index >= 0 ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t easyiot_session_copy_config(const char *hardware_id,
                                      easyiot_config_t *output)
{
    if (!hardware_id || !output) return ESP_ERR_INVALID_ARG;
    if (!s_slots_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    int index = find_slot_locked(hardware_id);
    if (index < 0) { xSemaphoreGive(s_slots_mutex); return ESP_ERR_NOT_FOUND; }
    *output = s_slots[index].config;
    xSemaphoreGive(s_slots_mutex);
    return ESP_OK;
}

esp_err_t easyiot_session_copy_active_request(
    const char *hardware_id, easyiot_session_request_t *output)
{
    if (!hardware_id || !output) return ESP_ERR_INVALID_ARG;
    if (!s_slots_mutex) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    int index = find_slot_locked(hardware_id);
    if (index < 0) { xSemaphoreGive(s_slots_mutex); return ESP_ERR_NOT_FOUND; }
    *output = s_slots[index].request;
    xSemaphoreGive(s_slots_mutex);
    return ESP_OK;
}

size_t easyiot_session_active_count(void)
{
    if (!s_slots_mutex) return 0;
    size_t count = 0;
    xSemaphoreTake(s_slots_mutex, portMAX_DELAY);
    for (size_t i = 0; i < EASYIOT_SESSION_ACTIVE_MAX; ++i)
        if (s_slots[i].active) ++count;
    xSemaphoreGive(s_slots_mutex);
    return count;
}

void easyiot_session_get_diagnostics(
    easyiot_session_diagnostics_t *diagnostics)
{
    if (!diagnostics) return;
    portENTER_CRITICAL(&s_diagnostics_mux);
    *diagnostics = s_diagnostics;
    portEXIT_CRITICAL(&s_diagnostics_mux);
}
