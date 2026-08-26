#include "panel_portal.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_http_server.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "panel_portal_access.h"
#include "panel_portal_dns.h"
#include "panel_portal_form.h"
#include "panel_portal_html.h"

enum {
    DNS_PORT = 53,
    DNS_BUFFER_SIZE = 300,
    DNS_TASK_STACK = 4096,
    HTTP_BODY_MAX = PANEL_PORTAL_FORM_MAX,
};

static const char *TAG = "panel_portal";
static httpd_handle_t s_server;
static TaskHandle_t s_dns_task;
static SemaphoreHandle_t s_dns_done;
static volatile int s_dns_socket = -1;
static panel_portal_config_t s_config;
static bool s_active;
static volatile panel_portal_status_t s_status = PANEL_PORTAL_READY;

static const char s_root_start[] =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<meta http-equiv='Content-Security-Policy' content=\"default-src 'none'; "
    "style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
    "form-action 'self'; base-uri 'none'\">"
    "<title>EasyIot Panel Setup</title><style>"
    "body{margin:0;background:#090d11;color:#e8edf2;font:16px system-ui}"
    "main{max-width:420px;margin:48px auto;padding:24px}"
    "h1{color:#9be000;font-size:26px}label{display:block;margin:18px 0 6px}"
    "input,.submit{box-sizing:border-box;width:100%;padding:14px;border-radius:9px}"
    "input{background:#111820;color:#fff;border:1px solid #35404b}"
    ".submit{margin-top:24px;background:#82bd00;color:#081000;border:0;font-weight:700}"
    ".wifi{display:grid;grid-template-columns:minmax(0,1fr) 46px;gap:8px}"
    ".search{box-sizing:border-box;width:46px;height:46px;border:1px solid #35404b;"
    "border-radius:9px;background:#111820;display:flex;align-items:center;justify-content:center}"
    ".search svg{width:24px;height:24px}.nets{max-height:150px;overflow:auto;"
    "margin:8px 0 2px;padding:5px;border:1px solid #27323d;border-radius:8px}"
    ".net{box-sizing:border-box;width:100%;margin:2px 0;padding:8px 10px;"
    "border-radius:6px;background:#111820;color:#e8edf2;border:1px solid #35404b;"
    "text-align:left;font-size:13px;font-weight:500}.lock{float:right;color:#9aa7b3}"
    ".hint{margin:3px 4px 6px}"
    "small{display:block;margin-top:18px;color:#9aa7b3}</style>"
    "<script>function pick(b){document.getElementById('s').value=b.dataset.s;"
    "document.getElementById('networks').hidden=true;"
    "document.getElementById('p').focus()}</script></head>"
    "<body><main><h1>EasyIot Panel</h1>";

static const char s_root_before_networks[] =
    "<p>Connect this panel to local Wi-Fi.</p>"
    "<form method=post action=/connect>"
    "<label for=s>Network name</label><div class=wifi>"
    "<input id=s name=ssid maxlength=32 required>"
    "<a class=search href='/?scan=1#networks' aria-label='Show nearby Wi-Fi networks'>"
    "<svg viewBox='0 0 24 24' fill=none aria-hidden=true>"
    "<circle cx=10.5 cy=10.5 r=6 stroke='#e8edf2' stroke-width=1.8>"
    "</circle><path d='M15 15l5 5' stroke='#9be000' stroke-width=2 "
    "stroke-linecap=round></path></svg></a></div>";

static const char s_networks_start[] =
    "<div id=networks class=nets><small class=hint>Nearby networks</small>";

static const char s_networks_empty[] =
    "<small class=hint>No networks found. You can enter one manually.</small>";

static const char s_networks_end[] = "</div>";

static const char s_root_after_networks[] =
    "<label for=p>Wi-Fi password</label>"
    "<input id=p name=password type=password maxlength=64>"
    "<button class=submit type=submit>Connect panel</button></form>"
    "<small>You can also type a hidden network name manually.</small>"
    "<small>The password stays on the panel and is saved only after connection succeeds.</small>"
    "</main></body></html>";

static bool socket_ipv4(const struct sockaddr_storage *address,
                        uint32_t *ipv4)
{
    if (!address || !ipv4) return false;
    if (address->ss_family == AF_INET) {
        const struct sockaddr_in *value =
            (const struct sockaddr_in *)address;
        *ipv4 = value->sin_addr.s_addr;
        return true;
    }
    if (address->ss_family == AF_INET6) {
        const struct sockaddr_in6 *value =
            (const struct sockaddr_in6 *)address;
        return panel_portal_mapped_ipv4(value->sin6_addr.s6_addr, ipv4);
    }
    return false;
}

static bool request_is_from_ap(httpd_req_t *request)
{
    const int socket_fd = httpd_req_to_sockfd(request);
    struct sockaddr_storage peer = {0};
    struct sockaddr_storage local = {0};
    socklen_t peer_length = sizeof(peer);
    socklen_t local_length = sizeof(local);
    const int peer_result = socket_fd < 0
                                ? -1
                                : getpeername(socket_fd,
                                              (struct sockaddr *)&peer,
                                              &peer_length);
    const int local_result = socket_fd < 0
                                 ? -1
                                 : getsockname(socket_fd,
                                               (struct sockaddr *)&local,
                                               &local_length);
    uint32_t peer_ipv4 = 0;
    uint32_t local_ipv4 = 0;
    const bool peer_allowed =
        peer_result == 0 && socket_ipv4(&peer, &peer_ipv4) &&
        panel_portal_source_allowed(peer_ipv4, s_config.ap_ipv4,
                                    s_config.ap_netmask);
    const bool local_allowed =
        local_result == 0 && socket_ipv4(&local, &local_ipv4) &&
        local_ipv4 == s_config.ap_ipv4;
    if (peer_allowed || local_allowed) return true;

    /* Do not log either address. The classification is enough to diagnose
     * lwIP/socket behavior without exposing client or network identity. */
    ESP_LOGW(TAG,
             "Portal request rejected: fd=%d peer_rc=%d peer_af=%d "
             "peer_ap=%d local_rc=%d local_af=%d local_ap=%d",
             socket_fd, peer_result, (int)peer.ss_family,
             peer_allowed ? 1 : 0, local_result, (int)local.ss_family,
             local_allowed ? 1 : 0);
    return false;
}

static esp_err_t deny_non_ap(httpd_req_t *request)
{
    httpd_resp_set_status(request, "403 Forbidden");
    httpd_resp_set_type(request, "text/plain");
    return httpd_resp_send(request, "Setup is available only on the panel Wi-Fi.",
                           HTTPD_RESP_USE_STRLEN);
}

static esp_err_t root_get(httpd_req_t *request)
{
    if (!request_is_from_ap(request)) return deny_non_ap(request);
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t result = httpd_resp_send_chunk(
        request, s_root_start, HTTPD_RESP_USE_STRLEN);
    char version[80];
    const int version_length = snprintf(
        version, sizeof(version), "<small>Firmware v%s</small>",
        esp_app_get_description()->version);
    if (result == ESP_OK && version_length > 0 &&
        version_length < (int)sizeof(version)) {
        result = httpd_resp_send_chunk(request, version,
                                       HTTPD_RESP_USE_STRLEN);
    }
    if (result == ESP_OK)
        result = httpd_resp_send_chunk(request, s_root_before_networks,
                                       HTTPD_RESP_USE_STRLEN);
    char query[16] = {0};
    const bool show_networks =
        httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK &&
        panel_portal_html_show_networks(query);
    if (result == ESP_OK && show_networks) {
        result = httpd_resp_send_chunk(request, s_networks_start,
                                       HTTPD_RESP_USE_STRLEN);
        if (result == ESP_OK && s_config.network_count == 0)
            result = httpd_resp_send_chunk(request, s_networks_empty,
                                           HTTPD_RESP_USE_STRLEN);
        for (uint8_t index = 0;
             result == ESP_OK && index < s_config.network_count; ++index) {
            char escaped[(PANEL_PORTAL_NETWORK_SSID_MAX * 6) + 1];
            if (!panel_portal_html_escape(s_config.networks[index].ssid,
                                          escaped, sizeof(escaped))) {
                continue;
            }
            char option[300];
            const int written = snprintf(
                option, sizeof(option),
                "<button class=net type=button data-s='%s' onclick=pick(this)>%s"
                "<span class=lock>%s</span></button>",
                escaped, escaped,
                s_config.networks[index].secured ? "locked" : "open");
            if (written <= 0 || written >= (int)sizeof(option)) continue;
            result = httpd_resp_send_chunk(request, option,
                                           HTTPD_RESP_USE_STRLEN);
        }
        if (result == ESP_OK)
            result = httpd_resp_send_chunk(request, s_networks_end,
                                           HTTPD_RESP_USE_STRLEN);
    }
    if (result == ESP_OK)
        result = httpd_resp_send_chunk(request, s_root_after_networks,
                                       HTTPD_RESP_USE_STRLEN);
    if (result == ESP_OK) result = httpd_resp_send_chunk(request, NULL, 0);
    return result;
}

static esp_err_t connect_post(httpd_req_t *request)
{
    if (!request_is_from_ap(request)) return deny_non_ap(request);
    if (request->content_len <= 0 || request->content_len > HTTP_BODY_MAX) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                            "Invalid setup request");
        return ESP_FAIL;
    }

    char body[HTTP_BODY_MAX + 1];
    size_t received = 0;
    while (received < (size_t)request->content_len) {
        const int result = httpd_req_recv(
            request, body + received,
            (size_t)request->content_len - received);
        if (result == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (result <= 0) {
            memset(body, 0, sizeof(body));
            return ESP_FAIL;
        }
        received += (size_t)result;
    }
    body[received] = '\0';

    panel_portal_credentials_t credentials;
    const bool valid = panel_portal_parse_form(body, received, &credentials);
    memset(body, 0, sizeof(body));
    if (!valid) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                            "Invalid network name or password");
        return ESP_FAIL;
    }

    const esp_err_t queued = s_config.submit
                                 ? s_config.submit(credentials.ssid,
                                                   credentials.password,
                                                   s_config.context)
                                 : ESP_ERR_INVALID_STATE;
    panel_portal_clear_credentials(&credentials);
    if (queued != ESP_OK) {
        httpd_resp_set_status(request, "503 Service Unavailable");
        httpd_resp_set_type(request, "text/plain");
        return httpd_resp_send(request, "Panel is busy; retry setup.",
                               HTTPD_RESP_USE_STRLEN);
    }

    s_status = PANEL_PORTAL_CONNECTING;

    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(
        request,
        "<!doctype html><meta name=viewport content='width=device-width'>"
        "<meta http-equiv=refresh content='3;url=/status'>"
        "<style>body{background:#090d11;color:#e8edf2;font:18px system-ui;padding:32px}"
        "h1{color:#9be000}</style><h1>Connecting</h1>"
        "<p>The panel will close this setup network after Wi-Fi is confirmed.</p>",
        HTTPD_RESP_USE_STRLEN);
}

static esp_err_t status_get(httpd_req_t *request)
{
    if (!request_is_from_ap(request)) return deny_non_ap(request);
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    switch (s_status) {
    case PANEL_PORTAL_AUTH_FAILED:
        return httpd_resp_send(
            request,
            "<!doctype html><meta name=viewport content='width=device-width'>"
            "<style>body{background:#090d11;color:#e8edf2;font:18px system-ui;padding:32px}"
            "h1{color:#ff9d3d}a{color:#9be000}</style>"
            "<h1>Authentication failed</h1><p>Check the network password and try again.</p>"
            "<p><a href='/'>Return to setup</a></p>",
            HTTPD_RESP_USE_STRLEN);
    case PANEL_PORTAL_CONNECT_FAILED:
        return httpd_resp_send(
            request,
            "<!doctype html><meta name=viewport content='width=device-width'>"
            "<style>body{background:#090d11;color:#e8edf2;font:18px system-ui;padding:32px}"
            "h1{color:#ff9d3d}a{color:#9be000}</style>"
            "<h1>Connection failed</h1><p>The panel could not join that network.</p>"
            "<p><a href='/'>Return to setup</a></p>",
            HTTPD_RESP_USE_STRLEN);
    case PANEL_PORTAL_CONNECTING:
        return httpd_resp_send(
            request,
            "<!doctype html><meta name=viewport content='width=device-width'>"
            "<meta http-equiv=refresh content='3;url=/status'>"
            "<style>body{background:#090d11;color:#e8edf2;font:18px system-ui;padding:32px}"
            "h1{color:#9be000}</style><h1>Connecting</h1>"
            "<p>Waiting for the panel to confirm Wi-Fi.</p>",
            HTTPD_RESP_USE_STRLEN);
    case PANEL_PORTAL_READY:
    default:
        httpd_resp_set_status(request, "302 Temporary Redirect");
        httpd_resp_set_hdr(request, "Location", "/");
        return httpd_resp_send(request, "Open panel setup",
                               HTTPD_RESP_USE_STRLEN);
    }
}

static esp_err_t redirect_404(httpd_req_t *request, httpd_err_code_t error)
{
    (void)error;
    if (!request_is_from_ap(request)) return deny_non_ap(request);
    httpd_resp_set_status(request, "302 Temporary Redirect");
    httpd_resp_set_hdr(request, "Location", "/");
    return httpd_resp_send(request, "Open panel setup", HTTPD_RESP_USE_STRLEN);
}

static void dns_task(void *context)
{
    (void)context;
    int socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    s_dns_socket = socket_fd;
    if (socket_fd >= 0) {
        struct timeval timeout = {.tv_sec = 1};
        (void)setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                         sizeof(timeout));
        const struct sockaddr_in address = {
            .sin_family = AF_INET,
            .sin_port = htons(DNS_PORT),
            .sin_addr.s_addr = s_config.ap_ipv4,
        };
        if (bind(socket_fd, (const struct sockaddr *)&address,
                 sizeof(address)) == 0) {
            while (s_active) {
                uint8_t request[DNS_BUFFER_SIZE];
                uint8_t reply[DNS_BUFFER_SIZE];
                struct sockaddr_in source = {0};
                socklen_t source_length = sizeof(source);
                const int length = recvfrom(
                    socket_fd, request, sizeof(request), 0,
                    (struct sockaddr *)&source, &source_length);
                if (length < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
                    break;
                }
                const size_t reply_length = panel_portal_dns_build_reply(
                    request, (size_t)length, reply, sizeof(reply),
                    s_config.ap_ipv4);
                if (reply_length > 0)
                    (void)sendto(socket_fd, reply, reply_length, 0,
                                 (const struct sockaddr *)&source,
                                 source_length);
            }
        } else {
            ESP_LOGE(TAG, "Captive DNS bind failed: errno %d", errno);
        }
        shutdown(socket_fd, SHUT_RDWR);
        close(socket_fd);
    } else {
        ESP_LOGE(TAG, "Captive DNS socket failed: errno %d", errno);
    }
    s_dns_socket = -1;
    if (s_dns_done) xSemaphoreGive(s_dns_done);
    s_dns_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t panel_portal_start(const panel_portal_config_t *config)
{
    if (!config || !config->ap_ipv4 || !config->ap_netmask || !config->submit)
        return ESP_ERR_INVALID_ARG;
    if (s_active) return ESP_ERR_INVALID_STATE;
    s_config = *config;
    s_dns_done = xSemaphoreCreateBinary();
    if (!s_dns_done) return ESP_ERR_NO_MEM;

    httpd_config_t http_config = HTTPD_DEFAULT_CONFIG();
    http_config.max_open_sockets = 4;
    http_config.lru_purge_enable = true;
    http_config.recv_wait_timeout = 5;
    http_config.send_wait_timeout = 5;
    esp_err_t result = httpd_start(&s_server, &http_config);
    if (result != ESP_OK) goto failed;

    const httpd_uri_t root = {
        .uri = "/", .method = HTTP_GET, .handler = root_get,
    };
    const httpd_uri_t connect = {
        .uri = "/connect", .method = HTTP_POST, .handler = connect_post,
    };
    const httpd_uri_t status = {
        .uri = "/status", .method = HTTP_GET, .handler = status_get,
    };
    if ((result = httpd_register_uri_handler(s_server, &root)) != ESP_OK ||
        (result = httpd_register_uri_handler(s_server, &connect)) != ESP_OK ||
        (result = httpd_register_uri_handler(s_server, &status)) != ESP_OK ||
        (result = httpd_register_err_handler(
             s_server, HTTPD_404_NOT_FOUND, redirect_404)) != ESP_OK)
        goto failed;

    s_active = true;
    s_status = PANEL_PORTAL_READY;
    if (xTaskCreate(dns_task, "panel_dns", DNS_TASK_STACK, NULL, 4,
                    &s_dns_task) != pdPASS) {
        result = ESP_ERR_NO_MEM;
        goto failed;
    }
    ESP_LOGI(TAG, "Temporary phone setup portal started");
    return ESP_OK;

failed:
    panel_portal_stop();
    return result;
}

void panel_portal_stop(void)
{
    s_active = false;
    const int socket_fd = s_dns_socket;
    if (socket_fd >= 0) shutdown(socket_fd, SHUT_RDWR);
    if (s_dns_task && s_dns_done)
        (void)xSemaphoreTake(s_dns_done, pdMS_TO_TICKS(1500));
    if (s_server) {
        httpd_stop(s_server);
        s_server = NULL;
    }
    if (s_dns_done) {
        vSemaphoreDelete(s_dns_done);
        s_dns_done = NULL;
    }
    memset(&s_config, 0, sizeof(s_config));
    s_status = PANEL_PORTAL_READY;
}

bool panel_portal_active(void)
{
    return s_active;
}

void panel_portal_set_status(panel_portal_status_t status)
{
    if (s_active) s_status = status;
}
