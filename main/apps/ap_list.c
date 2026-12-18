#include "ap_list.h"
#include "wifi_common.h"
#include "config.h"
#include "display/ssd1306.h"
#include "ui/ui.h"
#include <stdio.h>
#include <string.h>

int ap_list_scan(wifi_ap_record_t *aps, int max)
{
    int n = wifi_scan_aps(aps, max);
    if (n < 0) {
        return 0;
    }
    return n;
}

void ap_list_draw(const char *title, const wifi_ap_record_t *aps, int count, int top, int sel)
{
    char line[48];

    ssd1306_clear();
    ui_header(title);

    snprintf(line, sizeof(line), "%d APs", count);
    ui_text(4, 12, line);

    for (int r = 0; r < AP_LIST_ROWS; r++) {
        int idx = top + r;
        if (idx >= count) {
            break;
        }
        const char *name = aps[idx].ssid[0] ? (const char *)aps[idx].ssid : "hidden";
        snprintf(line, sizeof(line), "%2d %3d %.14s", aps[idx].primary, aps[idx].rssi, name);
        int y = 21 + r * 8;
        if (idx == sel) {
            ui_fill_round_rect(2, y, OLED_WIDTH - 4, 8);
            ssd1306_draw_text(4, y, line, false);
        } else {
            ssd1306_draw_text(4, y, line, true);
        }
    }

    if (count == 0) {
        ui_center(30, "No networks found");
    }

    ui_footer_back("OK:select");
    ssd1306_flush();
}
