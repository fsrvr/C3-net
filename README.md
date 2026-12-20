<div align="center">

  <img src="assets/logo.svg" alt="C3-net logo" width="740">

  <br/>
  <br/>

  <p align="center">
    <a href="https://github.com/fsrvr/C3-net"><img src="https://img.shields.io/static/v1?label=fsrvr&message=C3-net&color=1f6feb&logo=github"/></a>
    <a href="https://github.com/fsrvr"><img src="https://img.shields.io/badge/Profile-333333?logo=github"/></a>
    <a href="https://fsrvr.github.io/C3-net/"><img src="https://img.shields.io/badge/Web%20Flasher-Live-1f6feb?logo=googlechrome&logoColor=white"/></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-2ea44f?logo=opensourceinitiative&logoColor=white"/></a>
  </p>

  <p align="center">
    <img src="https://img.shields.io/badge/ESP32--C3-SuperMini-1f6feb?style=flat&logo=espressif&logoColor=white"/>
    <img src="https://img.shields.io/badge/OLED-128x64-333333?style=flat"/>
    <img src="https://img.shields.io/badge/Build-ESP--IDF%20v6.1.1-333333?style=flat"/>
  </p>

</div>

&nbsp;

# ABOUT THIS PROJECT

C3-net is a minimal Wi-Fi penetration-testing firmware written in pure C for the **ESP32-C3 SuperMini** with a 128x64 I2C OLED and three buttons. It is inspired by Bruce firmware and trimmed down to a focused set of Wi-Fi tools with an animated OLED UI.

It is built for controlled security testing and learning: scanning nearby networks, demonstrating deauthentication and beacon floods, cloning an access point, running captive portal scenarios, and broadcasting BLE spam advertisements.

> [!WARNING]
> Use this firmware only on networks you own or have explicit permission to test. Some features may violate local laws.

<div>&nbsp;</div>

<p align="center">
  <img src="https://img.shields.io/badge/Wi--Fi-1f6feb?style=flat"/>
  <img src="https://img.shields.io/badge/Deauth-1f6feb?style=flat"/>
  <img src="https://img.shields.io/badge/Beacon%20Flood-1f6feb?style=flat"/>
  <img src="https://img.shields.io/badge/Guardian-1f6feb?style=flat"/>
  <img src="https://img.shields.io/badge/Evil%20Portal-1f6feb?style=flat"/>
  <img src="https://img.shields.io/badge/OLED-333333?style=flat"/>
</p>

## Features & Functionality

<details>
<summary><strong>Wi-Fi</strong></summary>

| Tool | Description |
| --- | --- |
| Deauth | Choose Deauth AP, Deauth Client, or Deauth All. AP and Client modes scan for a target; Client mode discovers devices on the selected AP. Deauth All attacks every scanned AP without displaying any SSIDs |
| Beacon Flood | Floods the area with fake SSIDs while hopping channels 1-13 with a live channel map and counter |
| Guardian | Passive Wi-Fi monitor that detects deauth/disassociation attacks and beacon floods, either across all channels (1-13) or locked to a selected AP. `SELECT` resets counters |
| Rogue AP | Clones a target AP's SSID on the same channel, runs a captive portal, and deauths clients from the original AP |
| Evil Portal | Open evil AP with preset or custom SSID and selectable Google, Yahoo, Instagram, or Facebook login pages; captures `user`/`pass` credentials |

Portal submissions receive brand-styled incorrect-password/reset pages, while captured credentials are shown on the OLED (auto-scrolling long values) and logged over serial.

</details>

<details>
<summary><strong>BLE</strong></summary>

| Tool | Description |
| --- | --- |
| Apple Spam | Fused Apple/iPhone menu: broadcast all Apple ads, broadcast Apple popup actions to all iPhones, or scan nearby Apple devices and pick one iPhone target |
| Android Spam | Broadcasts rotating Google Fast Pair advertisements for popular earbuds, headphones, wearables, and Android phones |
| Android Auto | Broadcasts rotating Fast Pair advertisements that trigger Android Auto setup prompts |

Each BLE app rotates its random advertiser address and payload continuously; `SELECT` pauses or resumes broadcasting, and captured values are shown on the OLED. The Apple `Pick 1 iPhone` target mode scans for nearby Apple devices and uses scan-response filtering so only the selected device receives the popup payload.

</details>

<details>
<summary><strong>Games</strong></summary>

Games menu placeholder — coming soon.

</details>

<details>
<summary><strong>Help & About</strong></summary>

| Screen | Description |
| --- | --- |
| Help | 10-page in-firmware guide covering controls, menus, Wi-Fi, and BLE tools; `UP`/`DOWN` or `SELECT` flips pages |
| About | Firmware version, `MIT License`, and `github.com/fsrvr` |

</details>

<details>
<summary><strong>Menus & Controls</strong></summary>

| Button | Action |
| --- | --- |
| `UP` / `DOWN` | Move through menus, lists, and Help pages |
| `SELECT` | Open / confirm, pause or resume, toggle or cycle options |
| Hold `SELECT` (700 ms) | Leave the current app/screen and go back one menu level |

```text
C3-net v2.0.0
├── Wifi
│   ├── Deauth
│   ├── Beacon Flood
│   ├── Evil Portal
│   │   ├── Rogue AP
│   │   └── Evil Portal
│   └── Guardian
├── BLE
│   ├── Apple Spam (All Apple / All iPhones / Pick 1 iPhone)
│   ├── Android Spam
│   └── Android Auto
├── About
├── Games
└── Help
```

App changes use a full-screen horizontal slide animation. Submenus show a `< Back` pill, and the home menu shows page dots for the current position.

</details>

## Hardware Required

- **ESP32-C3 SuperMini** — 4 MB flash, ESP-IDF target `esp32c3`
- **Display** — 0.96" SSD1306 128x64 OLED over I2C at address `0x3C`
- **3x buttons** — active-low push buttons wired to GND
- **USB-C data cable** — flashing and serial logs on `/dev/ttyACM0`

> The OLED's I2C pins and address (`0x3C`/`0x3D`) are auto-detected on boot across the configured pair and common ESP32-C3 GPIO combinations (GPIO 3-10). Verified on this build with `SDA=GPIO8`, `SCL=GPIO9`.

## Connections Pinout

**ESP32-C3 DEV BOARDS**

<table align="left">
  <thead>
    <tr>
      <th colspan="2" align="left">• DISPLAY</th>
    </tr>
    <tr>
      <th align="left">Component</th>
      <th align="left">Pin</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><strong>VCC</strong></td>
      <td>3.3V</td>
    </tr>
    <tr>
      <td><strong>GND</strong></td>
      <td>GND</td>
    </tr>
    <tr>
      <td><strong>SDA</strong></td>
      <td>GPIO 8</td>
    </tr>
    <tr>
      <td><strong>SCL</strong></td>
      <td>GPIO 9</td>
    </tr>
  </tbody>
</table>

<table align="left">
  <thead>
    <tr>
      <th colspan="2" align="left">• OTHERS</th>
    </tr>
    <tr>
      <th align="left">Component</th>
      <th align="left">Pin</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><strong>IR LED</strong></td>
      <td>GPIO 4 <em>(not used)</em></td>
    </tr>
    <tr>
      <td><strong>Status LED</strong></td>
      <td>GPIO 3 (150Ω resistor) <em>(not used)</em></td>
    </tr>
    <tr>
      <td><strong>Button UP</strong></td>
      <td>GPIO 1</td>
    </tr>
    <tr>
      <td><strong>Button OK</strong></td>
      <td>GPIO 2 <em>(strapping pin)</em></td>
    </tr>
    <tr>
      <td><strong>Button DOWN</strong></td>
      <td>GPIO 0</td>
    </tr>
  </tbody>
</table>

<br clear="left"/>

> Do not hold the **OK / SELECT** button during reset: GPIO 2 is a strapping pin.

## Build and Flash

### Browser flasher

Open **https://fsrvr.github.io/C3-net/** in desktop Chrome, Edge, or Chromium, connect the ESP32-C3 over USB, and click **Connect & flash C3-net**.

The site source lives in this repository at the root (`index.html`, `manifest.json`, `icon.svg`, `firmware/c3-net.bin`) and serves the merged image at flash offset `0x0` using ESP Web Tools.

### Local build

Requirements: ESP-IDF v6.1.1 installed at `/opt/esp-idf`.

```bash
. /opt/esp-idf/export.sh
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

To update the hosted firmware and preview the flasher locally:

```bash
idf.py merge-bin
cp build/merged-binary.bin firmware/c3-net.bin
./serve.sh         # http://localhost:8000
```

For command-line flashing without a browser, run `./flash.sh [/dev/ttyACM0]`.

## Notes

- Target `esp32c3`, 4 MB flash, custom partition table (NVS, PHY init, 3 MB factory app)
- Raw deauthentication frames require the patched `libs/libnet80211_patched.a` linked by `main/CMakeLists.txt`; regenerate it with `tools/patch_wifi_lib.py`
- The patched driver is specific to ESP-IDF v6.1.1 on the ESP32-C3

## License

MIT License — see [LICENSE](LICENSE). Created by [fsrvr](https://github.com/fsrvr).
