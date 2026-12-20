#include "app.h"
#include "ap_list.h"
#include "wifi_common.h"
#include "config.h"
#include "display/ssd1306.h"
#include "ui/ui.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/portmacro.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

#define GUARDIAN_MENU_ITEMS 2
#define GUARDIAN_MAX_UNIQUE_BSSIDS 48
#define GUARDIAN_HOP_INTERVAL_MS 250
#define GUARDIAN_WINDOW_MS 1000

#define GUARDIAN_DEAUTH_THRESH_ALL 5
#define GUARDIAN_DEAUTH_THRESH_AP  3
#define GUARDIAN_BEACON_RATE_THRESH 50
#define GUARDIAN_BEACON_UNIQ_THRESH 15

static const char *TAG = "app_guardian";

typedef enum {
    VIEW_MENU,
    VIEW_SCAN,
    VIEW_MONITOR,
} guardian_view_t;

typedef enum {
    MODE_ALL_CH,
    MODE_TARGET_AP,
} guardian_mode_t;

static guardian_view_t s_view;
static guardian_mode_t s_mode;
static int s_menu_sel;

static wifi_ap_record_t s_aps[AP_LIST_MAX];
static int s_ap_count;
static int s_top;
static int s_sel;

static uint8_t s_target_bssid[6];
static char s_target_ssid[33];
static volatile uint8_t s_channel;

static volatile bool s_run;
static TaskHandle_t s_hop_task;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static uint32_t s_deauth_win;
static uint32_t s_beacon_win;
static uint32_t s_deauth_total;
static uint32_t s_beacon_total;
static uint8_t s_uniq_bssids[GUARDIAN_MAX_UNIQUE_BSSIDS][6];
static int s_uniq_count;

static uint32_t s_last_deauth_rate;
static uint32_t s_last_beacon_rate;
static int s_last_uniq_beacons;
static bool s_deauth_alert;
static bool s_beacon_alert;

static int64_t s_win_start_ms;
static int64_t s_last_draw_ms;
static int s_phase;

static void record_unique_bssid(const uint8_t *bssid)
{
    for (int i = 0; i < s_uniq_count; i++) {
        if (memcmp(s_uniq_bssids[i], bssid, 6) == 0) {
            return;
        }
    }
    if (s_uniq_count < GUARDIAN_MAX_UNIQUE_BSSIDS) {
        memcpy(s_uniq_bssids[s_uniq_count], bssid, 6);
        s_uniq_count++;
    }
}

static void rx_cb(void *buf, wifi_promiscuous_pkt_type_t type)
{
    if (type != WIFI_PKT_MGMT) {
        return;
    }
    const wifi_promiscuous_pkt_t *pkt = (const wifi_promiscuous_pkt_t *)buf;
    if (!pkt || pkt->rx_ctrl.sig_len < 24) {
        return;
    }

    const uint8_t *f = pkt->payload;
    uint8_t fc_type = (f[0] >> 2) & 0x03;
    if (fc_type != 0) {
        return;
    }
    uint8_t fc_sub = (f[0] >> 4) & 0x0F;

    const uint8_t *a1 = f + 4;
    const uint8_t *a2 = f + 10;
    const uint8_t *a3 = f + 16;

    if (fc_sub == 0x0C || fc_sub == 0x0A) {
        /* Deauthentication (0x0C) or Disassociation (0x0A) */
        if (s_mode == MODE_TARGET_AP) {
            if (memcmp(a1, s_target_bssid, 6) != 0 &&
                memcmp(a2, s_target_bssid, 6) != 0 &&
                memcmp(a3, s_target_bssid, 6) != 0) {
                return;
            }
        }
        portENTER_CRITICAL(&s_mux);
        s_deauth_win++;
        s_deauth_total++;
        portEXIT_CRITICAL(&s_mux);
    } else if (fc_sub == 0x08) {
        /* Beacon frame */
        portENTER_CRITICAL(&s_mux);
        s_beacon_win++;
        s_beacon_total++;
        record_unique_bssid(a3);
        portEXIT_CRITICAL(&s_mux);
    }
}

static void hop_task(void *arg)
{
    (void)arg;
    uint8_t ch = 1;
    while (s_run) {
        s_channel = ch;
        wifi_set_channel(ch);
        ch++;
        if (ch > 13) {
            ch = 1;
        }
        vTaskDelay(pdMS_TO_TICKS(GUARDIAN_HOP_INTERVAL_MS));
    }
    s_hop_task = NULL;
    vTaskDelete(NULL);
}

static void reset_counters(void)
{
    portENTER_CRITICAL(&s_mux);
    s_deauth_win = 0;
    s_beacon_win = 0;
    s_deauth_total = 0;
    s_beacon_total = 0;
    s_uniq_count = 0;
    portEXIT_CRITICAL(&s_mux);

    s_last_deauth_rate = 0;
    s_last_beacon_rate = 0;
    s_last_uniq_beacons = 0;
    s_deauth_alert = false;
    s_beacon_alert = false;
    s_win_start_ms = esp_timer_get_time() / 1000;
}

static void start_monitor(void)
{
    reset_counters();
    esp_err_t err = wifi_switch_mode(WIFI_MODE_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mode switch failed: %s", esp_err_to_name(err));
    }

    wifi_promiscuous_filter_t filter = {
        .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT,
    };
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_filter(&filter);
    esp_wifi_set_promiscuous_rx_cb(rx_cb);

    if (s_mode == MODE_TARGET_AP) {
        wifi_set_channel(s_channel ? s_channel : 1);
    } else {
        s_channel = 1;
        wifi_set_channel(1);
    }
    esp_wifi_set_promiscuous(true);

    s_run = true;
    if (s_mode == MODE_ALL_CH) {
        if (xTaskCreate(hop_task, "guard_hop", 2048, NULL, 5, &s_hop_task) != pdPASS) {
            ESP_LOGE(TAG, "hop task create failed");
            s_hop_task = NULL;
        }
    }

    s_phase = 0;
    s_last_draw_ms = 0;
    s_view = VIEW_MONITOR;
}

static void stop_monitor(void)
{
    s_run = false;
    for (int i = 0; i < 40 && s_hop_task; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(NULL);
}

static void draw_menu(void)
{
    static const char *const items[GUARDIAN_MENU_ITEMS] = {
        "All Channels",
        "Select Wifi",
    };

    ssd1306_clear();
    ui_header("Guardian");
    for (int i = 0; i < GUARDIAN_MENU_ITEMS; i++) {
        int y = 20 + i * 13;
        if (i == s_menu_sel) {
            ui_fill_round_rect(2, y - 1, OLED_WIDTH - 4, 11);
            ssd1306_draw_text(8, y + 1, items[i], false);
        } else {
            ssd1306_draw_text(8, y + 1, items[i], true);
        }
    }
    ui_footer_back("OK:select");
    ssd1306_flush();
}

static void draw_scanning(void)
{
    ssd1306_clear();
    ui_header("Guardian");
    ui_center(28, "Scanning...");
    ui_footer_back("wait...");
    ssd1306_flush();
}

static void draw_no_aps(void)
{
    ssd1306_clear();
    ui_header("Guardian");
    ui_center(30, "No networks found");
    ui_footer_back("");
    ssd1306_flush();
}

static void draw_monitor(void)
{
    char line[48];
    uint32_t d_tot, b_tot;
    portENTER_CRITICAL(&s_mux);
    d_tot = s_deauth_total;
    b_tot = s_beacon_total;
    portEXIT_CRITICAL(&s_mux);

    ssd1306_clear();
    if (s_mode == MODE_ALL_CH) {
        ui_header("Guardian: ALL");
    } else {
        snprintf(line, sizeof(line), "Guard: %.12s", s_target_ssid);
        ui_header(line);
    }

    const char *status = "CLEAN";
    bool alert = s_deauth_alert || s_beacon_alert;
    if (s_deauth_alert && s_beacon_alert) {
        status = "DEAUTH + FLOOD!";
    } else if (s_deauth_alert) {
        status = "DEAUTH ATTACK!";
    } else if (s_beacon_alert) {
        status = "BEACON FLOOD!";
    }

    if (alert && (s_phase % 2 == 0)) {
        ui_fill_round_rect(2, 12, OLED_WIDTH - 4, 10);
        int w = ssd1306_text_width(status);
        ssd1306_draw_text((OLED_WIDTH - w) / 2, 13, status, false);
    } else {
        ui_center(13, status);
    }

    snprintf(line, sizeof(line), "CH:%2d  UB:%d/s", s_channel, s_last_uniq_beacons);
    ui_text(4, 25, line);

    snprintf(line, sizeof(line), "Deauth:%lu/s (%lu)",
             (unsigned long)s_last_deauth_rate, (unsigned long)d_tot);
    ui_text(4, 34, line);

    snprintf(line, sizeof(line), "Beacon:%lu/s (%lu)",
             (unsigned long)s_last_beacon_rate, (unsigned long)b_tot);
    ui_text(4, 43, line);

    ui_footer_back("OK:reset");
    ssd1306_flush();
}

static void on_enter(void)
{
    s_view = VIEW_MENU;
    s_mode = MODE_ALL_CH;
    s_menu_sel = 0;
    s_top = 0;
    s_sel = 0;
    s_run = false;
    s_hop_task = NULL;
    s_target_ssid[0] = '\0';
    draw_menu();
}

static void on_leave(void)
{
    if (s_view == VIEW_MONITOR) {
        stop_monitor();
    }
    s_view = VIEW_MENU;
}

static void on_event(btn_event_t evt)
{
    if (s_view == VIEW_MENU) {
        if (evt == BTN_EVT_UP) {
            s_menu_sel = (s_menu_sel + GUARDIAN_MENU_ITEMS - 1) % GUARDIAN_MENU_ITEMS;
            draw_menu();
        } else if (evt == BTN_EVT_DOWN) {
            s_menu_sel = (s_menu_sel + 1) % GUARDIAN_MENU_ITEMS;
            draw_menu();
        } else if (evt == BTN_EVT_SELECT) {
            if (s_menu_sel == 0) {
                s_mode = MODE_ALL_CH;
                start_monitor();
                draw_monitor();
            } else {
                s_mode = MODE_TARGET_AP;
                draw_scanning();
                wifi_switch_mode(WIFI_MODE_STA);
                s_ap_count = ap_list_scan(s_aps, AP_LIST_MAX);
                buttons_flush();
                s_top = 0;
                s_sel = 0;
                s_view = VIEW_SCAN;
                if (s_ap_count <= 0) {
                    draw_no_aps();
                } else {
                    ap_list_draw("Guardian AP", s_aps, s_ap_count, s_top, s_sel);
                }
            }
        }
        return;
    }

    if (s_view == VIEW_SCAN) {
        if (s_ap_count <= 0) {
            if (evt == BTN_EVT_UP || evt == BTN_EVT_DOWN || evt == BTN_EVT_SELECT) {
                s_view = VIEW_MENU;
                draw_menu();
            }
            return;
        }
        if (evt == BTN_EVT_UP) {
            s_sel = (s_sel - 1 + s_ap_count) % s_ap_count;
        } else if (evt == BTN_EVT_DOWN) {
            s_sel = (s_sel + 1) % s_ap_count;
        } else if (evt == BTN_EVT_SELECT) {
            memcpy(s_target_bssid, s_aps[s_sel].bssid, 6);
            s_channel = s_aps[s_sel].primary ? s_aps[s_sel].primary : 1;
            memcpy(s_target_ssid, s_aps[s_sel].ssid, 32);
            s_target_ssid[32] = '\0';
            if (s_target_ssid[0] == '\0') {
                strcpy(s_target_ssid, "(hidden)");
            }
            start_monitor();
            draw_monitor();
            return;
        } else {
            return;
        }
        if (s_sel < s_top) {
            s_top = s_sel;
        } else if (s_sel >= s_top + AP_LIST_ROWS) {
            s_top = s_sel - AP_LIST_ROWS + 1;
        }
        ap_list_draw("Guardian AP", s_aps, s_ap_count, s_top, s_sel);
        return;
    }

    if (s_view == VIEW_MONITOR) {
        if (evt == BTN_EVT_SELECT) {
            reset_counters();
            draw_monitor();
        }
    }
}

static void on_tick(void)
{
    if (s_view != VIEW_MONITOR) {
        return;
    }
    int64_t now_ms = esp_timer_get_time() / 1000;

    if (now_ms - s_win_start_ms >= GUARDIAN_WINDOW_MS) {
        s_win_start_ms = now_ms;
        portENTER_CRITICAL(&s_mux);
        s_last_deauth_rate = s_deauth_win;
        s_last_beacon_rate = s_beacon_win;
        s_last_uniq_beacons = s_uniq_count;
        s_deauth_win = 0;
        s_beacon_win = 0;
        s_uniq_count = 0;
        portEXIT_CRITICAL(&s_mux);

        uint32_t d_thresh = (s_mode == MODE_TARGET_AP)
                                ? GUARDIAN_DEAUTH_THRESH_AP
                                : GUARDIAN_DEAUTH_THRESH_ALL;
        s_deauth_alert = (s_last_deauth_rate >= d_thresh);
        s_beacon_alert = (s_last_beacon_rate >= GUARDIAN_BEACON_RATE_THRESH ||
                          s_last_uniq_beacons >= GUARDIAN_BEACON_UNIQ_THRESH);
    }

    if (now_ms - s_last_draw_ms >= 200) {
        s_last_draw_ms = now_ms;
        s_phase++;
        draw_monitor();
    }
}

const app_t app_guardian = {
    .name = "Guardian",
    .enter = on_enter,
    .leave = on_leave,
    .event = on_event,
    .tick = on_tick,
};
