#include "ui.h"
#include "display/ssd1306.h"
#include "display/font5x7.h"
#include "config.h"
#include <string.h>
#include <math.h>

void ui_header(const char *title)
{
    ssd1306_fill_rect(0, 0, OLED_WIDTH, UI_TOP_H, true);
    ssd1306_draw_text(2, 2, title, false);
}

void ui_footer(const char *text)
{
    ssd1306_fill_rect(0, UI_BOTTOM_Y - 1, OLED_WIDTH, 1, true);
    ssd1306_draw_text(2, UI_BOTTOM_Y, text, true);
}

void ui_text(int x, int y, const char *s)
{
    ssd1306_draw_text(x, y, s, true);
}

void ui_text_inv(int x, int y, int w, const char *s)
{
    ssd1306_fill_rect(x, y, w, 8, true);
    ssd1306_draw_text(x + 1, y, s, false);
}

void ui_center(int y, const char *s)
{
    int w = ssd1306_text_width(s);
    int x = (OLED_WIDTH - w) / 2;
    if (x < 0) {
        x = 0;
    }
    ssd1306_draw_text(x, y, s, true);
}

void ui_big_text(int x, int y, const char *s)
{
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 0x20 || c > 0x7E) {
            c = '?';
        }
        const uint8_t *glyph = font5x7[c - 0x20];
        for (int col = 0; col < 5; col++) {
            for (int row = 0; row < 7; row++) {
                if ((glyph[col] >> row) & 1) {
                    ssd1306_fill_rect(x + col * 2, y + row * 2, 2, 2, true);
                }
            }
        }
        x += 12;
    }
}

void ui_big_center(int y, const char *s)
{
    int len = (int)strlen(s);
    int w = len * 12 - 2;
    int x = (OLED_WIDTH - w) / 2;
    if (x < 0) {
        x = 0;
    }
    ui_big_text(x, y, s);
}

void ui_draw_bitmap16(int x, int y, const uint16_t *rows, bool invert)
{
    for (int r = 0; r < 16; r++) {
        uint16_t bits = rows[r];
        for (int c = 0; c < 16; c++) {
            bool on = (bits >> (15 - c)) & 1;
            if (invert) {
                on = !on;
            }
            if (on) {
                ssd1306_set_pixel(x + c, y + r, true);
            }
        }
    }
}

void ui_arc(int cx, int cy, int r, int start_deg, int end_deg)
{
    const float pi = 3.14159265f;
    float a0 = (float)start_deg * pi / 180.0f;
    float a1 = (float)end_deg * pi / 180.0f;
    float step = 0.05f;
    for (float a = a0; a <= a1; a += step) {
        int x = cx + (int)(cosf(a) * (float)r);
        int y = cy + (int)(sinf(a) * (float)r);
        ssd1306_set_pixel(x, y, true);
    }
}
