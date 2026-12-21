#include "app.h"
#include "wifi_common.h"
#include "wifi_raw.h"
#include "config.h"
#include "display/ssd1306.h"
#include "ui/ui.h"
#include "esp_wifi.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/portmacro.h"
#include <stdio.h>
#include <string.h>

static const char *const s_ssid_bases[] = {
    "Free WiFi", "Guest", "xfinitywifi", "NETGEAR", "Linksys", "TP-Link",
    "Starbucks", "McDonalds", "AndroidAP", "iPhone", "DIRECT-", "eduroam",
    "Home", "Office", "Hotel WiFi", "Airport WiFi", "FBI Van", "Pretty Fly",
    "Virus.exe", "attwifi", "Spectrum", "Verizon", "belkin", "dlink",
    "HUAWEI", "ZTE", "Tenda", "ChinaNet", "WLAN", "default", "FreeNet",
    "CoffeeShop", "Library", "Gym WiFi", "SmartTV", "Printer", "BabyCam",
    "IoT-Device", "NoPassword", "ClickBait", "Router", "Setup",
};
#define BASE_COUNT ((int)(sizeof(s_ssid_bases) / sizeof(s_ssid_bases[0])))

static volatile bool s_run;
static volatile bool s_paused;
static volatile uint32_t s_frames;
static volatile uint32_t s_errors;
static volatile int s_channel = 1;
static char s_last_ssid[33];
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t s_task;
static int64_t s_last_draw_ms;
static int s_phase;

static int rand_range(int lo, int hi)
{
    return lo + (int)(esp_random() % (uint32_t)(hi - lo + 1));
}

static int make_ssid(char *out, size_t outlen, uint32_t n)
{
    const char *base = s_ssid_bases[esp_random() % BASE_COUNT];
    int len = snprintf(out, outlen, "%s", base);

    int style = rand_range(0, 9);
    if (style < 4) {
        if (len + 5 < (int)outlen) {
            len += snprintf(out + len, outlen - (size_t)len, "_%04X", (unsigned)(esp_random() & 0xFFFF));
        }
    } else if (style < 7) {
        if (len + 5 < (int)outlen) {
            len += snprintf(out + len, outlen - (size_t)len, "%d", rand_range(10, 9999));
        }
    } else if (style == 7) {
        if (len + 3 < (int)outlen) {
            len += snprintf(out + len, outlen - (size_t)len, "-%d", (int)(n % 100));
        }
    }
    if (len > 32) {
        len = 32;
        out[len] = '\0';
    }
    return len;
}

static void beacon_task(void *arg)
{
    (void)arg;
    static const uint8_t bssid_prefix[5] = { 0x02, 0x1A, 0x11, 0x00, 0x00 };
    uint8_t frame[96];
    uint8_t bssid[6];
    char ssid[33];
    uint32_t seq = 0;
    uint32_t n = 0;
    uint64_t tsf = 0;

    while (s_run) {
        if (s_paused) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }

        if ((n % 40) == 0) {
            int ch = (int)((n / 40) % 13) + 1;
            s_channel = ch;
            wifi_set_channel((uint8_t)ch);
        }

        memcpy(bssid, bssid_prefix, 5);
        bssid[5] = (uint8_t)esp_random();
        bssid[3] = (uint8_t)esp_random();
        bssid[4] = (uint8_t)esp_random();

        int slen = make_ssid(ssid, sizeof(ssid), n);
        int len = wraw_build_beacon(frame, bssid, ssid, slen, (uint8_t)s_channel, tsf);
        wraw_set_seq(frame, (uint16_t)seq++);
        if (wraw_send(frame, len) == ESP_OK) {
            s_frames++;
        } else {
            s_errors++;
        }

        portENTER_CRITICAL(&s_mux);
        strncpy(s_last_ssid, ssid, sizeof(s_last_ssid) - 1);
        s_last_ssid[sizeof(s_last_ssid) - 1] = '\0';
        portEXIT_CRITICAL(&s_mux);

        n++;
        tsf += 1024;
        vTaskDelay(1);
    }

    s_task = NULL;
    vTaskDelete(NULL);
}

static void draw_flood(void)
{
    char line[48];
    char ssid[33];
    uint32_t frames = s_frames;
    uint32_t errors = s_errors;
    int ch = s_channel;

    portENTER_CRITICAL(&s_mux);
    strncpy(ssid, s_last_ssid, sizeof(ssid) - 1);
    ssid[sizeof(ssid) - 1] = '\0';
    portEXIT_CRITICAL(&s_mux);

    ssd1306_clear();
    ui_header("Beacon Flood");

    if (errors > 0) {
        snprintf(line, sizeof(line), "E:%lu", (unsigned long)errors);
        ssd1306_draw_text(OLED_WIDTH - ssd1306_text_width(line) - 2, 2, line, true);
    }

    if (s_paused) {
        if ((s_phase % 2) == 0) {
            ui_big_center(14, "PAUSED");
        }
    } else {
        snprintf(line, sizeof(line), "%05lu", (unsigned long)frames);
        ui_big_center(14, line);
    }

    snprintf(line, sizeof(line), "SSID:%.15s", ssid[0] ? ssid : "-");
    ui_text(0, 32, line);

    for (int i = 1; i <= 13; i++) {
        int x = 2 + (i - 1) * 9;
        bool active = (i == ch);
        if (active) {
            ui_fill_round_rect(x, 44, 7, 7);
        } else {
            ui_draw_round_rect(x, 44, 7, 7);
        }
    }

    ui_footer_back("OK:pause");
    ssd1306_flush();
}

static void on_enter(void)
{
    s_run = false;
    s_paused = false;
    s_task = NULL;
    s_frames = 0;
    s_errors = 0;
    s_channel = 1;
    s_last_ssid[0] = '\0';
    s_phase = 0;

    ssd1306_clear();
    ui_header("Beacon Flood");
    ui_center(28, "Starting...");
    ssd1306_flush();

    esp_err_t err = wifi_switch_mode(WIFI_MODE_AP);
    if (err != ESP_OK) {
        ESP_LOGW("beacon", "mode switch failed: %s", esp_err_to_name(err));
    }
    wifi_ap_configure("bruce", 1, true);
    wifi_set_channel(1);

    s_run = true;
    if (xTaskCreate(beacon_task, "beacon", 3072, NULL, 6, &s_task) != pdPASS) {
        s_run = false;
    }

    s_last_draw_ms = 0;
    draw_flood();
}

static void on_leave(void)
{
    s_run = false;
    for (int i = 0; i < 40 && s_task; i++) {
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    wifi_switch_mode(WIFI_MODE_STA);
}

static void on_event(btn_event_t evt)
{
    if (evt == BTN_EVT_SELECT) {
        s_paused = !s_paused;
        draw_flood();
    }
}

static void on_tick(void)
{
    int64_t now_ms = esp_timer_get_time() / 1000;
    if (now_ms - s_last_draw_ms >= 100) {
        s_last_draw_ms = now_ms;
        s_phase++;
        draw_flood();
    }
}

const app_t app_beacon_flood = {
    .name = "Beacon Flood",
    .enter = on_enter,
    .leave = on_leave,
    .event = on_event,
    .tick = on_tick,
};
