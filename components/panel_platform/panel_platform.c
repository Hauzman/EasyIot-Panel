#include "panel_platform.h"

#include <stdbool.h>
#include <stdint.h>

#include "bsp_board.h"
#include "bsp_btn.h"
#include "bsp_lcd.h"
#include "esp_check.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "indev/indev.h"
#include "lvgl.h"
#include "sdkconfig.h"

static const char *TAG = "panel_platform";
static esp_lcd_panel_handle_t s_rgb_panel;
static uint32_t s_normal_pixel_clock_hz;

esp_err_t __real_esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *config,
                                       esp_lcd_panel_handle_t *panel);

esp_err_t __wrap_esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *config,
                                       esp_lcd_panel_handle_t *panel)
{
    const esp_err_t result = __real_esp_lcd_new_rgb_panel(config, panel);
    if (result == ESP_OK) {
        s_rgb_panel = *panel;
        s_normal_pixel_clock_hz = config->timings.pclk_hz;
    }
    return result;
}

esp_err_t panel_platform_set_update_display_mode(bool installing)
{
    if (!s_rgb_panel) return ESP_ERR_INVALID_STATE;
    // Both RGB frame buffers live in PSRAM, which shares the bus with flash.
    // The driver applies the new clock at vertical blank, between frames.
    return esp_lcd_rgb_panel_set_pclk(s_rgb_panel, installing
        ? s_normal_pixel_clock_hz / 2 : s_normal_pixel_clock_hz);
}

static SemaphoreHandle_t s_lvgl_mutex;
static TaskHandle_t s_lvgl_task;
static esp_timer_handle_t s_tick_timer;
static esp_timer_handle_t s_display_idle_timer;
static lv_disp_drv_t s_display_driver;
// Accessed under the LVGL mutex by the renderer and the startup check.
static uint32_t s_display_refreshes;
static SemaphoreHandle_t s_display_power_mutex;
static portMUX_TYPE s_display_power_lock = portMUX_INITIALIZER_UNLOCKED;
static bool s_display_on = true;
static panel_display_timeout_t s_display_timeout =
    PANEL_DISPLAY_TIMEOUT_ALWAYS_ON;
static panel_display_touch_policy_t s_touch_policy;

static void display_idle_timer_stop(void)
{
    if (!s_display_idle_timer) return;
    const esp_err_t result = esp_timer_stop(s_display_idle_timer);
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
        ESP_LOGE(TAG, "Stopping display idle timer failed: %s",
                 esp_err_to_name(result));
}

static void display_idle_timer_restart(void)
{
    panel_display_timeout_t timeout;
    bool display_on;
    taskENTER_CRITICAL(&s_display_power_lock);
    timeout = s_display_timeout;
    display_on = s_display_on;
    taskEXIT_CRITICAL(&s_display_power_lock);
    const uint32_t timeout_seconds = panel_display_timeout_seconds(timeout);
    if (!s_display_idle_timer) return;
    display_idle_timer_stop();
    if (timeout_seconds > 0 && display_on) {
        const esp_err_t result = esp_timer_start_once(
            s_display_idle_timer, (uint64_t)timeout_seconds * 1000000ULL);
        if (result != ESP_OK)
            ESP_LOGE(TAG, "Starting display idle timer failed: %s",
                     esp_err_to_name(result));
    }
}

static void display_backlight_set(bool on)
{
    if (!s_display_power_mutex ||
        xSemaphoreTake(s_display_power_mutex, portMAX_DELAY) != pdTRUE)
        return;
    bool changed;
    taskENTER_CRITICAL(&s_display_power_lock);
    changed = s_display_on != on;
    s_display_on = on;
    taskEXIT_CRITICAL(&s_display_power_lock);
    if (!changed) {
        if (on) display_idle_timer_restart();
        xSemaphoreGive(s_display_power_mutex);
        return;
    }
    if (!on) display_idle_timer_stop();
    const esp_err_t result = bsp_lcd_set_backlight(on);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Backlight %s failed: %s", on ? "wake" : "off",
                 esp_err_to_name(result));
        taskENTER_CRITICAL(&s_display_power_lock);
        s_display_on = !on;
        taskEXIT_CRITICAL(&s_display_power_lock);
        if (!on) display_idle_timer_restart();
        xSemaphoreGive(s_display_power_mutex);
        return;
    }
    if (on) display_idle_timer_restart();
    xSemaphoreGive(s_display_power_mutex);
}

static void display_activity(void)
{
    if (!s_display_power_mutex ||
        xSemaphoreTake(s_display_power_mutex, portMAX_DELAY) != pdTRUE)
        return;
    display_idle_timer_restart();
    xSemaphoreGive(s_display_power_mutex);
}

static void display_idle_timeout(void *context)
{
    (void)context;
    display_backlight_set(false);
}

static void display_button_clicked(void *user_data)
{
    (void)user_data;
    display_backlight_set(!panel_platform_display_is_on());
}

static esp_err_t display_power_init(void)
{
    s_display_power_mutex = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_display_power_mutex != NULL, ESP_ERR_NO_MEM, TAG,
                        "Failed to create display power mutex");
    const esp_timer_create_args_t timer_args = {
        .callback = display_idle_timeout,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "display_idle",
        .skip_unhandled_events = true,
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_display_idle_timer),
                        TAG, "Failed to create display idle timer");
    ESP_RETURN_ON_ERROR(
        bsp_btn_register_callback(BOARD_BTN_ID_USER, BUTTON_SINGLE_CLICK,
                                  display_button_clicked, NULL),
        TAG, "Failed to register display button");
    return ESP_OK;
}

static bool display_flush_ready(void *user_data)
{
    (void)user_data;
    lv_disp_flush_ready(&s_display_driver);
    return false;
}

static void display_flush(lv_disp_drv_t *driver, const lv_area_t *area,
                          lv_color_t *pixels)
{
    const bool last = lv_disp_flush_is_last(driver);
    const esp_err_t result = bsp_lcd_flush(area->x1, area->y1, area->x2 + 1,
                                           area->y2 + 1, pixels);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Display flush failed: %s", esp_err_to_name(result));
        lv_disp_flush_ready(&s_display_driver);
    } else if (last) {
        ++s_display_refreshes;
    }
}

static esp_err_t display_init(void)
{
    const board_res_desc_t *board = bsp_board_get_description();
    static lv_disp_draw_buf_t draw_buffer;
    void *buffer_a = NULL;
    void *buffer_b = NULL;

    bsp_lcd_get_frame_buffer(&buffer_a, &buffer_b);
    ESP_RETURN_ON_FALSE(buffer_a != NULL && buffer_b != NULL, ESP_ERR_NO_MEM,
                        TAG, "LCD frame buffers unavailable");

    lv_disp_draw_buf_init(&draw_buffer, buffer_a, buffer_b,
                          board->LCD_WIDTH * board->LCD_HEIGHT);
    lv_disp_drv_init(&s_display_driver);
    s_display_driver.hor_res = board->LCD_WIDTH;
    s_display_driver.ver_res = board->LCD_HEIGHT;
    s_display_driver.flush_cb = display_flush;
    s_display_driver.draw_buf = &draw_buffer;
    s_display_driver.full_refresh = 1;

    ESP_RETURN_ON_ERROR(bsp_lcd_set_cb(display_flush_ready, NULL), TAG,
                        "Failed to register LCD callback");
    ESP_RETURN_ON_FALSE(lv_disp_drv_register(&s_display_driver) != NULL,
                        ESP_FAIL, TAG, "Failed to register LVGL display");
    return ESP_OK;
}

static void touch_read(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    (void)driver;
    static lv_point_t last_point;
    indev_data_t input = {0};

    if (indev_get_major_value(&input) != ESP_OK) {
        data->state = LV_INDEV_STATE_RELEASED;
        data->point = last_point;
        return;
    }

    const panel_display_touch_result_t touch = panel_display_touch_update(
        &s_touch_policy, panel_platform_display_is_on(), input.pressed);
    if (touch.wake_display) display_backlight_set(true);
    if (touch.record_activity) display_activity();

    if (input.pressed && touch.deliver_press) {
        const board_res_desc_t *board = bsp_board_get_description();

        // Seeed's Indicator LVGL port reverses both touch axes at rotation 0.
        // Clamp defensively because raw controller coordinates are not trusted.
        int32_t x = board->LCD_WIDTH - (int32_t)input.x;
        int32_t y = board->LCD_HEIGHT - (int32_t)input.y;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= board->LCD_WIDTH) x = board->LCD_WIDTH - 1;
        if (y >= board->LCD_HEIGHT) y = board->LCD_HEIGHT - 1;

        last_point.x = (lv_coord_t)x;
        last_point.y = (lv_coord_t)y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->point = last_point;
}

static esp_err_t touch_init(void)
{
    static lv_indev_drv_t input_driver;
    lv_indev_drv_init(&input_driver);
    input_driver.type = LV_INDEV_TYPE_POINTER;
    input_driver.read_cb = touch_read;
    ESP_RETURN_ON_FALSE(lv_indev_drv_register(&input_driver) != NULL,
                        ESP_FAIL, TAG, "Failed to register LVGL touch input");
    return ESP_OK;
}

static void tick_callback(void *context)
{
    const uint32_t period_ms = *(const uint32_t *)context;
    lv_tick_inc(period_ms);
}

static esp_err_t tick_init(void)
{
    static const uint32_t tick_period_ms = 2;
    const esp_timer_create_args_t timer_args = {
        .callback = tick_callback,
        .arg = (void *)&tick_period_ms,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "lvgl_tick",
        .skip_unhandled_events = true,
    };

    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_tick_timer), TAG,
                        "Failed to create LVGL tick timer");
    return esp_timer_start_periodic(s_tick_timer, tick_period_ms * 1000U);
}

static void lvgl_task(void *context)
{
    (void)context;
    for (;;) {
        if (xSemaphoreTake(s_lvgl_mutex, portMAX_DELAY) == pdTRUE) {
            const uint32_t delay_ms = lv_timer_handler();
            xSemaphoreGive(s_lvgl_mutex);
            const uint32_t bounded_delay = delay_ms < 5U ? 5U :
                                           (delay_ms > 20U ? 20U : delay_ms);
            vTaskDelay(pdMS_TO_TICKS(bounded_delay));
        }
    }
}

esp_err_t panel_platform_init(void)
{
    // Keep the SDK's board warnings and errors, and report successful startup
    // once using the application name.
    esp_log_level_set("bsp boards", ESP_LOG_WARN);
    ESP_RETURN_ON_ERROR(bsp_board_init(), TAG,
                        "Panel board initialization failed");
    ESP_LOGI(TAG, "EasyIot Panel board initialized");

    lv_init();
    s_lvgl_mutex = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_lvgl_mutex != NULL, ESP_ERR_NO_MEM, TAG,
                        "Failed to create LVGL mutex");

    ESP_RETURN_ON_ERROR(display_init(), TAG, "Display initialization failed");
    ESP_RETURN_ON_ERROR(touch_init(), TAG, "Touch initialization failed");
    ESP_RETURN_ON_ERROR(tick_init(), TAG, "LVGL tick initialization failed");
    ESP_RETURN_ON_ERROR(display_power_init(), TAG,
                        "Display power initialization failed");

    const BaseType_t task_created = xTaskCreate(
        lvgl_task, "lvgl", 8192, NULL, CONFIG_LCD_TASK_PRIORITY, &s_lvgl_task);
    ESP_RETURN_ON_FALSE(task_created == pdPASS, ESP_ERR_NO_MEM, TAG,
                        "Failed to create LVGL task");

    const esp_err_t result = bsp_lcd_set_backlight(true);
    if (result == ESP_OK) display_activity();
    return result;
}

esp_err_t panel_platform_set_display_timeout(panel_display_timeout_t timeout)
{
    if (!panel_display_timeout_valid(timeout)) return ESP_ERR_INVALID_ARG;
    ESP_RETURN_ON_FALSE(s_display_power_mutex != NULL, ESP_ERR_INVALID_STATE,
                        TAG, "Display power is not initialized");
    xSemaphoreTake(s_display_power_mutex, portMAX_DELAY);
    taskENTER_CRITICAL(&s_display_power_lock);
    s_display_timeout = timeout;
    taskEXIT_CRITICAL(&s_display_power_lock);
    display_idle_timer_restart();
    xSemaphoreGive(s_display_power_mutex);
    return ESP_OK;
}

bool panel_platform_display_is_on(void)
{
    bool on;
    taskENTER_CRITICAL(&s_display_power_lock);
    on = s_display_on;
    taskEXIT_CRITICAL(&s_display_power_lock);
    return on;
}

esp_err_t panel_platform_verify_display_refresh(uint32_t timeout_ms)
{
    if (!s_lvgl_mutex) return ESP_ERR_INVALID_STATE;
    const TickType_t start = xTaskGetTickCount();
    const TickType_t timeout = pdMS_TO_TICKS(timeout_ms);
    if (xSemaphoreTake(s_lvgl_mutex, timeout) != pdTRUE) return ESP_ERR_TIMEOUT;
    const uint32_t before = s_display_refreshes;
    lv_obj_invalidate(lv_scr_act());
    xSemaphoreGive(s_lvgl_mutex);

    while (xTaskGetTickCount() - start < timeout) {
        if (xSemaphoreTake(s_lvgl_mutex, 0) == pdTRUE) {
            const bool refreshed = s_display_refreshes != before;
            xSemaphoreGive(s_lvgl_mutex);
            if (refreshed) return ESP_OK;
        }
        vTaskDelay(1);
    }
    return ESP_ERR_TIMEOUT;
}

uint32_t panel_platform_task_stack_headroom_bytes(void)
{
    return s_lvgl_task ? (uint32_t)uxTaskGetStackHighWaterMark(s_lvgl_task)
                       : UINT32_MAX;
}

void panel_platform_lock(void)
{
    if (s_lvgl_mutex != NULL && xTaskGetCurrentTaskHandle() != s_lvgl_task) {
        xSemaphoreTake(s_lvgl_mutex, portMAX_DELAY);
    }
}

void panel_platform_unlock(void)
{
    if (s_lvgl_mutex != NULL && xTaskGetCurrentTaskHandle() != s_lvgl_task) {
        xSemaphoreGive(s_lvgl_mutex);
    }
}
