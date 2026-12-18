#pragma once
#include <stdbool.h>
#include <stdint.h>

#define UI_LINE_H 8
#define UI_TOP_H 10
#define UI_BOTTOM_Y 56

void ui_header(const char *title);
void ui_footer(const char *text);
void ui_text(int x, int y, const char *s);
void ui_text_inv(int x, int y, int w, const char *s);
void ui_center(int y, const char *s);
void ui_big_text(int x, int y, const char *s);
void ui_big_center(int y, const char *s);
void ui_draw_bitmap16(int x, int y, const uint16_t *rows, bool invert);
void ui_arc(int cx, int cy, int r, int start_deg, int end_deg);
void ui_ellipse(int cx, int cy, int rx, int ry);
void ui_ellipse_arc(int cx, int cy, int rx, int ry, float start_deg, float end_deg);
void ui_draw_scaled_char(int x, int y, char c, int scale, bool on);
