#include "ssd1306.h"
#include "font5x7.h"
#include "config.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include <string.h>

#define SSD1306_WIDTH OLED_WIDTH
#define SSD1306_HEIGHT OLED_HEIGHT
#define SSD1306_PAGES (SSD1306_HEIGHT / 8)
#define SSD1306_TIMEOUT_MS 100

static const char *TAG = "ssd1306";
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;
static uint8_t s_fb[SSD1306_WIDTH * SSD1306_PAGES];
static uint8_t s_tx[1 + SSD1306_WIDTH * SSD1306_PAGES];

static const uint8_t s_init_cmds[] = {
    0xAE, 0x20, 0x00, 0xB0, 0xC8, 0x00, 0x10, 0x40,
    0x81, 0x7F, 0xA1, 0xA6, 0xA8, 0x3F, 0xA4, 0xD3,
    0x00, 0xD5, 0x80, 0xD9, 0xF1, 0xDA, 0x12, 0xDB,
    0x40, 0x8D, 0x14, 0xAF,
};

static esp_err_t write_cmds(const uint8_t *cmds, size_t len)
{
    if (!s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    uint8_t buf[64];
    if (len + 1 > sizeof(buf)) {
        return ESP_ERR_INVALID_SIZE;
    }
    buf[0] = 0x00;
    memcpy(&buf[1], cmds, len);
    return i2c_master_transmit(s_dev, buf, len + 1, SSD1306_TIMEOUT_MS);
}

static const struct {
    int sda;
    int scl;
} s_pin_pairs[] = {
    { PIN_I2C_SDA, PIN_I2C_SCL },
    { 8, 9 }, { 9, 8 }, { 5, 4 }, { 6, 7 }, { 7, 6 },
    { 4, 6 }, { 6, 4 }, { 4, 7 }, { 7, 4 }, { 4, 8 }, { 8, 4 },
    { 4, 9 }, { 9, 4 }, { 4, 10 }, { 10, 4 }, { 5, 6 }, { 6, 5 },
    { 5, 7 }, { 7, 5 }, { 5, 8 }, { 8, 5 }, { 5, 9 }, { 9, 5 },
    { 5, 10 }, { 10, 5 }, { 6, 8 }, { 8, 6 }, { 6, 9 }, { 9, 6 },
    { 6, 10 }, { 10, 6 }, { 7, 8 }, { 8, 7 }, { 7, 9 }, { 9, 7 },
    { 7, 10 }, { 10, 7 }, { 8, 10 }, { 10, 8 }, { 9, 10 }, { 10, 9 },
    { 3, 4 }, { 4, 3 }, { 3, 5 }, { 5, 3 }, { 3, 6 }, { 6, 3 },
    { 3, 7 }, { 7, 3 }, { 3, 8 }, { 8, 3 }, { 3, 9 }, { 9, 3 },
    { 3, 10 }, { 10, 3 },
};

static const uint8_t s_oled_addrs[] = { OLED_I2C_ADDR, 0x3D };

esp_err_t ssd1306_init(void)
{
    uint8_t found_addr = 0;
    int found_sda = -1;
    int found_scl = -1;

    for (size_t i = 0; i < sizeof(s_pin_pairs) / sizeof(s_pin_pairs[0]); i++) {
        if (found_sda >= 0) {
            break;
        }
        int sda = s_pin_pairs[i].sda;
        int scl = s_pin_pairs[i].scl;

        i2c_master_bus_config_t bus_cfg = {
            .i2c_port = I2C_NUM_0,
            .sda_io_num = sda,
            .scl_io_num = scl,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true,
        };
        i2c_master_bus_handle_t bus = NULL;
        if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
            continue;
        }

        for (size_t a = 0; a < sizeof(s_oled_addrs); a++) {
            if (i2c_master_probe(bus, s_oled_addrs[a], 20) == ESP_OK) {
                found_sda = sda;
                found_scl = scl;
                found_addr = s_oled_addrs[a];
                s_bus = bus;
                break;
            }
        }

        if (found_sda < 0) {
            i2c_del_master_bus(bus);
        }
    }

    if (found_sda < 0) {
        ESP_LOGE(TAG, "no OLED found on any I2C pin pair (check wiring/power)");
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGI(TAG, "OLED found: SDA=GPIO%d SCL=GPIO%d addr=0x%02X",
             found_sda, found_scl, found_addr);

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = found_addr,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(s_bus, &dev_cfg, &s_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2c device add failed: %s", esp_err_to_name(err));
        return err;
    }

    err = write_cmds(s_init_cmds, sizeof(s_init_cmds));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "oled init cmd failed: %s", esp_err_to_name(err));
        return err;
    }

    ssd1306_clear();
    ssd1306_flush();
    return ESP_OK;
}

void ssd1306_clear(void)
{
    memset(s_fb, 0, sizeof(s_fb));
}

void ssd1306_set_pixel(int x, int y, bool on)
{
    if (x < 0 || x >= SSD1306_WIDTH || y < 0 || y >= SSD1306_HEIGHT) {
        return;
    }
    int page = y / 8;
    int bit = y % 8;
    uint8_t mask = (uint8_t)(1u << bit);
    if (on) {
        s_fb[page * SSD1306_WIDTH + x] |= mask;
    } else {
        s_fb[page * SSD1306_WIDTH + x] &= (uint8_t)~mask;
    }
}

void ssd1306_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            ssd1306_set_pixel(x + i, y + j, on);
        }
    }
}

void ssd1306_draw_rect(int x, int y, int w, int h, bool on)
{
    for (int i = 0; i < w; i++) {
        ssd1306_set_pixel(x + i, y, on);
        ssd1306_set_pixel(x + i, y + h - 1, on);
    }
    for (int j = 0; j < h; j++) {
        ssd1306_set_pixel(x, y + j, on);
        ssd1306_set_pixel(x + w - 1, y + j, on);
    }
}

void ssd1306_draw_char(int x, int y, char c, bool on)
{
    unsigned char uc = (unsigned char)c;
    if (uc < 0x20 || uc > 0x7E) {
        uc = '?';
    }
    const uint8_t *glyph = font5x7[uc - 0x20];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if ((bits >> row) & 1) {
                ssd1306_set_pixel(x + col, y + row, on);
            }
        }
    }
}

void ssd1306_draw_text(int x, int y, const char *s, bool on)
{
    while (*s) {
        ssd1306_draw_char(x, y, *s, on);
        x += 6;
        s++;
    }
}

void ssd1306_draw_text_inv(int x, int y, int w, const char *s)
{
    ssd1306_fill_rect(x, y - 1, w, 9, true);
    ssd1306_draw_text(x + ((w - ssd1306_text_width(s)) / 2), y, s, false);
}

int ssd1306_text_width(const char *s)
{
    return (int)strlen(s) * 6;
}

void ssd1306_flush(void)
{
    if (!s_dev) {
        return;
    }
    s_tx[0] = 0x40;
    memcpy(&s_tx[1], s_fb, sizeof(s_fb));

    uint8_t addr_cmds[6] = {
        0x21, 0, SSD1306_WIDTH - 1,
        0x22, 0, SSD1306_PAGES - 1,
    };
    if (write_cmds(addr_cmds, sizeof(addr_cmds)) != ESP_OK) {
        return;
    }
    i2c_master_transmit(s_dev, s_tx, sizeof(s_tx), SSD1306_TIMEOUT_MS);
}
