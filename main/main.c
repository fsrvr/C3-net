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



#define MENU_Y 15
#define MENU_ROW_H 11
#define MENU_ANIM_MS 160

static int s_level;
static int s_sel[2];
static const app_t *s_cur;

static bool s_animating;
static int s_anim_target;
static int64_t s_anim_start_ms;
static float s_anim_from_y;
static float s_anim_to_y;

static const char s_logo_text[] = "C3-nEt";
static const int s_logo_scale[] = { 2, 2, 2, 3, 3, 2 };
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
                total_w += 2;
            }
        }
        int x = (OLED_WIDTH - total_w) / 2;
        const int baseline = 37;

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
                    bounce = -5;
                } else if (age == 1) {
                    bounce = -2;
                }
                int gx = x + (slot_w - 5 * draw_sc) / 2;
                int gy = baseline - 7 * draw_sc + bounce;
                ui_draw_scaled_char(gx, gy, s_logo_text[i], draw_sc, true);
            }
            x += slot_w;
            if (i + 1 < LOGO_LEN) {
                x += 2;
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

static float menu_target_y(int idx)
{
    return (float)(MENU_Y + idx * MENU_ROW_H);
}

static float ease_out_back(float t)
{
    const float c1 = 1.25f;
    const float c3 = c1 + 1.0f;
    float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

static float anim_bar_y(int64_t now_ms)
{
    int64_t elapsed = now_ms - s_anim_start_ms;
    if (elapsed <= 0) {
        return s_anim_from_y;
    }
    if (elapsed >= MENU_ANIM_MS) {
        return s_anim_to_y;
    }
    float t = (float)elapsed / (float)MENU_ANIM_MS;
    return s_anim_from_y + (s_anim_to_y - s_anim_from_y) * ease_out_back(t);
}

static void draw_menu_frame(float bar_y, int target)
{
    int by = (int)(bar_y + 0.5f);

    ssd1306_clear();
    ui_header(menu_title());

    ssd1306_fill_rect(0, by, OLED_WIDTH, 9, true);

    for (int i = 0; i < menu_count(); i++) {
        int y = MENU_Y + i * MENU_ROW_H + 1;
        ssd1306_draw_text(4, y, menu_item(i), i != target);
    }

    ui_footer(s_level == 0 ? "UP/DN move OK run" : "OK run hold:back");
    ssd1306_flush();
}

static void draw_menu_static(void)
{
    int target = s_sel[s_level];
    draw_menu_frame(menu_target_y(target), target);
}

static void begin_menu_anim(float from_y, int target)
{
    s_anim_from_y = from_y;
    s_anim_to_y = menu_target_y(target);
    s_anim_target = target;
    s_anim_start_ms = esp_timer_get_time() / 1000;
    s_animating = true;
    draw_menu_frame(from_y, target);
}

static void menu_move(int dir)
{
    int count = menu_count();
    int old = s_sel[s_level];
    int now_sel = (old + dir + count) % count;
    if (now_sel == old) {
        return;
    }
    int64_t now = esp_timer_get_time() / 1000;
    float from_y = menu_target_y(old);
    if (s_animating) {
        from_y = anim_bar_y(now);
    }
    s_sel[s_level] = now_sel;
    begin_menu_anim(from_y, now_sel);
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
                    draw_menu_frame(s_anim_to_y, s_anim_target);
                } else {
                    draw_menu_frame(anim_bar_y(now), s_anim_target);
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
