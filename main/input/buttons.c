#include "buttons.h"
#include "config.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_log.h"

#define BTN_COUNT 3

typedef struct {
    int gpio;
    bool stable_pressed;
    int raw_level;
    int64_t raw_since_us;
    int64_t press_since_us;
    bool long_sent;
} btn_state_t;

static const char *TAG = "buttons";
static btn_state_t s_btn[BTN_COUNT] = {
    { .gpio = PIN_BTN_UP },
    { .gpio = PIN_BTN_DOWN },
    { .gpio = PIN_BTN_SELECT },
};
static QueueHandle_t s_queue;

static bool is_pressed(int level)
{
#if BTN_ACTIVE_LOW
    return level == 0;
#else
    return level != 0;
#endif
}

static void emit(btn_event_t evt)
{
    if (s_queue) {
        xQueueSend(s_queue, &evt, 0);
    }
}

static void buttons_task(void *arg)
{
    (void)arg;
    int64_t now = esp_timer_get_time();

    for (int i = 0; i < BTN_COUNT; i++) {
        s_btn[i].raw_level = gpio_get_level(s_btn[i].gpio);
        s_btn[i].raw_since_us = now;
        s_btn[i].stable_pressed = is_pressed(s_btn[i].raw_level);
        s_btn[i].long_sent = false;
        s_btn[i].press_since_us = now;
    }

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(10));
        now = esp_timer_get_time();

        for (int i = 0; i < BTN_COUNT; i++) {
            btn_state_t *b = &s_btn[i];
            int level = gpio_get_level(b->gpio);

            if (level != b->raw_level) {
                b->raw_level = level;
                b->raw_since_us = now;
            }

            bool raw_pressed = is_pressed(b->raw_level);
            if (raw_pressed != b->stable_pressed &&
                (now - b->raw_since_us) >= (int64_t)BTN_DEBOUNCE_MS * 1000) {
                b->stable_pressed = raw_pressed;
                if (raw_pressed) {
                    b->press_since_us = now;
                    b->long_sent = false;
                    emit((btn_event_t)(BTN_EVT_UP_PRESS + i));
                } else {
                    if (!b->long_sent) {
                        emit((btn_event_t)(BTN_EVT_UP + i));
                    }
                }
            }

            if (b->stable_pressed && !b->long_sent &&
                (now - b->press_since_us) >= (int64_t)BTN_LONG_MS * 1000) {
                b->long_sent = true;
                emit((btn_event_t)(BTN_EVT_UP_LONG + i));
            }
        }
    }
}

void buttons_init(void)
{
    s_queue = xQueueCreate(32, sizeof(btn_event_t));
    if (!s_queue) {
        ESP_LOGE(TAG, "queue alloc failed");
        return;
    }

    for (int i = 0; i < BTN_COUNT; i++) {
        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << s_btn[i].gpio,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        esp_err_t err = gpio_config(&cfg);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "gpio %d config failed: %s", s_btn[i].gpio, esp_err_to_name(err));
        }
    }

    xTaskCreate(buttons_task, "buttons", 3072, NULL, 5, NULL);
}

bool buttons_get_event(btn_event_t *evt, TickType_t timeout)
{
    if (!s_queue) {
        vTaskDelay(timeout);
        return false;
    }
    return xQueueReceive(s_queue, evt, timeout) == pdTRUE;
}

void buttons_flush(void)
{
    if (!s_queue) {
        return;
    }
    btn_event_t evt;
    while (xQueueReceive(s_queue, &evt, 0) == pdTRUE) {
    }
}
