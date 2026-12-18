#include "config.h"
#include "display/ssd1306.h"
#include "input/buttons.h"
#include "ui/ui.h"
#include "apps/app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_log.h"
#include <stdio.h>


static const app_t *const s_apps[] = {
    &app_deauth,
    &app_beacon_flood,
    &app_evil_twin,
};

#define APP_COUNT ((int)(sizeof(s_apps) / sizeof(s_apps[0])))
#define MENU_Y 15
#define MENU_ROW_H 11

static int s_sel;

static void draw_menu(void)
{
    ssd1306_clear();
    ui_header(BRUCE_NAME " v" BRUCE_VERSION);

    for (int i = 0; i < APP_COUNT; i++) {
        int y = MENU_Y + i * MENU_ROW_H;
        if (i == s_sel) {
            ssd1306_fill_rect(0, y, OLED_WIDTH, 9, true);
            ssd1306_draw_text(4, y + 1, s_apps[i]->name, false);
        } else {
            ssd1306_draw_text(4, y + 1, s_apps[i]->name, true);
        }
    }

    ssd1306_draw_text(2, UI_BOTTOM_Y, "UP/DN move OK run", true);
    ssd1306_flush();
}

static void splash(void)
{
    ssd1306_clear();
    ui_big_center(6, "BRUCE");
    ui_center(26, "wifi pentest suite");
    ui_center(36, "ESP32-C3");
    ssd1306_draw_rect(24, 48, 80, 7, true);
    ssd1306_flush();

    for (int i = 0; i <= 74; i += 4) {
        ssd1306_fill_rect(26, 50, i, 3, true);
        ssd1306_flush();
        vTaskDelay(pdMS_TO_TICKS(22));
    }
    vTaskDelay(pdMS_TO_TICKS(200));
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGW("main", "nvs init failed: %s", esp_err_to_name(ret));
    }

    esp_err_t oled = ssd1306_init();
    if (oled != ESP_OK) {
        ESP_LOGE("main", "oled init failed: %s", esp_err_to_name(oled));
    }

    buttons_init();
    splash();

    const app_t *cur = NULL;
    draw_menu();

    for (;;) {
        btn_event_t evt;

        if (buttons_get_event(&evt, pdMS_TO_TICKS(50))) {
            if (!cur) {
                switch (evt) {
                case BTN_EVT_UP:
                    s_sel = (s_sel - 1 + APP_COUNT) % APP_COUNT;
                    draw_menu();
                    break;
                case BTN_EVT_DOWN:
                    s_sel = (s_sel + 1) % APP_COUNT;
                    draw_menu();
                    break;
                case BTN_EVT_SELECT:
                    cur = s_apps[s_sel];
                    if (cur->enter) {
                        cur->enter();
                    }
                    break;
                default:
                    break;
                }
            } else {
                if (evt == BTN_EVT_SELECT_LONG) {
                    if (cur->leave) {
                        cur->leave();
                    }
                    cur = NULL;
                    draw_menu();
                } else if (cur->event) {
                    cur->event(evt);
                }
            }
        }

        if (cur && cur->tick) {
            cur->tick();
        }
    }
}
