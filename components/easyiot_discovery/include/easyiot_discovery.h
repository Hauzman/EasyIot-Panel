#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef ESP_PLATFORM
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#else
typedef int esp_err_t;
typedef uint32_t TickType_t;
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define EASYIOT_DISCOVERY_MAX 12
typedef struct {
    char instance[65];
    char hostname[65];
    char ipv4[16];
    uint16_t port;
    char hardware_id[33];
    char firmware[24];
    char mcu[24];
} easyiot_discovered_device_t;
typedef struct {
    size_t count;
    easyiot_discovered_device_t devices[EASYIOT_DISCOVERY_MAX];
} easyiot_discovery_list_t;
typedef enum { EASYIOT_DISCOVERY_SCANNING, EASYIOT_DISCOVERY_RESULTS,
               EASYIOT_DISCOVERY_FAILED } easyiot_discovery_state_t;
typedef struct {
    easyiot_discovery_state_t state;
    uint64_t network_id;
    char detail[48];
    easyiot_discovery_list_t list;
} easyiot_discovery_event_t;
esp_err_t easyiot_discovery_init(void);
esp_err_t easyiot_discovery_request(uint64_t network_id);
bool easyiot_discovery_receive(easyiot_discovery_event_t *, TickType_t);
bool easyiot_discovery_add(easyiot_discovery_list_t *,
                           const easyiot_discovered_device_t *);
bool easyiot_discovery_should_retry(size_t completed_attempts,
                                    size_t accepted_results);
// Returns lifetime minimum free stack bytes, or UINT32_MAX before task creation.
uint32_t easyiot_discovery_task_stack_headroom_bytes(void);
#ifdef __cplusplus
}
#endif
