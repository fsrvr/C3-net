#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

esp_err_t ssd1306_init(void);
void ssd1306_clear(void);
void ssd1306_flush(void);
void ssd1306_set_pixel(int x, int y, bool on);
void ssd1306_fill_rect(int x, int y, int w, int h, bool on);
void ssd1306_draw_rect(int x, int y, int w, int h, bool on);
void ssd1306_draw_char(int x, int y, char c, bool on);
void ssd1306_draw_text(int x, int y, const char *s, bool on);
void ssd1306_draw_text_inv(int x, int y, int w, const char *s);
int ssd1306_text_width(const char *s);
