<p align="center">
  <img src="assets/logo.svg" alt="C3-net logo" width="700">
</p>

# C3-net

https://github.com/fsrvr/C3-net

**Web flasher:** https://fsrvr.github.io/C3-net/

Minimal Wi-Fi penetration-testing firmware written in pure C for the **ESP32-C3 SuperMini** with a 128x64 I2C OLED and three buttons. It is inspired by Bruce firmware and trimmed down to a focused set of Wi-Fi tools with animated OLED UI.

## Hardware

ESP32-C3 SuperMini (4 MB flash, ESP-IDF target `esp32c3`) with a 128x64 SSD1306 I2C OLED at address `0x3C` and three active-low buttons wired to GND. The firmware auto-detects the OLED I2C pins on boot, including all ESP32-C3 GPIO pairs.

### ESP32-C3 Dev Board

#### Display

| Component | Pin |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |

#### Controls

| Component | Pin |
| --- | --- |
| Button UP | GPIO 1 |
| Button OK / SELECT | GPIO 2 (strapping pin; do not hold at reset) |
| Button DOWN | GPIO 0 |

#### Others

| Component | Pin |
| --- | --- |
| USB Serial | USB-C CDC/JTAG (`/dev/ttyACM0`) |
| IR LED | GPIO 4 (not used by C3-net) |
| Status LED | GPIO 3 (150Ω resistor, not used by C3-net) |

## Controls

- `UP` / `DOWN`: move through menus and lists
- `SELECT`: open an app/item, start an attack, or toggle/cycle in attack screens
- Long-press `SELECT` (700 ms): leave the current app/screen and go back one menu level

## UI and Animations

- Compact 1-bit macOS-inspired UI: hairline header/footer rules, inset rounded selection pills, rounded status pills, and a persistent bottom `< Back` pill in apps/submenus
- Stylized splash wordmark **C3-NET** enlarged inside an animated oval outline: every letter scales progressively so the whole word forms an oval silhouette (small ends, large center), with orbiting dot, pop-in letters, subtitle, and progress bar
- Three-level menu system: text-only main menu (`Wifi`, `BLE`, `About`, `Games`, `Help`), `Wifi` tools submenu, and `Evil Portal` submenu; centered big condensed labels, page-dot indicators, and a compact `< Back` pill on submenus
- Minimal icon-first app pages: `Beacon Flood` uses a broadcast star burst, `Evil Portal` a globe, and `Rogue AP` a padlock; `Deauth` is text-only with its label vertically centered
- App changes animate with a full-screen horizontal slide (200 ms cubic ease-in-out, 128 px travel): the outgoing page exits left/right while the incoming page enters from the opposite edge
- Attack screens use animations: sliding/deauth skull arcs, beacon channel map and counter, padlock open/close, pulsing captured-credential pills, scrolling long credentials, and a softly bobbing site badge in Evil Portal

## Menu Structure

```text
C3-net v2.0.0
├── Wifi
│   ├── Deauth
│   ├── Beacon Flood
│   └── Evil Portal
│       ├── Rogue AP
│       └── Evil Portal
├── BLE                          # placeholder (coming soon)
├── About                        # version, MIT License, github.com/fsrvr
├── Games                        # placeholder (coming soon)
└── Help                         # 7-page controls & usage guide
```

`About` shows the project version, `MIT License`, and `github.com/fsrvr` (see `LICENSE`). `Help` pages cover button controls, the main menu, Wi-Fi tools, and each tool's controls; `UP`/`DOWN` or `SELECT` flips pages, long-press `SELECT` backs out.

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

### Evil Portal (submenu)
#### Rogue AP
- Formerly named Evil Twin
- Scans for target access points and lets the user pick one; `SELECT` on an empty result list rescans
- Clones the target SSID as an open AP on the same channel (uses `Free WiFi` if the target SSID is hidden/empty)
- Starts a captive portal on `192.168.4.1`:
  - DHCP server offers `192.168.4.1` as DNS to clients, alongside the DHCP captive-portal URI option
  - DNS server on UDP 53 resolves every query to `192.168.4.1`
  - HTTP server on TCP 80 serves a generic Wi-Fi login page and captures `user`/`pass` form posts
- Runs a deauth task against the original AP to push clients onto the twin
- Shows captured credentials (auto-scrolling if too long for the OLED), client count, status pill, and an animated padlock; `SELECT` toggles deauth

#### Evil Portal
- Normal open evil AP with a selectable/custom SSID:
  - Preset names: `Free WiFi`, `Google Guest`, `Starbucks WiFi`, `Airport WiFi`, `Hotel Guest`, `Instagram`, `Facebook`
  - `Custom...` opens an on-screen character picker (`UP`/`DOWN` choose, `SELECT` add, `DEL`/`OK` actions) to enter any SSID up to 32 characters
- Pick a phishing page template that mimics a real login page:
  - Google
  - Yahoo
  - Instagram
  - Facebook
- Starts the open AP on channel 6 with DHCP captive-DNS configuration, DNS hijack, and HTTP server
- Captures submitted username/email/phone and password from every template
- Live attack screen shows SSID, chosen site, client count, captured credential count, DNS/HTTP status pill, captured user/pass (auto-scrolling for long values), and a rounded site badge
- `SELECT` cycles the live page template between Google/Yahoo/Instagram/Facebook

## Captive Portal Backend

- DNS hijack on UDP 53: replies to A queries with `192.168.4.1`
- HTTP server on TCP 80: serves the selected login page on GET requests and parses `application/x-www-form-urlencoded` POSTs to `/login` for fields `user` and `pass`
- Credential POSTs receive a brand-styled "incorrect password" page with a prominent **Reset password** option and retry form; the Google login page closely follows the Material outlined-field sign-in layout with multicolor wordmark
- Captured credentials (up to 64 characters each) are kept in RAM and displayed on the OLED (also logged over serial)
- DHCP server is configured to offer `192.168.4.1` as DNS so victims' DNS requests hit the portal

## Important: patched `libnet80211.a`

ESP-IDF v6.1.1 rejects raw deauthentication frames in the closed-source Wi-Fi driver via `ieee80211_raw_frame_sanity_check` with `ESP_ERR_INVALID_ARG` (`unsupport frame type: 0c0`). To allow Deauth and Rogue AP to transmit deauthentication frames on the ESP32-C3, the project links a patched copy of the driver archive:

- `libs/libnet80211_patched.a` is a copy of `/opt/esp-idf/components/esp_wifi/lib/esp32c3/libnet80211.a` with `ieee80211_raw_frame_sanity_check` patched to immediately return `0`
- `main/CMakeLists.txt` links it with `--whole-archive` so its objects resolve before the stock archive
- `tools/patch_wifi_lib.py` regenerates the patched archive from the installed ESP-IDF driver
- If ESP-IDF is upgraded, rerun:
  ```bash
  python3 tools/patch_wifi_lib.py
  ```
- Note that `main/CMakeLists.txt` references the patched archive by absolute path (`/home/fxn/net/bruce-c3/libs/libnet80211_patched.a`); adjust this path if the repository is cloned elsewhere

## Build and Flash

Requirements:

- ESP-IDF v6.1.1 installed at `/opt/esp-idf`
- ESP32-C3 SuperMini connected via USB

```bash
. /opt/esp-idf/export.sh
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

### Browser flasher

The Web Serial flasher is hosted with GitHub Pages at **https://fsrvr.github.io/C3-net/**. Open it in desktop Chrome/Edge/Chromium, connect the ESP32-C3 over USB, and click **Connect & flash C3-net**.

The site source is in this repository at the root (`index.html`, `manifest.json`, `icon.svg`, `firmware/c3-net.bin`). It serves the merged ESP32-C3 image at offset `0x0` using ESP Web Tools. To regenerate the hosted image and preview locally:

```bash
idf.py merge-bin
cp build/merged-binary.bin firmware/c3-net.bin
./serve.sh         # http://localhost:8000
```

For command-line flashing without a browser, run `./flash.sh [/dev/ttyACM0]`.

Project configuration:

- Target: `esp32c3`
- Flash: 4 MB
- Custom partition table (`partitions.csv`): NVS, PHY init, and a 3 MB factory app partition
- Bluetooth disabled (`CONFIG_BT_ENABLED=n`)
- Main task stack: 8192 bytes
- FreeRTOS tick: 1000 Hz

## Verification

On hardware with ESP-IDF v6.1.1:

- OLED detected at `SDA=GPIO8 SCL=GPIO9 addr=0x3C`
- Raw deauth TX returns `ESP_OK` and beacon TX returns `ESP_OK` with the patched driver archive
- Evil Portal flow tested end-to-end on-device: starting AP, serving Google/Yahoo/Instagram pages, switching templates, and capturing a POSTed `user`/`pass` credential
- Latest refinement tested on-device over loopback HTTP: Google GET contains the new Material-style sign-in page; POSTing 35/36-character credentials to Google/Yahoo/Instagram/Facebook returns a reset page containing **Reset password** and preserves the full captured credential
- Rogue AP tested on-device: scanning, starting the cloned AP, and serving the captive portal page
- Captive portal DNS and HTTP servers start and stop cleanly

## Project Layout

```text
bruce-c3/                          # GitHub repository: C3-net
├── CMakeLists.txt
├── partitions.csv
├── sdkconfig.defaults
├── sdkconfig
├── libs/
│   └── libnet80211_patched.a      # patched Wi-Fi driver archive for raw deauth
├── tools/
│   └── patch_wifi_lib.py          # regenerates the patched archive
└── main/
    ├── main.c                     # boot, C3-NET splash, main/Wifi/Evil Portal menus, BLE/About/Games/Help screens
    ├── config.h                   # pins, button timing, branding (C3-net v2.0.0)
    ├── display/
    │   ├── ssd1306.c/.h           # OLED driver with I2C pin auto-probe
    │   └── font5x7.c/.h           # 5x7 ASCII font
    ├── input/
    │   └── buttons.c/.h           # debounced short/long events
    ├── ui/
    │   └── ui.c/.h                # headers, footers, big/scaled text, bitmaps, arcs/ellipses
    └── apps/
        ├── app.h                  # application interface
        ├── wifi_common.c/.h       # Wi-Fi init, mode switching, AP config, captive DHCP DNS, scan
        ├── wifi_raw.c/.h          # 802.11 deauth/beacon builders + raw TX
        ├── ap_list.c/.h           # AP scan list rendering and selection
        ├── deauth.c               # Deauth app
        ├── beacon_flood.c         # Beacon Flood app
        ├── rogue_ap.c             # Rogue AP app (formerly Evil Twin)
        ├── evil_portal.c/.h       # DNS hijack + HTTP captive portal and page templates
        └── evil_portal_app.c      # Evil Portal app (SSID picker/custom entry + site picker + attack UI)
```

## Usage Notes

- Use this firmware only on networks you own or have explicit permission to test.
- License: MIT (see `LICENSE`).
- The patched driver is specific to the ESP32-C3 build of ESP-IDF v6.1.1.
