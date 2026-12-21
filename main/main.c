#include "config.h"
#include "display/ssd1306.h"
#include "input/buttons.h"
#include "ui/ui.h"
#include "apps/app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <stdio.h>
#include <string.h>
#include <math.h>



#define MENU_ANIM_MS 200
#define MENU_TRAVEL 128

typedef enum {
    SCREEN_NONE = 0,
    SCREEN_ABOUT,
    SCREEN_GAMES,
    SCREEN_HELP,
} screen_t;

typedef enum {
    MENU_BRANCH_WIFI = 0,
    MENU_BRANCH_BLE,
} menu_branch_t;

static int s_level;
static menu_branch_t s_branch;
static int s_sel[3];
static const app_t *s_cur;
static screen_t s_screen;
static int s_help_page;

static bool s_animating;
static int s_anim_from;
static int s_anim_to;
static int s_anim_dir;
static bool s_anim_linear;
static int s_anim_travel;
static int s_anim_duration_ms;
static int64_t s_anim_start_ms;

static const char s_logo_text[] = "C3-NET";
static const int s_logo_scale[] = { 2, 3, 4, 4, 3, 2 };
#define LOGO_GAP 3
#define LOGO_LEN ((int)(sizeof(s_logo_scale) / sizeof(s_logo_scale[0])))

static const uint32_t s_icon_deauth[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x001F0000, 0x00FFE000, 0x03FFF800,
    0x0F803E00, 0x1E1F0F00, 0x3CFFE780, 0x11FFF100,
    0x03C07800, 0x070E1C1C, 0x023F9E3C, 0x00FFFF7C,
    0x00E0CFF8, 0x000007F0, 0x000003E0, 0x000E07F0,
    0x000E0FF8, 0x000E1F7C, 0x00001E3C, 0x00001C1C,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_guardian[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x0FFFFFF0, 0x0C000030, 0x0C000030,
    0x0C000030, 0x0C000030, 0x0C000030, 0x0C000030,
    0x0C07E030, 0x0C300C30, 0x0C43C230, 0x0CC3C330,
    0x0EC3C370, 0x0643C260, 0x06300C60, 0x0307E0C0,
    0x030000C0, 0x01800180, 0x01C00380, 0x00C00300,
    0x00600600, 0x00300C00, 0x00181800, 0x000C3000,
    0x0007E000, 0x00018000, 0x00000000, 0x00000000,
};

static const uint32_t s_icon_beacon[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x06000060, 0x0F0000F0,
    0x0E000078, 0x1E000038, 0x1C60063C, 0x3C718E1C,
    0x38F18F1C, 0x38E1871C, 0x38E3C79E, 0x79FFFF8E,
    0x79FFFF8E, 0x38E3C79E, 0x38E1871C, 0x38F18F1C,
    0x38718E1C, 0x3C60063C, 0x1E000038, 0x1E000078,
    0x0F0000F0, 0x06000060, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_portal[32] = {
    0x00000000, 0x00018000, 0x003FFC00, 0x00FFFF00,
    0x01FFFF80, 0x03CE73C0, 0x078E71E0, 0x0E1C38F0,
    0x1E1C3870, 0x1C381C38, 0x38381C1C, 0x38381C1C,
    0x38300C1C, 0x30300C0C, 0x30700E0C, 0x7FFFFFFE,
    0x7FFFFFFE, 0x30700E0C, 0x30300C0C, 0x38300C1C,
    0x38381C1C, 0x38381C1C, 0x1C381C38, 0x1E1C3870,
    0x0E1C38F0, 0x078E71E0, 0x03CE73C0, 0x01FFFF80,
    0x007FFE00, 0x003FFC00, 0x00018000, 0x00000000,
};

static const uint32_t s_icon_rogue[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x0007E000,
    0x000FF000, 0x001FF800, 0x003C3C00, 0x00781E00,
    0x00700E00, 0x00700E00, 0x00E00780, 0x00FFFF80,
    0x01FFFF80, 0x03FFFFC0, 0x03FC3FC0, 0x03FC3FC0,
    0x03FC3FC0, 0x03FC3FC0, 0x03FE7FC0, 0x03FE7FC0,
    0x03FE7FC0, 0x03FFFFC0, 0x03FFFFC0, 0x01FFFF80,
    0x00FFFF00, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_ble_apple[32] = {
    0x00000000, 0x00003E00, 0x00007F00, 0x0000FF80,
    0x0000FF80, 0x0002BF80, 0x00021F80, 0x00061F00,
    0x00440C00, 0x00C00F00, 0x03C00F80, 0x03C00FC0,
    0x07E01FC0, 0x07F01F80, 0x0FF87F80, 0x0FFFFF00,
    0x0FFFFF00, 0x0FFFFF00, 0x0FFFFF00, 0x0FFFFF80,
    0x0FFFFF80, 0x07FFFFC0, 0x07FFFFC0, 0x03FFFFC0,
    0x03FFFF80, 0x01FFFF00, 0x007FFE00, 0x003FF800,
    0x000FE000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_ble_android[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x010000C0, 0x01800180, 0x00C7F100, 0x00FFFF00,
    0x007FFE00, 0x00FFFF00, 0x01FFFF80, 0x03FFFFC0,
    0x03EFF7C0, 0x03C7E3E0, 0x07E7F3E0, 0x07FFFFE0,
    0x07FFFFE0, 0x07FFFFE0, 0x07FFFFE0, 0x00000000,
    0x00000000, 0x1DFFFFB8, 0x1DFFFFB8, 0x1DFFFFB8,
    0x1DFFFFB8, 0x1DFFFFB8, 0x1DFFFFB8, 0x00000000,
    0x00700E00, 0x00700E00, 0x00700E00, 0x00700E00,
};
static const uint32_t s_icon_ble_auto[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x003FFC00, 0x007FFE00, 0x00618600, 0x00E18700,
    0x00E18300, 0x00C18380, 0x01C18380, 0x018181C0,
    0x3FFFFFFE, 0x7FFFFFFE, 0x7FFFFFF0, 0x7FFFFFF0,
    0x7FFFFFFE, 0x7FFFFFFE, 0x7E7FFE7E, 0x7C3FFC3E,
    0x0C380C38, 0x0C300C30, 0x0E700E70, 0x07E007E0,
    0x03C003C0, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_root_wifi[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x001FF800,
    0x00FFFF00, 0x01F81F80, 0x07C003E0, 0x0F0000F0,
    0x7E07E07E, 0x7C3FFC1E, 0x007FFE00, 0x03F00FC0,
    0x07C003E0, 0x038001C0, 0x0007E000, 0x003FFC00,
    0x003C3C00, 0x00018000, 0x0003C000, 0x0003C000,
    0x0003C000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_root_ble[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x0001C000,
    0x0001E000, 0x0001F000, 0x0001F800, 0x0001FC00,
    0x0001DE00, 0x00E1CF00, 0x00F1CF80, 0x00F9DF00,
    0x003FFC00, 0x001FF800, 0x000FF000, 0x0007E000,
    0x0007E000, 0x000FF000, 0x001FF800, 0x003FFC00,
    0x0079DE00, 0x00F1CF00, 0x00E1CF80, 0x0041DF00,
    0x0001FC00, 0x0001F800, 0x0001F000, 0x0001E000,
    0x0001C000, 0x00008000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_root_about[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x0007F000,
    0x003FFC00, 0x00FFFF00, 0x01F81F80, 0x03E007C0,
    0x0783C1E0, 0x0703C0E0, 0x0F03C0F0, 0x0E018070,
    0x1E018078, 0x1C03C038, 0x1C03C038, 0x1C03C038,
    0x1C03C038, 0x1C03C038, 0x1C03C038, 0x1E03C038,
    0x0E03C070, 0x0F03C070, 0x0703C0E0, 0x0783C1E0,
    0x03E183C0, 0x01F80F80, 0x00FFFF00, 0x003FFC00,
    0x000FF000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_root_games[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00FFFF00, 0x03FFFFC0, 0x07FFFFE0, 0x07FFFBF0,
    0x0F9FF1F0, 0x0F9FF1F0, 0x0E07F1F0, 0x0C03FF30,
    0x1C07FE18, 0x1F1FFE18, 0x3F9FFF3C, 0x3FFFFFFC,
    0x3FFFFFFC, 0x3FFC3FFC, 0x3FFC3FFC, 0x1FF81FF8,
    0x1FF81FF8, 0x0FF00FF0, 0x03E003E0, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
static const uint32_t s_icon_root_help[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x07FFFFF0, 0x0FFFFFF8, 0x1FF81FF8,
    0x1FF00FFC, 0x3FF30FFC, 0x1FFF8FFC, 0x3FFF0FFC,
    0x3FFE1FFC, 0x3FFC3FFC, 0x3FFC7FFC, 0x3FFFFFFC,
    0x1FFFFFFC, 0x3FFC7FFC, 0x1FFC7FFC, 0x1FFC7FF8,
    0x1FFFFFF8, 0x0FFFFFF0, 0x01FFFFC0, 0x00F00000,
    0x01E00000, 0x01C00000, 0x01800000, 0x01000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
static void splash(void)
{
    const int frames = 92;
    const float pi = 3.14159265f;

    for (int f = 0; f < frames; f++) {
        ssd1306_clear();

        float sweep = (f < 24) ? ((float)(f + 1) / 24.0f) * 360.0f : 360.0f;
        if (sweep >= 359.0f) {
            ui_ellipse(64, 26, 58, 23);
        } else {
            ui_ellipse_arc(64, 26, 58, 23, -90.0f, -90.0f + sweep);
        }

        if (f >= 24) {
            float a = ((float)(f - 24) * 13.0f - 90.0f) * pi / 180.0f;
            int ox = 64 + (int)(cosf(a) * 58.0f);
            int oy = 26 + (int)(sinf(a) * 23.0f);
            ssd1306_fill_rect(ox - 1, oy - 1, 3, 3, true);
        }

        int total_w = 0;
        for (int i = 0; i < LOGO_LEN; i++) {
            total_w += 5 * s_logo_scale[i];
            if (i + 1 < LOGO_LEN) {
                total_w += LOGO_GAP;
            }
        }
        int x = (OLED_WIDTH - total_w) / 2;
        const int logo_cy = 26;

        for (int i = 0; i < LOGO_LEN; i++) {
            int sc = s_logo_scale[i];
            int slot_w = 5 * sc;
            int appear = 8 + i * 4;

            if (f >= appear) {
                int age = f - appear;
                int draw_sc = sc;
                int bounce = 0;
                if (age == 0 && sc > 1) {
                    draw_sc = sc - 1;
                    bounce = -4;
                } else if (age == 1) {
                    bounce = -1;
                }
                int gx = x + (slot_w - 5 * draw_sc) / 2;
                int gy = logo_cy - (7 * draw_sc) / 2 + bounce;
                ui_draw_scaled_char(gx, gy, s_logo_text[i], draw_sc, true);
            }
            x += slot_w;
            if (i + 1 < LOGO_LEN) {
                x += LOGO_GAP;
            }
        }

        if (f >= 44) {
            const char *sub = "wifi pentest suite";
            int w = ssd1306_text_width(sub);
            ssd1306_draw_text((OLED_WIDTH - w) / 2, 53, sub, true);

            int bar_w = 88;
            int fill = ((f - 44) * bar_w) / (frames - 45);
            if (fill > bar_w) {
                fill = bar_w;
            }
            if (fill < 0) {
                fill = 0;
            }
            ssd1306_fill_rect(20, 62, fill, 2, true);
        }

        ssd1306_flush();
        vTaskDelay(pdMS_TO_TICKS(18));
    }
}

static int menu_count(void)
{
    if (s_level == 0) {
        return 5;
    }
    if (s_level == 1) {
        return s_branch == MENU_BRANCH_BLE ? 3 : 4;
    }
    if (s_level == 2) {
        return s_branch == MENU_BRANCH_BLE ? 5 : 2;
    }
    return 2;
}

static const char *menu_item(int i)
{
    if (s_level == 0) {
        static const char *const items[] = { "Wifi", "BLE", "About", "Games", "Help" };
        return items[i];
    }
    if (s_level == 1) {
        if (s_branch == MENU_BRANCH_BLE) {
            static const char *const items[] = { "Apple Spam", "Android Spam", "Android Auto" };
            return items[i];
        }
        static const char *const items[] = { "Deauth", "Beacon Flood", "AP Attacks", "Guardian" };
        return items[i];
    }
    if (s_branch == MENU_BRANCH_BLE) {
        static const char *const items[] = { "All Androids", "Samsung", "Google", "Xiaomi", "Other Android" };
        return items[i];
    }
    static const char *const items[] = { "Rogue AP", "Evil Portal" };
    return items[i];
}

static const app_t *menu_item_app(int i)
{
    if (s_level == 1) {
        if (s_branch == MENU_BRANCH_BLE) {
            if (i == 0) {
                return &app_ble_spam;
            }
            if (i == 2) {
                return &app_ble_auto;
            }
            return NULL;
        }
        if (i == 0) {
            return &app_deauth;
        }
        if (i == 1) {
            return &app_beacon_flood;
        }
        return i == 3 ? &app_guardian : NULL;
    }
    if (s_level == 2) {
        if (s_branch == MENU_BRANCH_BLE) {
            if (i == 0) {
                return &app_ble_all_android;
            }
            if (i == 1) {
                return &app_ble_android;
            }
            if (i == 2) {
                return &app_ble_google;
            }
            if (i == 3) {
                return &app_ble_xiaomi;
            }
            return &app_ble_other;
        }
        return i == 0 ? &app_rogue_ap : &app_evil_portal;
    }
    return NULL;
}

static float ease_in_out_cubic(float t)
{
    if (t < 0.5f) {
        return 4.0f * t * t * t;
    }
    float u = -2.0f * t + 2.0f;
    return 1.0f - (u * u * u) / 2.0f;
}

static int menu_anim_dist(int64_t now_ms)
{
    int64_t elapsed = now_ms - s_anim_start_ms;
    if (elapsed <= 0) {
        return 0;
    }
    if (elapsed >= s_anim_duration_ms) {
        return s_anim_travel;
    }
    float t = (float)elapsed / (float)s_anim_duration_ms;
    return (int)(ease_in_out_cubic(t) * (float)s_anim_travel + 0.5f);
}

static const uint32_t *menu_icon(int i)
{
    if (s_level == 1) {
        if (s_branch == MENU_BRANCH_BLE) {
            static const uint32_t *const icons[] = { s_icon_ble_apple, s_icon_ble_android, s_icon_ble_auto };
            return icons[i];
        }
        static const uint32_t *const icons[] = { s_icon_deauth, s_icon_beacon, s_icon_portal, s_icon_guardian };
        return icons[i];
    }
    if (s_level == 2) {
        if (s_branch == MENU_BRANCH_BLE) {
            return s_icon_ble_android;
        }
        return i == 0 ? s_icon_rogue : s_icon_portal;
    }
    return NULL;
}

static void draw_root_icon(int idx, int dx)
{
    static const uint32_t *const icons[] = {
        s_icon_root_wifi, s_icon_root_ble, s_icon_root_about,
        s_icon_root_games, s_icon_root_help,
    };
    if (idx < 0 || idx >= (int)(sizeof(icons) / sizeof(icons[0]))) {
        return;
    }
    ui_draw_bitmap32(48 + dx, 4, icons[idx], false);
}

static void draw_home_page(int idx, int dx)
{
    int label_y = 39;
    if (s_level == 0) {
        draw_root_icon(idx, dx);
    } else {
        const uint32_t *icon = menu_icon(idx);
        if (icon) {
            ui_draw_bitmap32(48 + dx, 4, icon, false);
        } else {
            label_y = 21;
        }
    }
    const char *label = menu_item(idx);
    int w = ui_big_condensed_width(label);
    ui_big_condensed((OLED_WIDTH - w) / 2 + dx, label_y, label, true);
}

static void draw_submenu_list(const char *title)
{
    ssd1306_clear();
    int count = menu_count();
    int sel = s_sel[s_level];
    int start_y = 13;
    int row_h = 8;
    ui_header(title);
    for (int i = 0; i < count; i++) {
        int y = start_y + i * row_h;
        if (i == sel) {
            ui_fill_round_rect(0, y - 1, OLED_WIDTH, 8);
            ssd1306_draw_text(4, y, menu_item(i), false);
        } else {
            ssd1306_draw_text(4, y, menu_item(i), true);
        }
    }
    ui_fill_round_rect(86, 54, 40, 9);
    ssd1306_draw_text(88, 55, "< Back", false);
    ssd1306_flush();
}

static void draw_home_frame(int from_idx, int to_idx, int dist)
{
    if (s_level == 2 && s_branch == MENU_BRANCH_BLE) {
        draw_submenu_list("Spam Androids");
        return;
    }
    if (s_level == 2 && s_branch == MENU_BRANCH_WIFI) {
        draw_submenu_list("AP Attacks");
        return;
    }

    ssd1306_clear();

    if (dist >= 0) {
        if (s_anim_linear) {
            int count = menu_count();
            for (int i = 0; i < count; i++) {
                int off = i - from_idx;
                if (s_anim_dir > 0 && off < 0) {
                    off += count;
                } else if (s_anim_dir < 0 && off > 0) {
                    off -= count;
                }
                int dx = off * MENU_TRAVEL - s_anim_dir * dist;
                if (dx > -MENU_TRAVEL && dx < MENU_TRAVEL) {
                    draw_home_page(i, dx);
                }
            }
        } else {
            int old_dx = -s_anim_dir * dist;
            int new_dx = s_anim_dir * (s_anim_travel - dist);
            draw_home_page(from_idx, old_dx);
            draw_home_page(to_idx, new_dx);
        }
    } else {
        draw_home_page(to_idx, 0);
    }

    int count = menu_count();
    int sel = s_sel[s_level];
    int widths[8];
    int total = 0;
    for (int i = 0; i < count; i++) {
        widths[i] = (i == sel) ? 8 : 4;
        total += widths[i];
        if (i > 0) {
            total += 4;
        }
    }
    int x = (OLED_WIDTH - total) / 2;
    for (int i = 0; i < count; i++) {
        if (i == sel) {
            ui_fill_round_rect(x, 56, widths[i], 4);
        } else {
            ssd1306_fill_rect(x, 57, widths[i], 3, true);
        }
        x += widths[i] + 4;
    }

    if (s_level > 0) {
        ui_fill_round_rect(86, 54, 40, 9);
        ssd1306_draw_text(88, 55, "< Back", false);
    }

    ssd1306_flush();
}

static void draw_home_static(void)
{
    draw_home_frame(-1, s_sel[s_level], -1);
}

static void begin_menu_anim(int from_idx, int to_idx, int dir, int steps)
{
    int count = menu_count();
    s_anim_from = from_idx;
    s_anim_to = to_idx;
    s_anim_dir = dir;
    s_anim_linear = count > 2 && steps > 1;
    s_anim_travel = MENU_TRAVEL * steps;
    s_anim_duration_ms = MENU_ANIM_MS * steps;
    s_anim_start_ms = esp_timer_get_time() / 1000;
    s_animating = true;
    draw_home_frame(from_idx, to_idx, 0);
}

static void menu_move(int dir)
{
    int count = menu_count();
    int old = s_sel[s_level];
    int now_sel = (old + dir + count) % count;
    if (now_sel == old) {
        return;
    }
    bool wrapped = (dir > 0 && old == count - 1) || (dir < 0 && old == 0);
    int steps = (wrapped && count > 2) ? count - 1 : 1;
    s_sel[s_level] = now_sel;
    if (s_level == 2) {
        s_animating = false;
        draw_home_static();
    } else {
        begin_menu_anim(old, now_sel, dir, steps);
    }
}

#define HELP_PAGES 11

static const char *const s_help_pages[HELP_PAGES][5] = {
    {
        "UP/DN: move / choose",
        "SELECT: open/confirm",
        "SELECT: pause/toggle",
        "Hold SELECT: go back",
        "Menus wrap around",
    },
    {
        "UP/DN: change app",
        "SELECT: open app",
        "Hold SELECT: go back",
        "Wifi / BLE / About",
        "Games / Help",
    },
    {
        "Wifi menu",
        "Deauth",
        "Beacon Flood",
        "AP Attacks (submenu)",
        "Hold SELECT: go back",
    },
    {
        "Deauth: AP/Client/All",
        "AP: target network",
        "Client: target device",
        "All: no SSID list",
        "Hold SELECT: go back",
    },
    {
        "Beacon Flood",
        "Broadcasts fake APs",
        "Hops channels 1-13",
        "SELECT: pause/resume",
        "Hold SELECT: go back",
    },
    {
        "Rogue AP: twin AP",
        "Pick a target AP",
        "Open AP + deauth run",
        "SELECT: pause deauth",
        "Hold SELECT: go back",
    },
    {
        "Open AP + fake login",
        "Pick SSID + page",
        "Captures user/pass",
        "SELECT: cycle page",
        "Hold SELECT: go back",
    },
    {
        "Guardian: monitor",
        "All: hop 1-13 ch",
        "Select: lock an AP",
        "Alerts: deauth/flood",
        "OK: reset counters",
    },
    {
        "BLE: spam menu",
        "Apple / Android / Auto",
        "Androids: brands",
        "Google/Xiaomi included",
        "Hold SELECT: go back",
    },
    {
        "Apple Spam: menu",
        "Spam All Apple",
        "Spam All iPhones",
        "Spam Apple+iPhone",
        "Hold SELECT: go back",
    },
    {
        "Games: 4 titles",
        "UP/DN: move",
        "SELECT: play",
        "In game: UP/DN only",
        "SELECT: exit game",
    },
};

static void draw_empty_screen(const char *title)
{
    ui_header(title);
    ui_center(29, "Coming soon");
    ui_footer_back("");
    ssd1306_flush();
}

static void draw_about_screen(void)
{
    ui_header("About");
    ui_center(19, "C3-net v2.0.0");
    ui_center(30, "MIT License");
    ui_center(41, "github.com/fsrvr");
    ui_footer_back("");
    ssd1306_flush();
}

static void draw_help_screen(void)
{
    char title[24];
    snprintf(title, sizeof(title), "Help %d/%d", s_help_page + 1, HELP_PAGES);
    ui_header(title);
    for (int i = 0; i < 5; i++) {
        ssd1306_draw_text(4, 14 + i * 8, s_help_pages[s_help_page][i], true);
    }
    ui_footer_back("UP/DN:Pages");
    ssd1306_flush();
}

static void draw_screen(void)
{
    ssd1306_clear();
    switch (s_screen) {
    case SCREEN_ABOUT:
        draw_about_screen();
        break;
    case SCREEN_GAMES:
        draw_empty_screen("Games");
        break;
    case SCREEN_HELP:
        draw_help_screen();
        break;
    default:
        break;
    }
}

static void screen_open(screen_t screen)
{
    s_animating = false;
    s_screen = screen;
    s_help_page = 0;
    draw_screen();
}

static void screen_handle_event(btn_event_t evt)
{
    if (s_screen != SCREEN_HELP) {
        return;
    }
    if (evt == BTN_EVT_UP) {
        s_help_page = (s_help_page + HELP_PAGES - 1) % HELP_PAGES;
        draw_screen();
    } else if (evt == BTN_EVT_DOWN || evt == BTN_EVT_SELECT) {
        s_help_page = (s_help_page + 1) % HELP_PAGES;
        draw_screen();
    }
}

static void menu_handle_event(btn_event_t evt)
{
    int sel = s_sel[s_level];

    if (evt == BTN_EVT_UP) {
        menu_move(-1);
    } else if (evt == BTN_EVT_DOWN) {
        menu_move(1);
    } else if (evt == BTN_EVT_SELECT_LONG && s_level > 0) {
        s_level--;
        s_animating = false;
        draw_home_static();
    } else if (evt == BTN_EVT_SELECT) {
        if (s_level == 0) {
            if (sel == 0) {
                s_branch = MENU_BRANCH_WIFI;
                s_level = 1;
                s_sel[1] = 0;
                s_sel[2] = 0;
                s_animating = false;
                draw_home_static();
            } else if (sel == 1) {
                s_branch = MENU_BRANCH_BLE;
                s_level = 1;
                s_sel[1] = 0;
                s_sel[2] = 0;
                s_animating = false;
                draw_home_static();
            } else if (sel == 2) {
                screen_open(SCREEN_ABOUT);
            } else if (sel == 3) {
                s_animating = false;
                s_cur = &app_games;
                if (s_cur->enter) {
                    s_cur->enter();
                }
            } else {
                screen_open(SCREEN_HELP);
            }
            return;
        }
        if (s_level == 1 && s_branch == MENU_BRANCH_WIFI && sel == 2) {
            s_level = 2;
            s_sel[2] = 0;
            s_animating = false;
            draw_home_static();
            return;
        }
        if (s_level == 1 && s_branch == MENU_BRANCH_BLE && sel == 1) {
            s_level = 2;
            s_sel[2] = 0;
            s_animating = false;
            draw_home_static();
            return;
        }
        const app_t *app = menu_item_app(sel);
        if (app) {
            s_animating = false;
            s_cur = app;
            if (s_cur->enter) {
                s_cur->enter();
            }
        }
    }
}
void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGW("main", "nvs init failed: %s", esp_err_to_name(ret));
    }

    esp_err_t oled = ssd1306_init();
    if (oled != ESP_OK) {
        ESP_LOGE("main", "oled init failed: %s", esp_err_to_name(oled));
    }

    buttons_init();
    splash();
    draw_home_static();

    for (;;) {
        if (s_screen != SCREEN_NONE) {
            btn_event_t evt;
            if (buttons_get_event(&evt, pdMS_TO_TICKS(50))) {
                if (evt == BTN_EVT_SELECT_LONG) {
                    s_screen = SCREEN_NONE;
                    s_animating = false;
                    draw_home_static();
                } else {
                    screen_handle_event(evt);
                }
            }
        } else if (!s_cur) {
            btn_event_t evt;
            TickType_t wait = s_animating ? pdMS_TO_TICKS(12) : pdMS_TO_TICKS(40);
            if (buttons_get_event(&evt, wait)) {
                menu_handle_event(evt);
            }
            if (s_animating && !s_cur) {
                int64_t now = esp_timer_get_time() / 1000;
                if (now - s_anim_start_ms >= s_anim_duration_ms) {
                    s_animating = false;
                    draw_home_static();
                } else {
                    draw_home_frame(s_anim_from, s_anim_to, menu_anim_dist(now));
                }
            }
        } else {
            btn_event_t evt;
            if (buttons_get_event(&evt, pdMS_TO_TICKS(50))) {
                if (evt == BTN_EVT_SELECT_LONG) {
                    if (s_cur->leave) {
                        s_cur->leave();
                    }
                    s_cur = NULL;
                    s_animating = false;
                    draw_home_static();
                } else if (s_cur->event) {
                    s_cur->event(evt);
                    if (s_cur && s_cur->exit_requested && s_cur->exit_requested()) {
                        if (s_cur->leave) {
                            s_cur->leave();
                        }
                        s_cur = NULL;
                        s_animating = false;
                        draw_home_static();
                    }
                }
            }
            if (s_cur && s_cur->tick) {
                s_cur->tick();
            }
        }
    }
}
