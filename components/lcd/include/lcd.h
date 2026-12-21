#pragma once

#include <stdint.h>
#include "driver/gpio.h"

/* ---------- Pines (ESP32 clasico) ---------- */
/* SCL -> GPIO14 (SCLK) y SDA -> GPIO13 (MOSI) se definen en spi.c */
#define LCD_PIN_CS   GPIO_NUM_15
#define LCD_PIN_DC   GPIO_NUM_2
//#define LCD_PIN_RST  GPIO_NUM_17
//#define LCD_PIN_BLK  GPIO_NUM_32

#define LCD_DC(x)   gpio_set_level(LCD_PIN_DC,  (x))
#define LCD_RST(x)  ((void)0) //gpio_set_level(LCD_PIN_RST, (x))
#define LCD_BLK(x)  ((void)0) //gpio_set_level(LCD_PIN_BLK, (x))

/* ---------- Colores RGB565 ---------- */
#define WHITE    0xFFFF
#define BLACK    0x0000
#define RED      0xF800
#define GREEN    0x07E0
#define BLUE     0x001F
#define YELLOW   0xFFE0
#define CYAN     0x07FF
#define MAGENTA  0xF81F

/* ---------- API ---------- */
void lcd_write_cmd(uint8_t cmd);
void lcd_write_data(uint8_t data);
void lcd_write_data16(uint16_t data);
void lcd_write_datan(uint8_t *data, uint16_t length);
void lcd_hard_reset(void);
void lcd_on(void);
void lcd_off(void);
void lcd_set_window(uint16_t xstar, uint16_t ystar, uint16_t xend, uint16_t yend);
void lcd_clear(uint16_t color);
void lcd_init(void);
void lcd_set_cursor(uint16_t xpos, uint16_t ypos);
void lcd_draw_pixel(uint16_t x, uint16_t y, uint16_t color);
void lcd_show_char(uint8_t line, uint8_t column, uint8_t chr, uint16_t fontcolor, uint16_t backgroundcolor);
void lcd_show_string(uint8_t line, uint8_t column, char *string, uint16_t fontcolor, uint16_t backgroundcolor);
void lcd_show_num(uint8_t line, uint8_t column, uint32_t number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor);
void lcd_show_hexnum(uint8_t line, uint8_t column, uint32_t number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor);
void lcd_show_float(uint8_t line, uint8_t column, float number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor);
void lcd_show_picture(uint8_t *img);
void dibujar_linea_horizontal(int x_inicio, int x_fin, int y, uint16_t color);
void dibujar_linea_vertical(int x, int y_inicio, int y_fin, uint16_t color);