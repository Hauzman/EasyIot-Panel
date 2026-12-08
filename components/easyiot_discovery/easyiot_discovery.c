#include "easyiot_discovery.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mdns.h"

enum { EVENT_QUEUE_LENGTH = 2,
       DISCOVERY_TASK_STACK = 5120, QUERY_TIMEOUT_MS = 3000,
       QUERY_RETRY_DELAY_MS = 250 };
static const char *TAG = "easyiot_discovery";
static TaskHandle_t s_discovery_task;
static QueueHandle_t s_commands, s_events;

static void copy_text(char *out, size_t capacity, const char *value, size_t length)
{
    if (!out || !capacity) return;
    if (!value) { out[0] = '\0'; return; }
    if (length >= capacity) length = capacity - 1;
    memcpy(out, value, length); out[length] = '\0';
}

static void copy_txt(const mdns_result_t *result, const char *key,
                     char *out, size_t capacity)
{
    if (!out || !capacity) return;
    out[0] = '\0';
    const char *value = NULL;
    size_t length = 0;
    // The pinned mDNS parser supplies byte lengths. Never turn a truncated
    // version, variant, or hardware ID into a different valid string.
    if (!result->txt_value_len) return;
    for (size_t i = 0; i < result->txt_count; ++i) {
        if (!result->txt[i].key || strcasecmp(result->txt[i].key, key)) continue;
        if (value) return; // Ambiguous duplicate TXT key.
        value = result->txt[i].value;
        length = result->txt_value_len[i];
        if (!value || !length || length >= capacity || memchr(value, '\0', length)) return;
    }
    if (value) copy_text(out, capacity, value, length);
}

static void publish(easyiot_discovery_event_t *event)
{
    if (xQueueSend(s_events, event, 0) == pdTRUE) return;
    // The single discovery worker owns both buffers, including during queue overflow.
    static EXT_RAM_BSS_ATTR easyiot_discovery_event_t discarded;
    (void)xQueueReceive(s_events, &discarded, 0);
    if (xQueueSend(s_events, event, 0) != pdTRUE)
        ESP_LOGE(TAG, "Discovery event queue remains full");
}

static void collect_results(easyiot_discovery_list_t *list,
                            const mdns_result_t *results)
{
    for (const mdns_result_t *result = results; result; result = result->next) {
        easyiot_discovered_device_t item = {0};
        copy_text(item.instance, sizeof(item.instance), result->instance_name,
                  result->instance_name ? strlen(result->instance_name) : 0);
        copy_text(item.hostname, sizeof(item.hostname), result->hostname,
                  result->hostname ? strlen(result->hostname) : 0);
        for (const mdns_ip_addr_t *address = result->addr; address;
             address = address->next) {
            if (address->addr.type == ESP_IPADDR_TYPE_V4) {
                snprintf(item.ipv4, sizeof(item.ipv4), IPSTR,
                         IP2STR(&address->addr.u_addr.ip4));
                break;
            }
        }
        item.port = result->port;
        copy_txt(result, "hardwareId", item.hardware_id,
                 sizeof(item.hardware_id));
        copy_txt(result, "firmware", item.firmware, sizeof(item.firmware));
        copy_txt(result, "mcu", item.mcu, sizeof(item.mcu));
        (void)easyiot_discovery_add(list, &item);
    }
}

static void discover(uint64_t network_id)
{
    // This event is several kilobytes at the configured device limit. The
    // discovery task is its only owner, so keep it in static storage instead of
    // consuming most of the task stack before the mDNS query even begins.
    static EXT_RAM_BSS_ATTR easyiot_discovery_event_t event;
    memset(&event, 0, sizeof(event));
    event.network_id = network_id;
    event.state = EASYIOT_DISCOVERY_SCANNING;
    static const char searching[] = "Searching for EasyIot devices";
    copy_text(event.detail, sizeof(event.detail), searching, sizeof(searching) - 1);
    publish(&event);
    bool query_succeeded = false;
    esp_err_t last_error = ESP_FAIL;
    size_t completed_attempts = 0;
    do {
        mdns_result_t *results = NULL;
        last_error = mdns_query_ptr("_bhonofre", "_tcp", QUERY_TIMEOUT_MS,
                                    EASYIOT_DISCOVERY_MAX, &results);
        ++completed_attempts;
        if (last_error == ESP_OK) {
            query_succeeded = true;
            collect_results(&event.list, results);
        }
        mdns_query_results_free(results);
        if (easyiot_discovery_should_retry(completed_attempts,
                                           event.list.count))
            vTaskDelay(pdMS_TO_TICKS(QUERY_RETRY_DELAY_MS));
    } while (easyiot_discovery_should_retry(completed_attempts,
                                             event.list.count));
    if (!query_succeeded) {
        event.state = EASYIOT_DISCOVERY_FAILED;
        static const char failed[] = "EasyIot discovery failed";
        copy_text(event.detail, sizeof(event.detail), failed, sizeof(failed) - 1);
    } else {
        event.state = EASYIOT_DISCOVERY_RESULTS;
        snprintf(event.detail, sizeof(event.detail), "%u EasyIot device%s found",
                 (unsigned)event.list.count, event.list.count == 1 ? "" : "s");
    }
    publish(&event);
}

static void discovery_task(void *context)
{
    (void)context;
    uint64_t network_id;
    for (;;) {
        if (xQueueReceive(s_commands, &network_id, portMAX_DELAY) == pdTRUE)
            discover(network_id);
    }
}

esp_err_t easyiot_discovery_init(void)
{
    if (s_commands || s_events) return ESP_ERR_INVALID_STATE;
    s_commands = xQueueCreate(1, sizeof(uint64_t));
    s_events = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(easyiot_discovery_event_t));
    ESP_RETURN_ON_FALSE(s_commands && s_events, ESP_ERR_NO_MEM, TAG,
                        "Creating discovery queues failed");
    ESP_RETURN_ON_ERROR(mdns_init(), TAG, "mDNS initialization failed");
    ESP_RETURN_ON_FALSE(xTaskCreate(discovery_task, "easyiot_mdns",
                                    DISCOVERY_TASK_STACK, NULL, 4,
                                    &s_discovery_task) == pdPASS,
                        ESP_ERR_NO_MEM, TAG, "Creating discovery task failed");
    return ESP_OK;
}

uint32_t easyiot_discovery_task_stack_headroom_bytes(void)
{
    return s_discovery_task
               ? (uint32_t)uxTaskGetStackHighWaterMark(s_discovery_task)
               : UINT32_MAX;
}

esp_err_t easyiot_discovery_request(uint64_t network_id)
{
    if (!s_commands || !network_id) return ESP_ERR_INVALID_STATE;
    // Keep the latest requested network while a bounded mDNS query is running.
    return xQueueOverwrite(s_commands, &network_id) == pdPASS ? ESP_OK : ESP_FAIL;
}

bool easyiot_discovery_receive(easyiot_discovery_event_t *event, TickType_t wait)
{
    return event && s_events && xQueueReceive(s_events, event, wait) == pdTRUE;
}
