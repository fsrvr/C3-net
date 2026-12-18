#pragma once
#include "esp_wifi_types.h"

#define AP_LIST_MAX 24
#define AP_LIST_ROWS 4

int ap_list_scan(wifi_ap_record_t *aps, int max);
void ap_list_draw(const char *title, const wifi_ap_record_t *aps, int count, int top, int sel);
