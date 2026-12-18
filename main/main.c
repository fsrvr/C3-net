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



#define MENU_ANIM_MS 110
#define MENU_SLIDE_PX 18

static int s_level;
static int s_sel[2];
static const app_t *s_cur;

static bool s_animating;
static int s_anim_dir;
static int64_t s_anim_start_ms;

static const char s_logo_text[] = "C3-NET";
static const int s_logo_scale[] = { 2, 3, 4, 4, 3, 2 };
#define LOGO_GAP 3
#define LOGO_LEN ((int)(sizeof(s_logo_scale) / sizeof(s_logo_scale[0])))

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
    return s_level == 0 ? 3 : 2;
}

static const char *menu_title(void)
{
    return s_level == 0 ? BRUCE_NAME " v" BRUCE_VERSION : "Evil Portal";
}

static const char *menu_item(int i)
{
    if (s_level == 0) {
        static const char *const items[] = { "Deauth", "Beacon Flood", "Evil Portal" };
        return items[i];
    }
    static const char *const items[] = { "Rogue AP", "Evil Portal" };
    return items[i];
}

static const app_t *menu_item_app(int i)
{
    if (s_level == 0) {
        return i == 0 ? &app_deauth : &app_beacon_flood;
    }
    return i == 0 ? &app_rogue_ap : &app_evil_portal;
}

static float ease_out_cubic(float t)
{
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

static int menu_anim_offset(int64_t now_ms)
{
    int64_t elapsed = now_ms - s_anim_start_ms;
    if (elapsed <= 0) {
        return s_anim_dir * MENU_SLIDE_PX;
    }
    if (elapsed >= MENU_ANIM_MS) {
        return 0;
    }
    float t = (float)elapsed / (float)MENU_ANIM_MS;
    float off = (1.0f - ease_out_cubic(t)) * (float)(s_anim_dir * MENU_SLIDE_PX);
    return s_anim_dir > 0 ? (int)(off + 0.5f) : (int)(off - 0.5f);
}

static void draw_menu_frame(int big_offset)
{
    int sel = s_sel[s_level];
    int count = menu_count();

    ssd1306_clear();

    ui_fill_round_rect(2, 23, OLED_WIDTH - 4, 16);
    ui_big_condensed_center(24 + big_offset, menu_item(sel), false);

    ui_header(menu_title());

    if (s_level == 0) {
        ui_center(13, menu_item((sel - 1 + count) % count));
        ui_center(42, menu_item((sel + 1) % count));
    } else if (sel == 1) {
        ui_center(13, menu_item(0));
    } else {
        ui_center(42, menu_item(1));
    }

    if (s_level == 0) {
        ui_footer("UP/DN  OK:Open");
    } else {
        ui_footer_back("OK:run");
    }
    ssd1306_flush();
}

static void draw_menu_static(void)
{
    draw_menu_frame(0);
}

static void begin_menu_anim(int dir)
{
    s_anim_dir = dir;
    s_anim_start_ms = esp_timer_get_time() / 1000;
    s_animating = true;
    draw_menu_frame(menu_anim_offset(s_anim_start_ms));
}

static void menu_move(int dir)
{
    int count = menu_count();
    int old = s_sel[s_level];
    int now_sel = (old + dir + count) % count;
    if (now_sel == old) {
        return;
    }
    s_sel[s_level] = now_sel;
    begin_menu_anim(dir);
}

static void menu_handle_event(btn_event_t evt)
{
    int sel = s_sel[s_level];

    if (evt == BTN_EVT_UP) {
        menu_move(-1);
    } else if (evt == BTN_EVT_DOWN) {
        menu_move(1);
    } else if (evt == BTN_EVT_SELECT_LONG && s_level == 1) {
        s_level = 0;
        s_animating = false;
        draw_menu_static();
    } else if (evt == BTN_EVT_SELECT) {
        if (s_level == 0 && sel == 2) {
            s_level = 1;
            s_animating = false;
            draw_menu_static();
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
    draw_menu_static();

    for (;;) {
        if (!s_cur) {
            btn_event_t evt;
            TickType_t wait = s_animating ? pdMS_TO_TICKS(12) : pdMS_TO_TICKS(40);
            if (buttons_get_event(&evt, wait)) {
                menu_handle_event(evt);
            }
            if (s_animating && !s_cur) {
                int64_t now = esp_timer_get_time() / 1000;
                if (now - s_anim_start_ms >= MENU_ANIM_MS) {
                    s_animating = false;
                    draw_menu_frame(0);
                } else {
                    draw_menu_frame(menu_anim_offset(now));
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
                    draw_menu_static();
                } else if (s_cur->event) {
                    s_cur->event(evt);
                }
            }
            if (s_cur && s_cur->tick) {
                s_cur->tick();
            }
        }
    }
}
