#include "wifi_raw.h"
#include "esp_wifi.h"
#include <string.h>

void wraw_set_seq(uint8_t *frame, uint16_t seq)
{
    frame[22] = (uint8_t)((seq & 0x0F) << 4);
    frame[23] = (uint8_t)((seq >> 4) & 0xFF);
}

esp_err_t wraw_send(const uint8_t *frame, int len)
{
    return esp_wifi_80211_tx(WIFI_IF_AP, frame, len, false);
}

void wraw_build_deauth(uint8_t *f, const uint8_t *bssid, const uint8_t *dest, const uint8_t *src)
{
    memset(f, 0, 26);
    f[0] = 0xC0;
    f[1] = 0x00;

    if (dest) {
        memcpy(f + 4, dest, 6);
    } else {
        memset(f + 4, 0xFF, 6);
    }
    if (src) {
        memcpy(f + 10, src, 6);
    } else {
        memcpy(f + 10, bssid, 6);
    }
    memcpy(f + 16, bssid, 6);

    f[24] = 0x07;
    f[25] = 0x00;
}

int wraw_build_beacon(uint8_t *f, const uint8_t *bssid, const char *ssid, int ssid_len,
                     uint8_t channel, uint64_t tsf)
{
    if (ssid_len > 32) {
        ssid_len = 32;
    }

    memset(f, 0, 96);
    f[0] = 0x80;
    f[1] = 0x00;

    memset(f + 4, 0xFF, 6);
    memcpy(f + 10, bssid, 6);
    memcpy(f + 16, bssid, 6);

    for (int i = 0; i < 8; i++) {
        f[24 + i] = (uint8_t)(tsf >> (8 * i));
    }

    f[32] = 0x64;
    f[33] = 0x00;
    f[34] = 0x01;
    f[35] = 0x04;

    int p = 36;
    f[p++] = 0x00;
    f[p++] = (uint8_t)ssid_len;
    memcpy(f + p, ssid, ssid_len);
    p += ssid_len;

    static const uint8_t rates[] = { 0x82, 0x84, 0x8b, 0x96, 0x0c, 0x12, 0x18, 0x24 };
    f[p++] = 0x01;
    f[p++] = sizeof(rates);
    memcpy(f + p, rates, sizeof(rates));
    p += sizeof(rates);

    f[p++] = 0x03;
    f[p++] = 0x01;
    f[p++] = channel;

    return p;
}
