#include <stdbool.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static const char *TAG = "system_controller";
static const char *NVS_NAMESPACE = "controller";

typedef enum {
    LED_MODE_OFF,
    LED_MODE_ON,
    LED_MODE_BLINK,
    LED_MODE_COUNT
} led_mode_t;

typedef enum {
    EVENT_BUTTON_PRESSED,
    EVENT_BLINK_TIMER,
    EVENT_SET_MODE,
    EVENT_SET_PERIOD,
    EVENT_PRINT_STATUS
} event_type_t;

typedef struct {
    event_type_t type;
    uint32_t value;
} app_event_t;

typedef struct {
    led_mode_t mode;
    uint32_t blink_period_ms;
    bool led_on;
} app_state_t;

static QueueHandle_t event_queue;
static TimerHandle_t blink_timer;
static volatile TickType_t last_button_tick;

static const char *mode_name(led_mode_t mode)
{
    static const char *const names[] = {"OFF", "ON", "BLINK"};
    return mode < LED_MODE_COUNT ? names[mode] : "INVALID";
}

static void set_led(bool on)
{
    ESP_ERROR_CHECK(gpio_set_level((gpio_num_t)CONFIG_APP_LED_GPIO, on));
}

static void save_state(const app_state_t *state)
{
    nvs_handle_t handle;
    esp_err_t error = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);

    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Cannot open NVS: %s", esp_err_to_name(error));
        return;
    }

    error = nvs_set_u8(handle, "mode", (uint8_t)state->mode);
    if (error == ESP_OK) {
        error = nvs_set_u32(handle, "period", state->blink_period_ms);
    }
    if (error == ESP_OK) {
        error = nvs_commit(handle);
    }

    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Cannot save settings: %s", esp_err_to_name(error));
    }
    nvs_close(handle);
}

static app_state_t load_state(void)
{
    app_state_t state = {
        .mode = LED_MODE_BLINK,
        .blink_period_ms = CONFIG_APP_DEFAULT_PERIOD_MS,
        .led_on = false,
    };
    nvs_handle_t handle;

    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        return state;
    }

    uint8_t stored_mode = (uint8_t)state.mode;
    (void)nvs_get_u8(handle, "mode", &stored_mode);
    (void)nvs_get_u32(handle, "period", &state.blink_period_ms);
    nvs_close(handle);

    if (stored_mode < LED_MODE_COUNT) {
        state.mode = (led_mode_t)stored_mode;
    }
    if (state.blink_period_ms < 100 || state.blink_period_ms > 60000) {
        state.blink_period_ms = CONFIG_APP_DEFAULT_PERIOD_MS;
    }
    return state;
}

static void apply_mode(app_state_t *state)
{
    if (state->mode == LED_MODE_BLINK) {
        TickType_t half_period = pdMS_TO_TICKS(state->blink_period_ms / 2);
        xTimerChangePeriod(blink_timer, half_period, portMAX_DELAY);
    } else {
        xTimerStop(blink_timer, portMAX_DELAY);
        state->led_on = state->mode == LED_MODE_ON;
        set_led(state->led_on);
    }

    ESP_LOGI(TAG, "Mode=%s, period=%" PRIu32 " ms",
             mode_name(state->mode), state->blink_period_ms);
}

static void blink_timer_callback(TimerHandle_t timer)
{
    (void)timer;
    const app_event_t event = {.type = EVENT_BLINK_TIMER, .value = 0};
    (void)xQueueSend(event_queue, &event, 0);
}

static void IRAM_ATTR button_isr(void *argument)
{
    (void)argument;
    const TickType_t now = xTaskGetTickCountFromISR();
    if ((now - last_button_tick) < pdMS_TO_TICKS(CONFIG_APP_DEBOUNCE_MS)) {
        return;
    }
    last_button_tick = now;

    const app_event_t event = {.type = EVENT_BUTTON_PRESSED, .value = 0};
    BaseType_t task_woken = pdFALSE;
    xQueueSendFromISR(event_queue, &event, &task_woken);
    if (task_woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

static void controller_task(void *argument)
{
    (void)argument;
    app_state_t state = load_state();
    app_event_t event;
    apply_mode(&state);

    while (true) {
        if (xQueueReceive(event_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        switch (event.type) {
        case EVENT_BUTTON_PRESSED:
            vTaskDelay(pdMS_TO_TICKS(CONFIG_APP_DEBOUNCE_MS));
            if (gpio_get_level((gpio_num_t)CONFIG_APP_BUTTON_GPIO) == 0) {
                state.mode = (led_mode_t)((state.mode + 1) % LED_MODE_COUNT);
                apply_mode(&state);
                save_state(&state);
            }
            break;

        case EVENT_BLINK_TIMER:
            if (state.mode == LED_MODE_BLINK) {
                state.led_on = !state.led_on;
                set_led(state.led_on);
            }
            break;

        case EVENT_SET_MODE:
            if (event.value < LED_MODE_COUNT) {
                state.mode = (led_mode_t)event.value;
                apply_mode(&state);
                save_state(&state);
            }
            break;

        case EVENT_SET_PERIOD:
            if (event.value >= 100 && event.value <= 60000) {
                state.blink_period_ms = event.value;
                apply_mode(&state);
                save_state(&state);
            }
            break;

        case EVENT_PRINT_STATUS:
            printf("mode=%s period=%" PRIu32 "ms led=%s free_heap=%" PRIu32 " bytes\n",
                   mode_name(state.mode), state.blink_period_ms,
                   state.led_on ? "ON" : "OFF", esp_get_free_heap_size());
            break;
        }
    }
}

static void send_event(event_type_t type, uint32_t value)
{
    const app_event_t event = {.type = type, .value = value};
    if (xQueueSend(event_queue, &event, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGW(TAG, "Event queue full");
    }
}

static void console_task(void *argument)
{
    (void)argument;
    char line[64];

    printf("Commands: status | mode off|on|blink | period <100-60000> | help\n");
    while (true) {
        printf("> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';

        char argument_text[16] = {0};
        unsigned long number = 0;
        if (strcmp(line, "status") == 0) {
            send_event(EVENT_PRINT_STATUS, 0);
        } else if (sscanf(line, "mode %15s", argument_text) == 1) {
            if (strcmp(argument_text, "off") == 0) send_event(EVENT_SET_MODE, LED_MODE_OFF);
            else if (strcmp(argument_text, "on") == 0) send_event(EVENT_SET_MODE, LED_MODE_ON);
            else if (strcmp(argument_text, "blink") == 0) send_event(EVENT_SET_MODE, LED_MODE_BLINK);
            else printf("Invalid mode. Use off, on, or blink.\n");
        } else if (sscanf(line, "period %lu", &number) == 1) {
            if (number >= 100 && number <= 60000) send_event(EVENT_SET_PERIOD, (uint32_t)number);
            else printf("Period must be between 100 and 60000 ms.\n");
        } else if (strcmp(line, "help") == 0) {
            printf("status | mode off|on|blink | period <100-60000> | help\n");
        } else if (line[0] != '\0') {
            printf("Unknown command. Type help.\n");
        }
    }
}

static void initialize_hardware(void)
{
    gpio_config_t led_config = {
        .pin_bit_mask = 1ULL << CONFIG_APP_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&led_config));

    gpio_config_t button_config = {
        .pin_bit_mask = 1ULL << CONFIG_APP_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&button_config));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add((gpio_num_t)CONFIG_APP_BUTTON_GPIO,
                                         button_isr, NULL));
}

void app_main(void)
{
    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    ESP_ERROR_CHECK(error);

    event_queue = xQueueCreate(12, sizeof(app_event_t));
    configASSERT(event_queue != NULL);

    blink_timer = xTimerCreate("blink", pdMS_TO_TICKS(500), pdTRUE, NULL,
                               blink_timer_callback);
    configASSERT(blink_timer != NULL);

    initialize_hardware();
    xTaskCreate(controller_task, "controller", 4096, NULL, 5, NULL);
    xTaskCreate(console_task, "console", 4096, NULL, 4, NULL);

    ESP_LOGI(TAG, "System ready: LED GPIO %d, button GPIO %d",
             CONFIG_APP_LED_GPIO, CONFIG_APP_BUTTON_GPIO);
}
