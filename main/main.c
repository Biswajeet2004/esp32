#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "esp32_blink";

void app_main(void)
{
    const gpio_num_t led_gpio = (gpio_num_t)CONFIG_BLINK_GPIO;
    const TickType_t half_period = pdMS_TO_TICKS(CONFIG_BLINK_PERIOD_MS / 2);
    bool led_on = false;

    gpio_config_t output_config = {
        .pin_bit_mask = 1ULL << led_gpio,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&output_config));
    ESP_LOGI(TAG, "Blink application started on GPIO %d", led_gpio);

    while (true) {
        led_on = !led_on;
        ESP_ERROR_CHECK(gpio_set_level(led_gpio, led_on));
        ESP_LOGI(TAG, "LED %s", led_on ? "ON" : "OFF");
        vTaskDelay(half_period);
    }
}
