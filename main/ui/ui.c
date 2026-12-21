#include "ui.h"
#include "display/ssd1306.h"
#include "display/font5x7.h"
#include "config.h"
#include <string.h>
#include <math.h>

void ui_header(const char *title)
{
    ssd1306_draw_text(4, 2, title, true);
    ssd1306_fill_rect(4, 10, OLED_WIDTH - 8, 1, true);
}

void ui_footer(const char *text)
{
    ssd1306_fill_rect(4, 53, OLED_WIDTH - 8, 1, true);
    if (!text || !*text) {
        return;
    }
    int w = ssd1306_text_width(text);
    int x = (OLED_WIDTH - w) / 2;
    if (x < 4) {
        x = 4;
    }
    ssd1306_draw_text(x, 55, text, true);
}

void ui_footer_back(const char *hint)
{
    ssd1306_fill_rect(4, 53, OLED_WIDTH - 8, 1, true);
    if (hint && *hint) {
        char buf[16];
        int n = 0;
        while (hint[n] && n < 13) {
            buf[n] = hint[n];
            n++;
        }
        buf[n] = '\0';
        ssd1306_draw_text(4, 55, buf, true);
    }
    ui_fill_round_rect(86, 54, 40, 9);
    ssd1306_draw_text(88, 55, "< Back", false);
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

void ui_draw_bitmap32(int x, int y, const uint32_t *rows, bool invert)
{
    for (int r = 0; r < 32; r++) {
        uint32_t bits = rows[r];
        for (int c = 0; c < 32; c++) {
            bool on = (bits >> (31 - c)) & 1;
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

void ui_line(int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0;
    int dy = y1 - y0;
    int sx = dx < 0 ? -1 : 1;
    int sy = dy < 0 ? -1 : 1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    int err = dx - dy;
    for (;;) {
        ssd1306_set_pixel(x0, y0, true);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void ui_ellipse_arc(int cx, int cy, int rx, int ry, float start_deg, float end_deg)
{
    const float pi = 3.14159265f;
    if (end_deg <= start_deg) {
        return;
    }
    float a0 = start_deg * pi / 180.0f;
    float a1 = end_deg * pi / 180.0f;
    float step = 0.018f;
    int prev_x = 0, prev_y = 0;
    bool have_prev = false;
    for (float a = a0; a <= a1; a += step) {
        int x = cx + (int)(cosf(a) * (float)rx);
        int y = cy + (int)(sinf(a) * (float)ry);
        ssd1306_set_pixel(x, y, true);
        if (have_prev) {
            int dx = x - prev_x;
            int dy = y - prev_y;
            if (dx > 1 || dx < -1 || dy > 1 || dy < -1) {
                int steps = (dx > dy ? dx : dy);
                if (steps < 0) {
                    steps = -steps;
                }
                for (int s = 1; s < steps; s++) {
                    ssd1306_set_pixel(prev_x + (dx * s) / steps, prev_y + (dy * s) / steps, true);
                }
            }
        }
        prev_x = x;
        prev_y = y;
        have_prev = true;
    }
}

void ui_ellipse(int cx, int cy, int rx, int ry)
{
    ui_ellipse_arc(cx, cy, rx, ry, 0.0f, 360.0f);
}

void ui_draw_scaled_char(int x, int y, char c, int scale, bool on)
{
    if (scale < 1) {
        scale = 1;
    }
    unsigned char u = (unsigned char)c;
    if (u < 0x20 || u > 0x7E) {
        u = '?';
    }
    const uint8_t *glyph = font5x7[u - 0x20];
    for (int col = 0; col < 5; col++) {
        for (int row = 0; row < 7; row++) {
            if ((glyph[col] >> row) & 1) {
                ssd1306_fill_rect(x + col * scale, y + row * scale, scale, scale, on);
            }
        }
    }
}


static int round_inset(int row, int h)
{
    if (h < 5) {
        return 0;
    }
    if (row == 0 || row == h - 1) {
        return 2;
    }
    if (row == 1 || row == h - 2) {
        return 1;
    }
    return 0;
}

void ui_fill_round_rect(int x, int y, int w, int h)
{
    if (w < 6 || h < 4) {
        ssd1306_fill_rect(x, y, w, h, true);
        return;
    }
    for (int r = 0; r < h; r++) {
        int ins = round_inset(r, h);
        ssd1306_fill_rect(x + ins, y + r, w - 2 * ins, 1, true);
    }
}

void ui_draw_round_rect(int x, int y, int w, int h)
{
    if (w < 6 || h < 4) {
        ssd1306_draw_rect(x, y, w, h, true);
        return;
    }
    for (int r = 0; r < h; r++) {
        int ins = round_inset(r, h);
        if (r == 0 || r == h - 1) {
            ssd1306_fill_rect(x + ins, y + r, w - 2 * ins, 1, true);
        } else {
            ssd1306_set_pixel(x + ins, y + r, true);
            ssd1306_set_pixel(x + w - 1 - ins, y + r, true);
        }
    }
}

void ui_marquee(int x, int y, int w, const char *text, int phase)
{
    if (!text || w < 6) {
        return;
    }
    int cap = w / 6;
    int len = (int)strlen(text);
    if (len <= cap) {
        ssd1306_draw_text(x, y, text, true);
        return;
    }
    int max_start = len - cap;
    int cycle = max_start * 2;
    int pos = cycle > 0 ? (phase % cycle) : 0;
    if (pos < 0) {
        pos += cycle;
    }
    int start = pos <= max_start ? pos : cycle - pos;
    for (int i = 0; i < cap && start + i < len; i++) {
        ssd1306_draw_char(x + i * 6, y, text[start + i], true);
    }
}


int ui_big_condensed_width(const char *s)
{
    int n = (int)strlen(s);
    return n > 0 ? n * 10 - 1 : 0;
}

void ui_big_condensed(int x, int y, const char *s, bool on)
{
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 0x20 || c > 0x7E) {
            c = '?';
        }
        const uint8_t *glyph = font5x7[c - 0x20];
        for (int d = 0; d < 9; d++) {
            int col = (d * 5) / 9;
            uint8_t bits = glyph[col];
            for (int row = 0; row < 7; row++) {
                if ((bits >> row) & 1) {
                    ssd1306_fill_rect(x + d, y + row * 2, 1, 2, on);
                }
            }
        }
        x += 10;
    }
}

void ui_big_condensed_center(int y, const char *s, bool on)
{
    int x = (OLED_WIDTH - ui_big_condensed_width(s)) / 2;
    if (x < 0) {
        x = 0;
    }
    ui_big_condensed(x, y, s, on);
}
