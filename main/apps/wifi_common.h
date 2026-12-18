#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi_types.h"

esp_err_t wifi_ensure_init(void);
esp_err_t wifi_switch_mode(wifi_mode_t mode);
esp_err_t wifi_set_channel(uint8_t ch);
esp_err_t wifi_ap_configure(const char *ssid, uint8_t channel, bool hidden);
esp_err_t wifi_ap_enable_captive_portal(void);
int wifi_scan_aps(wifi_ap_record_t *out, int max);
