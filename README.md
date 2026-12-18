# C3-net

Minimal Wi-Fi penetration-testing firmware in pure C for the **ESP32-C3 SuperMini** with a 128x64 I2C OLED and three buttons. It is inspired by Bruce firmware but trimmed down to a small set of Wi-Fi attack tools.

## Hardware

- ESP32-C3 SuperMini (4 MB flash, ESP-IDF target `esp32c3`)
- SSD1306 128x64 OLED over I2C, address `0x3C`
  - Auto-detects the I2C SDA/SCL pins on boot, including all ESP32-C3 GPIO pairs
  - Verified on this build: `SDA=GPIO8`, `SCL=GPIO9`
- Three active-low buttons wired to GND:
  - `UP` = GPIO0
  - `DOWN` = GPIO1
  - `SELECT` = GPIO2 (strapping pin; do not hold it at reset)
- USB-C CDC/JTAG serial on `/dev/ttyACM0` for flashing and logs

## Controls

- `UP` / `DOWN`: move through menus and lists
- `SELECT`: open an app, start an attack, or toggle pause/deauth in an attack screen
- Long-press `SELECT` (700 ms): leave the current app and return to the home menu

## Features

### Deauth
- Scans nearby access points and shows them sorted by signal strength with channel, RSSI, and SSID
- Switches the radio to AP mode on the target channel and starts promiscuous capture to learn associated client MACs
- Continuously sends broadcast and directed 802.11 deauthentication frames (from both the BSSID and the client side) at high rate
- Animated skull attack screen with channel, TX count, captured client count, error count, and target SSID
- `SELECT` toggles pause

### Beacon Flood
- Generates random SSIDs from a built-in list of common network names with random suffixes
- Emits beacon frames with random BSSIDs and hops across channels 1-13 every 40 frames
- Animated screen with a frame counter, current SSID, live channel map, and error indicator
- `SELECT` toggles pause

### Evil Twin (baseline feature)
- Scans for target access points and lets the user pick one
- Clones the target SSID as an open AP on the same channel
- Starts a captive portal on `192.168.4.1`:
  - DNS server on UDP 53 resolves every query to `192.168.4.1`
  - HTTP server on TCP 80 serves a generic Wi-Fi login page and captures `user`/`pass` form posts
- Optionally runs a deauth task against the original AP to push clients onto the twin
- Displays captured credentials, client count, DNS/HTTP status, and an animated padlock

## Baseline Status

All three baseline applications build and flash successfully on ESP-IDF v6.1.1. A hardware self-test confirmed:

- OLED found at `SDA=GPIO8 SCL=GPIO9 addr=0x3C`
- Wi-Fi station scan returns APs
- Raw deauthentication TX returns `ESP_OK`
- Raw beacon TX returns `ESP_OK`
- Captive portal DNS and HTTP servers come up

## Important: patched `libnet80211.a`

ESP-IDF v6.1.1 ships a closed-source Wi-Fi driver that rejects raw deauthentication frames in `ieee80211_raw_frame_sanity_check` with `ESP_ERR_INVALID_ARG` (`unsupport frame type: 0c0`). To allow Deauth and Evil Twin to transmit deauthentication frames on the ESP32-C3, the project links a patched copy of the driver's `libnet80211.a`:

- `libs/libnet80211_patched.a` is a copy of `/opt/esp-idf/components/esp_wifi/lib/esp32c3/libnet80211.a` with `ieee80211_raw_frame_sanity_check` patched to immediately return `0`
- `main/CMakeLists.txt` links it with `--whole-archive` so its objects resolve before the stock archive
- `tools/patch_wifi_lib.py` regenerates the patched archive from the installed ESP-IDF driver
- If ESP-IDF is upgraded, rerun:
  ```bash
  python3 tools/patch_wifi_lib.py
  ```
- Note that `main/CMakeLists.txt` currently references the patched archive by absolute path (`/home/fxn/net/bruce-c3/libs/libnet80211_patched.a`); adjust this path if the repository is cloned elsewhere

## Build and Flash

Requirements:

- ESP-IDF v6.1.1 installed at `/opt/esp-idf`
- ESP32-C3 SuperMini connected via USB

```bash
. /opt/esp-idf/export.sh
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Project configuration:

- Target: `esp32c3`
- Flash: 4 MB
- Custom partition table (`partitions.csv`): NVS, PHY init, and a 3 MB factory app partition
- Bluetooth disabled (`CONFIG_BT_ENABLED=n`)
- Main task stack: 8192 bytes
- FreeRTOS tick: 1000 Hz

## Project Layout

```text
bruce-c3/
├── CMakeLists.txt
├── partitions.csv
├── sdkconfig.defaults
├── sdkconfig
├── libs/
│   └── libnet80211_patched.a      # patched Wi-Fi driver archive for raw deauth
├── tools/
│   └── patch_wifi_lib.py          # regenerates the patched archive
└── main/
    ├── main.c                     # boot, splash, menu loop
    ├── config.h                   # pins, button timing, branding
    ├── display/
    │   ├── ssd1306.c/.h           # OLED driver with I2C pin auto-probe
    │   └── font5x7.c/.h           # 5x7 ASCII font
    ├── input/
    │   └── buttons.c/.h           # debounced short/long events
    ├── ui/
    │   └── ui.c/.h                # headers, footers, big text, bitmaps, arcs
    └── apps/
        ├── app.h                  # application interface
        ├── wifi_common.c/.h       # Wi-Fi init, mode switching, AP config, scan
        ├── wifi_raw.c/.h          # 802.11 deauth/beacon builders + raw TX
        ├── ap_list.c/.h           # AP scan list rendering and selection
        ├── deauth.c               # Deauth app
        ├── beacon_flood.c         # Beacon Flood app
        ├── evil_twin.c            # Evil Twin app
        └── evil_portal.c/.h       # DNS hijack + HTTP credential capture portal
```

## Usage Notes

- Use this firmware only on networks you own or have explicit permission to test.
- The patched driver is specific to the ESP32-C3 build of ESP-IDF v6.1.1.
