#include "panel_environment.h"

#include <string.h>

#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum {
    ENVIRONMENT_UART = UART_NUM_2,
    ENVIRONMENT_TX_GPIO = 19,
    ENVIRONMENT_RX_GPIO = 20,
    ENVIRONMENT_BAUD = 115200,
    ENVIRONMENT_RX_BUFFER = 512,
    ENVIRONMENT_EVENT_QUEUE = 8,
    ENVIRONMENT_STALE_MS = 15000,
};

static const char *TAG = "panel_environment";
static TaskHandle_t s_environment_task;
static QueueHandle_t s_events;
static bool s_ack_failure_reported;
static panel_environment_health_t s_health;
static portMUX_TYPE s_health_mux = portMUX_INITIALIZER_UNLOCKED;

static void note_health(panel_environment_kind_t kind)
{
    portENTER_CRITICAL(&s_health_mux);
    panel_environment_health_note(&s_health, kind);
    portEXIT_CRITICAL(&s_health_mux);
}

static void expire_health(uint32_t expired_mask)
{
    if (expired_mask == 0) return;
    portENTER_CRITICAL(&s_health_mux);
    panel_environment_health_expire(&s_health, expired_mask);
    portEXIT_CRITICAL(&s_health_mux);
}

static void publish(const panel_environment_event_t *event)
{
    if (!s_events || !event) return;
    if (xQueueSend(s_events, event, 0) == pdTRUE) return;
    panel_environment_event_t discarded;
    (void)xQueueReceive(s_events, &discarded, 0);
    (void)xQueueSend(s_events, event, 0);
}

typedef struct {
    panel_environment_freshness_t *freshness;
} reading_context_t;

static void reading_received(const panel_environment_reading_t *reading,
                             void *context)
{
    reading_context_t *reading_context = (reading_context_t *)context;
    panel_environment_event_t event = {
        .state = PANEL_ENVIRONMENT_READING,
        .reading = *reading,
    };
    note_health(reading->kind);
    publish(&event);
    // Seeed's standalone communication example acknowledges every accepted
    // sensor frame with packet type 0 and the NUL-terminated "ACK" payload.
    // The larger basis example omits this, so retain the ACK for compatibility
    // with RP2040 revisions that wait for it; revisions that stream freely
    // safely ignore the otherwise defined command.
    static const uint8_t ack[] = {
        0x01, 0x04, 'A', 'C', 'K', 0x01, 0x00,
    };
    const int written = uart_write_bytes(ENVIRONMENT_UART, ack, sizeof(ack));
    if (written != (int)sizeof(ack)) {
        if (!s_ack_failure_reported) {
            ESP_LOGW(TAG, "RP2040 sensor acknowledgement failed");
            s_ack_failure_reported = true;
        }
    } else {
        s_ack_failure_reported = false;
    }
    if (reading_context && reading_context->freshness)
        panel_environment_freshness_note(
            reading_context->freshness, reading->kind,
            (uint64_t)(esp_timer_get_time() / 1000));
}

static void environment_task(void *context)
{
    (void)context;
    panel_environment_parser_t parser;
    panel_environment_parser_reset(&parser);
    uint8_t bytes[64];
    panel_environment_freshness_t freshness;
    panel_environment_freshness_reset(&freshness);
    reading_context_t reading_context = {.freshness = &freshness};

    // COBS encoding of the official one-byte RP2040 POWER_ON command (0xA4),
    // followed by the zero frame delimiter.
    static const uint8_t power_on[] = {0x02, 0xA4, 0x00};
    if (uart_write_bytes(ENVIRONMENT_UART, power_on, sizeof(power_on)) < 0)
        ESP_LOGW(TAG, "RP2040 sensor power-on command failed");

    for (;;) {
        const int length = uart_read_bytes(
            ENVIRONMENT_UART, bytes, sizeof(bytes), pdMS_TO_TICKS(250));
        if (length > 0)
            (void)panel_environment_parser_feed(
                &parser, bytes, (size_t)length, reading_received,
                &reading_context);
        const uint32_t expired = panel_environment_freshness_expire(
            &freshness, (uint64_t)(esp_timer_get_time() / 1000),
            ENVIRONMENT_STALE_MS);
        expire_health(expired);
        for (unsigned index = 0; index < PANEL_ENVIRONMENT_KIND_COUNT;
             ++index) {
            if ((expired & (UINT32_C(1) << index)) == 0) continue;
            const panel_environment_event_t event = {
                .state = PANEL_ENVIRONMENT_STALE,
                .reading = {
                    .kind = (panel_environment_kind_t)index,
                },
            };
            publish(&event);
        }
    }
}

esp_err_t panel_environment_init(void)
{
    ESP_RETURN_ON_FALSE(!s_events, ESP_ERR_INVALID_STATE, TAG,
                        "Environment service already initialized");
    s_events = xQueueCreate(ENVIRONMENT_EVENT_QUEUE,
                            sizeof(panel_environment_event_t));
    ESP_RETURN_ON_FALSE(s_events, ESP_ERR_NO_MEM, TAG,
                        "Environment event queue allocation failed");
    panel_environment_health_reset(&s_health);

    const uart_config_t config = {
        .baud_rate = ENVIRONMENT_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(
        uart_driver_install(ENVIRONMENT_UART, ENVIRONMENT_RX_BUFFER, 0, 0,
                            NULL, 0),
        TAG, "Environment UART driver install failed");
    ESP_RETURN_ON_ERROR(uart_param_config(ENVIRONMENT_UART, &config), TAG,
                        "Environment UART configuration failed");
    ESP_RETURN_ON_ERROR(
        uart_set_pin(ENVIRONMENT_UART, ENVIRONMENT_TX_GPIO,
                     ENVIRONMENT_RX_GPIO, UART_PIN_NO_CHANGE,
                     UART_PIN_NO_CHANGE),
        TAG, "Environment UART pin setup failed");

    const BaseType_t created = xTaskCreate(
        environment_task, "environment", 4096, NULL, 3,
        &s_environment_task);
    return created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

uint32_t panel_environment_task_stack_headroom_bytes(void)
{
    return s_environment_task
               ? (uint32_t)uxTaskGetStackHighWaterMark(s_environment_task)
               : UINT32_MAX;
}

bool panel_environment_receive(panel_environment_event_t *event,
                               TickType_t wait_ticks)
{
    return event && s_events &&
           xQueueReceive(s_events, event, wait_ticks) == pdTRUE;
}

void panel_environment_get_diagnostics(
    panel_environment_diagnostics_t *diagnostics)
{
    if (!diagnostics) return;
    portENTER_CRITICAL(&s_health_mux);
    diagnostics->state = panel_environment_health_state(&s_health);
    diagnostics->fresh_kind_count =
        panel_environment_health_fresh_count(&s_health);
    diagnostics->accepted_frame_count = s_health.accepted_frame_count;
    portEXIT_CRITICAL(&s_health_mux);
}
