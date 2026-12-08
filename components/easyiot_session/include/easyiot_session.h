#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef ESP_PLATFORM
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "easyiot_protocol.h"
#else
typedef int esp_err_t;
typedef uint32_t TickType_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define EASYIOT_SESSION_HOST_MAX 64
#define EASYIOT_SESSION_USERNAME_MAX 63
#define EASYIOT_SESSION_PASSWORD_MAX 63
#define EASYIOT_SESSION_HARDWARE_ID_MAX 32
#define EASYIOT_SESSION_ACTIVE_MAX 8
#define EASYIOT_SESSION_REFRESH_FAILURE_THRESHOLD 2
#define EASYIOT_SESSION_HTTP_BUSY_RETRY_MAX 16

typedef enum {
    EASYIOT_SESSION_AUTHENTICATING,
    EASYIOT_SESSION_CONFIG_READY,
    EASYIOT_SESSION_CONFIG_REFRESHED,
    EASYIOT_SESSION_AUTH_FAILED,
    EASYIOT_SESSION_BUSY,
    EASYIOT_SESSION_CAPACITY_REACHED,
    EASYIOT_SESSION_OFFLINE,
    EASYIOT_SESSION_TIMEOUT,
    EASYIOT_SESSION_NAME_RESOLUTION_FAILED,
    EASYIOT_SESSION_CONNECTION_REFUSED,
    EASYIOT_SESSION_HTTP_ERROR,
    EASYIOT_SESSION_RESPONSE_TOO_LARGE,
    EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR,
    EASYIOT_SESSION_PROTOCOL_ERROR,
    EASYIOT_SESSION_UNSUPPORTED_FEATURES,
    EASYIOT_SESSION_IDENTITY_MISMATCH,
    EASYIOT_SESSION_COMMAND_PENDING,
    EASYIOT_SESSION_COMMAND_CONFIRMED,
    EASYIOT_SESSION_COMMAND_UNCONFIRMED,
    EASYIOT_SESSION_LIVE_CONNECTING,
    EASYIOT_SESSION_LIVE_ONLINE,
    EASYIOT_SESSION_LIVE_UPDATE,
    EASYIOT_SESSION_LIVE_RECONNECTING,
} easyiot_session_state_t;

typedef enum {
    EASYIOT_SESSION_ISSUE_NONE,
    EASYIOT_SESSION_ISSUE_AUTHENTICATION,
    EASYIOT_SESSION_ISSUE_BUSY,
    EASYIOT_SESSION_ISSUE_CAPACITY,
    EASYIOT_SESSION_ISSUE_OFFLINE,
    EASYIOT_SESSION_ISSUE_TIMEOUT,
    EASYIOT_SESSION_ISSUE_NAME_RESOLUTION,
    EASYIOT_SESSION_ISSUE_CONNECTION_REFUSED,
    EASYIOT_SESSION_ISSUE_HTTP,
    EASYIOT_SESSION_ISSUE_RESPONSE,
    EASYIOT_SESSION_ISSUE_PROTOCOL,
    EASYIOT_SESSION_ISSUE_UNSUPPORTED,
    EASYIOT_SESSION_ISSUE_IDENTITY,
    EASYIOT_SESSION_ISSUE_COMMAND_UNCONFIRMED,
    EASYIOT_SESSION_ISSUE_LIVE_UPDATE,
} easyiot_session_issue_t;

typedef struct {
    uint32_t reconnect_count;
    /* Bounded HTTP 409 -> 2xx retries; not actuator state confirmation. */
    uint32_t busy_recovery_count;
    easyiot_session_issue_t last_issue;
} easyiot_session_diagnostics_t;

typedef enum {
    EASYIOT_SESSION_UPDATE_REJECTED,
    EASYIOT_SESSION_UPDATE_ACCEPTED,
    EASYIOT_SESSION_UPDATE_UNCONFIRMED,
} easyiot_session_update_result_t;

typedef void (*easyiot_session_update_callback_t)(
    uint32_t token, easyiot_session_update_result_t result);

easyiot_session_update_result_t easyiot_session_update_http_result(
    bool response_complete, int status);

typedef struct {
    uint32_t evidence_epoch;
    uint8_t failure_count;
    bool offline_published;
} easyiot_session_refresh_health_t;

typedef enum {
    EASYIOT_SESSION_REFRESH_FAILURE_STALE,
    EASYIOT_SESSION_REFRESH_FAILURE_COUNTED,
    EASYIOT_SESSION_REFRESH_FAILURE_OFFLINE,
} easyiot_session_refresh_failure_result_t;

typedef enum {
    EASYIOT_SESSION_BACKGROUND_REFRESH_ACCEPT,
    EASYIOT_SESSION_BACKGROUND_REFRESH_DEFER,
    EASYIOT_SESSION_BACKGROUND_REFRESH_REACHABILITY_FAILURE,
    EASYIOT_SESSION_BACKGROUND_REFRESH_REPORT_FAILURE,
} easyiot_session_background_refresh_action_t;

typedef struct {
    char host[EASYIOT_SESSION_HOST_MAX + 1];
    uint16_t port;
    char advertised_hardware_id[33];
    char advertised_firmware[24];
    char username[EASYIOT_SESSION_USERNAME_MAX + 1];
    char password[EASYIOT_SESSION_PASSWORD_MAX + 1];
    bool automatic_restore;
    uint8_t automatic_restore_attempt;
} easyiot_session_request_t;

/* A malformed saved-board snapshot receives four delayed restore attempts
 * after its initial request. Transport failures remain eligible for ongoing
 * low-rate recovery because reachability can return without user action. */
#define EASYIOT_SESSION_CONFIG_RESTORE_RETRY_MAX 4U

typedef struct {
    easyiot_session_state_t state;
    char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
    char detail[64];
    size_t feature_count;
    size_t milestone_binary_count;
    size_t dashboard_feature_count;
    char stable_id[24];
    int32_t requested_state;
    bool has_actual_state;
    int32_t actual_state;
    bool has_temperature;
    bool has_humidity;
    float temperature;
    float humidity;
    bool automatic_restore;
} easyiot_session_event_t;

easyiot_session_state_t easyiot_session_state_for_http_status(int status);
bool easyiot_session_host_valid(const char *host);
bool easyiot_session_credentials_valid(const char *username,
                                       const char *password);
bool easyiot_session_endpoint_matches(const char *known_host,
                                      uint16_t known_port,
                                      const char *candidate_host,
                                      uint16_t candidate_port);
bool easyiot_session_state_needs_discovery(easyiot_session_state_t state);
easyiot_session_state_t easyiot_session_state_for_transport(
    bool name_resolution_failed, bool timed_out, int socket_errno);
bool easyiot_session_state_is_unreachable(easyiot_session_state_t state);
bool easyiot_session_control_input_valid(const char *stable_id,
                                         int32_t requested_state);
easyiot_session_state_t easyiot_session_command_state(
    bool has_fresh_actual_state, int32_t actual_state,
    int32_t requested_state);
uint32_t easyiot_session_retry_delay_ms(uint8_t attempt, uint32_t random_value);
uint8_t easyiot_session_retry_attempt_after_stream(bool was_online,
                                                   uint8_t attempt);
uint32_t easyiot_session_refresh_begin(
    const easyiot_session_refresh_health_t *health);
easyiot_session_refresh_failure_result_t easyiot_session_refresh_failed(
    easyiot_session_refresh_health_t *health, uint32_t started_epoch);
bool easyiot_session_reachability_confirmed(
    easyiot_session_refresh_health_t *health);
easyiot_session_background_refresh_action_t
easyiot_session_background_refresh_action(easyiot_session_state_t state);
bool easyiot_session_protocol_retry_allowed(easyiot_session_state_t state,
                                            uint8_t attempt);
bool easyiot_session_automatic_restore_retry_allowed(
    easyiot_session_state_t state, uint8_t attempt);
uint32_t easyiot_session_automatic_restore_retry_delay_ms(uint8_t attempt);
bool easyiot_session_http_busy_retry_allowed(uint8_t attempt);
uint32_t easyiot_session_http_busy_retry_delay_ms(void);
easyiot_session_issue_t easyiot_session_issue_for_state(
    easyiot_session_state_t state);
easyiot_session_diagnostics_t easyiot_session_diagnostics_after_state(
    easyiot_session_diagnostics_t previous, easyiot_session_state_t state);
easyiot_session_diagnostics_t easyiot_session_diagnostics_after_busy_recovery(
    easyiot_session_diagnostics_t previous);

#ifdef ESP_PLATFORM
esp_err_t easyiot_session_init(void);
esp_err_t easyiot_session_request_config(
    const easyiot_session_request_t *request);
esp_err_t easyiot_session_request_control(const char *hardware_id,
                                          const char *stable_id,
                                          int32_t requested_state);
/* After a successful enqueue, done runs once on the serialized HTTP worker.
 * ACCEPTED only means the board accepted the request. */
esp_err_t easyiot_session_request_board_update(
    const char *hardware_id, const easyiot_board_firmware_t *expected,
    uint32_t token, easyiot_session_update_callback_t done);
esp_err_t easyiot_session_request_cached_config(const char *hardware_id,
                                                const char *firmware);
esp_err_t easyiot_session_release(const char *hardware_id);
bool easyiot_session_receive(easyiot_session_event_t *event,
                             TickType_t timeout);
esp_err_t easyiot_session_board_firmware(const char *hardware_id,
                                         easyiot_board_firmware_t *out);
/* observed_us is the request-start time of the successful /config read
 * that supplied out. Cached request replay and SSE do not advance it. */
esp_err_t easyiot_session_board_firmware_observed(const char *hardware_id,
    easyiot_board_firmware_t *out, int64_t *observed_us);
esp_err_t easyiot_session_copy_config(const char *hardware_id,
                                      easyiot_config_t *output);
esp_err_t easyiot_session_copy_active_request(
    const char *hardware_id, easyiot_session_request_t *output);
size_t easyiot_session_active_count(void);
void easyiot_session_get_diagnostics(
    easyiot_session_diagnostics_t *diagnostics);
#endif

#ifdef __cplusplus
}
#endif
