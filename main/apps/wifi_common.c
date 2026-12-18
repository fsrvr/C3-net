#include "wifi_common.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "wifi_common";
static bool s_inited;

esp_err_t wifi_ensure_init(void)
{
    if (s_inited) {
        return ESP_OK;
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "netif init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "event loop failed: %s", esp_err_to_name(err));
        return err;
    }

    if (!esp_netif_create_default_wifi_sta()) {
        ESP_LOGE(TAG, "sta netif failed");
        return ESP_FAIL;
    }
    if (!esp_netif_create_default_wifi_ap()) {
        ESP_LOGE(TAG, "ap netif failed");
        return ESP_FAIL;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "wifi init failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_mode(WIFI_MODE_STA));

    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "wifi start failed: %s", esp_err_to_name(err));
        return err;
    }

    s_inited = true;
    return ESP_OK;
}

esp_err_t wifi_switch_mode(wifi_mode_t mode)
{
    esp_err_t err = wifi_ensure_init();
    if (err != ESP_OK) {
        return err;
    }

    wifi_mode_t cur = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&cur) == ESP_OK && cur == mode) {
        return ESP_OK;
    }

    esp_wifi_stop();
    err = esp_wifi_set_mode(mode);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set mode %d failed: %s", (int)mode, esp_err_to_name(err));
        return err;
    }
    return esp_wifi_start();
}

esp_err_t wifi_set_channel(uint8_t ch)
{
    return esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

esp_err_t wifi_ap_configure(const char *ssid, uint8_t channel, bool hidden)
{
    wifi_config_t ap;
    memset(&ap, 0, sizeof(ap));

    size_t n = strlen(ssid);
    if (n > sizeof(ap.ap.ssid)) {
        n = sizeof(ap.ap.ssid);
    }
    memcpy(ap.ap.ssid, ssid, n);
    ap.ap.ssid_len = (uint8_t)n;
    ap.ap.channel = channel ? channel : 1;
    ap.ap.authmode = WIFI_AUTH_OPEN;
    ap.ap.ssid_hidden = hidden ? 1 : 0;
    ap.ap.max_connection = 4;
    ap.ap.beacon_interval = 100;

    return esp_wifi_set_config(WIFI_IF_AP, &ap);
}

esp_err_t wifi_ap_enable_captive_portal(void)
{
    esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (!ap) {
        return ESP_ERR_NOT_FOUND;
    }

    esp_netif_ip_info_t ip;
    esp_err_t err = esp_netif_get_ip_info(ap, &ip);
    if (err != ESP_OK) {
        return err;
    }

    esp_netif_dns_info_t dns;
    memset(&dns, 0, sizeof(dns));
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4.addr = ip.ip.addr;

    uint8_t offer = 0x02;

    esp_netif_dhcps_stop(ap);
    err = esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &offer, sizeof(offer));
    if (err == ESP_OK) {
        err = esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns);
    }

    const uint8_t *o = (const uint8_t *)&ip.ip.addr;
    char uri[32];
    snprintf(uri, sizeof(uri), "http://%u.%u.%u.%u", o[0], o[1], o[2], o[3]);
    esp_netif_dhcps_option(ap, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, uri, (uint32_t)strlen(uri));

    esp_err_t start_err = esp_netif_dhcps_start(ap);
    if (err == ESP_OK) {
        err = start_err;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "captive dhcp config failed: %s", esp_err_to_name(err));
    }
    return err;
}

int wifi_scan_aps(wifi_ap_record_t *out, int max)
{
    if (!out || max <= 0) {
        return -1;
    }
    if (wifi_ensure_init() != ESP_OK) {
        return -1;
    }

    wifi_scan_config_t sc;
    memset(&sc, 0, sizeof(sc));
    sc.show_hidden = false;
    sc.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    sc.scan_time.active.min = 80;
    sc.scan_time.active.max = 200;

    esp_err_t err = esp_wifi_scan_start(&sc, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "scan start failed: %s", esp_err_to_name(err));
        return -1;
    }

    uint16_t num = (uint16_t)max;
    memset(out, 0, (size_t)max * sizeof(*out));
    err = esp_wifi_scan_get_ap_records(&num, out);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "scan get failed: %s", esp_err_to_name(err));
        return -1;
    }

    int n = (int)num;
    for (int i = 1; i < n; i++) {
        wifi_ap_record_t key = out[i];
        int j = i - 1;
        while (j >= 0 && out[j].rssi < key.rssi) {
            out[j + 1] = out[j];
            j--;
        }
        out[j + 1] = key;
    }
    return n;
}
