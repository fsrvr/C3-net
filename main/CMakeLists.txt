idf_component_register(
    SRCS
        "main.c"
        "display/ssd1306.c"
        "display/font5x7.c"
        "input/buttons.c"
        "ui/ui.c"
        "apps/wifi_common.c"
        "apps/wifi_raw.c"
        "apps/ap_list.c"
        "apps/evil_portal.c"
        "apps/deauth.c"
        "apps/beacon_flood.c"
        "apps/rogue_ap.c"
        "apps/evil_portal_app.c"
        "apps/guardian.c"
        "apps/ble_spam.c"
        "apps/games.c"
    INCLUDE_DIRS
        "."
        "display"
        "input"
        "ui"
        "apps"
    REQUIRES
        esp_driver_i2c
        esp_driver_gpio
        esp_wifi
        esp_netif
        esp_event
        nvs_flash
        esp_timer
        lwip
        spi_flash
        log
        bt
)

idf_build_set_property(LINK_OPTIONS "-Wl,--whole-archive" APPEND)
idf_build_set_property(LINK_OPTIONS "-Wl,/home/fxn/net/bruce-c3/libs/libnet80211_patched.a" APPEND)
idf_build_set_property(LINK_OPTIONS "-Wl,--no-whole-archive" APPEND)
