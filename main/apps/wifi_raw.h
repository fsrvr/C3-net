#pragma once
#include <stdint.h>
#include "esp_err.h"

void wraw_set_seq(uint8_t *frame, uint16_t seq);
esp_err_t wraw_send(const uint8_t *frame, int len);
void wraw_build_deauth(uint8_t *f, const uint8_t *bssid, const uint8_t *dest, const uint8_t *src);
int wraw_build_beacon(uint8_t *f, const uint8_t *bssid, const char *ssid, int ssid_len,
                     uint8_t channel, uint64_t tsf);
