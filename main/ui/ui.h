#pragma once
#include <stdbool.h>
#include <stdint.h>

#define UI_LINE_H 8
#define UI_TOP_H 10
#define UI_BOTTOM_Y 56

void ui_header(const char *title);
void ui_footer(const char *text);
void ui_footer_back(const char *hint);
void ui_text(int x, int y, const char *s);
void ui_text_inv(int x, int y, int w, const char *s);
void ui_center(int y, const char *s);
void ui_big_text(int x, int y, const char *s);
void ui_big_center(int y, const char *s);
void ui_draw_bitmap16(int x, int y, const uint16_t *rows, bool invert);
void ui_draw_bitmap32(int x, int y, const uint32_t *rows, bool invert);
void ui_arc(int cx, int cy, int r, int start_deg, int end_deg);
void ui_line(int x0, int y0, int x1, int y1);
void ui_ellipse(int cx, int cy, int rx, int ry);
void ui_ellipse_arc(int cx, int cy, int rx, int ry, float start_deg, float end_deg);
void ui_draw_scaled_char(int x, int y, char c, int scale, bool on);
void ui_fill_round_rect(int x, int y, int w, int h);
void ui_draw_round_rect(int x, int y, int w, int h);
void ui_marquee(int x, int y, int w, const char *text, int phase);
int ui_big_condensed_width(const char *s);
void ui_big_condensed(int x, int y, const char *s, bool on);
void ui_big_condensed_center(int y, const char *s, bool on);
