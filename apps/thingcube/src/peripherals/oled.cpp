#include "oled.h"

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_ssd1306.h>
#include <string.h>

#include "../pins.h"
#include "font.h"

static const int WIDTH = 128;
static const int HEIGHT = 64;

static esp_lcd_panel_handle_t panel = nullptr;

bool oledBegin(i2c_master_bus_handle_t bus) {
    if (i2c_master_probe(bus, OLED_ADDR, 100) != ESP_OK) {
        return false;
    }

    esp_lcd_panel_io_i2c_config_t ioConfig = {};
    ioConfig.dev_addr = OLED_ADDR;
    ioConfig.scl_speed_hz = 400000;
    ioConfig.control_phase_bytes = 1;
    ioConfig.dc_bit_offset = 6;
    ioConfig.lcd_cmd_bits = 8;
    ioConfig.lcd_param_bits = 8;
    esp_lcd_panel_io_handle_t io;
    if (esp_lcd_new_panel_io_i2c(bus, &ioConfig, &io) != ESP_OK) {
        return false;
    }

    esp_lcd_panel_ssd1306_config_t vendor = {};
    vendor.height = HEIGHT;
    esp_lcd_panel_dev_config_t config = {};
    config.reset_gpio_num = -1; // no reset pin
    config.bits_per_pixel = 1;
    config.vendor_config = &vendor;
    esp_lcd_panel_handle_t created;
    if (esp_lcd_new_panel_ssd1306(io, &config, &created) != ESP_OK) {
        return false;
    }
    // Mirrored both ways, so the header pins are at the top of the module
    if (esp_lcd_panel_reset(created) != ESP_OK || esp_lcd_panel_init(created) != ESP_OK ||
        esp_lcd_panel_mirror(created, true, true) != ESP_OK ||
        esp_lcd_panel_disp_on_off(created, true) != ESP_OK) {
        return false;
    }
    panel = created;
    return true;
}

void oledText(const char *l1, const char *l2, const char *l3, const char *l4) {
    if (!panel) {
        return;
    }

    // One byte is 8 pixels of a column, lowest bit on top; rows of bytes run down the screen
    static uint8_t frame[WIDTH * HEIGHT / 8];
    memset(frame, 0, sizeof(frame));

    const char *lines[] = {l1, l2, l3, l4};
    const int ADVANCE = FONT_WIDTH + 1;
    for (int i = 0; i < 4; i++) {
        uint8_t *out = frame + i * 2 * WIDTH; // a line every 16 pixels
        for (int c = 0; lines[i] && lines[i][c] && (c + 1) * ADVANCE <= WIDTH; c++) {
            char ch = lines[i][c];
            if (ch < FONT_FIRST || ch > FONT_LAST) {
                ch = '?';
            }
            memcpy(out + c * ADVANCE, FONT[ch - FONT_FIRST], FONT_WIDTH);
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, WIDTH, HEIGHT, frame);
}
