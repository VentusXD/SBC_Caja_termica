#include <string.h>
#include "lcd.h"
#include "lcdfont.h"
#include "spi.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

/* Buffer de trabajo: un bloque de 11520 bytes (5760 pixeles).
 * Sirve para clear, imagen por bloques, caracteres y lineas. */
#define LCD_WIDTH        240
#define LCD_HEIGHT       240
#define LCD_MAX_COLUMNS  15     /* 240 / 16 */
#define LCD_MAX_LINES    7      /* (y = (line-1)*32+8 .. line*32+7) <= 239 */
#define LCD_CHUNK_SIZE   11520

static uint8_t lcd_buf[LCD_CHUNK_SIZE];

/* Mutex recursivo: lcd_show_string -> lcd_show_char */
static SemaphoreHandle_t lcd_mutex = NULL;

#define LCD_LOCK()   do { if (lcd_mutex) xSemaphoreTakeRecursive(lcd_mutex, portMAX_DELAY); } while (0)
#define LCD_UNLOCK() do { if (lcd_mutex) xSemaphoreGiveRecursive(lcd_mutex); } while (0)

void lcd_write_cmd(uint8_t cmd)
{
    LCD_DC(0);
    spi2_write_data(&cmd, 1);
}

void lcd_write_data(uint8_t data)
{
    LCD_DC(1);
    spi2_write_data(&data, 1);
}

void lcd_write_data16(uint16_t data)
{
    uint8_t databuf[2];
    databuf[0] = data >> 8;
    databuf[1] = data & 0xFF;
    LCD_DC(1);
    spi2_write_data(databuf, 2);
}

void lcd_write_datan(uint8_t *data, uint16_t length)
{
    LCD_DC(1);
    spi2_write_data(data, length);
}

void lcd_hard_reset(void)
{
    LCD_RST(0);
    vTaskDelay(pdMS_TO_TICKS(100));
    LCD_RST(1);
    vTaskDelay(pdMS_TO_TICKS(100));
}

void lcd_on(void)
{
    LCD_BLK(1);
    vTaskDelay(pdMS_TO_TICKS(10));
}

void lcd_off(void)
{
    LCD_BLK(0);
    vTaskDelay(pdMS_TO_TICKS(10));
}

void lcd_set_window(uint16_t xstar, uint16_t ystar, uint16_t xend, uint16_t yend)
{
    lcd_write_cmd(0x2a);
    lcd_write_data16(xstar);
    lcd_write_data16(xend);
    lcd_write_cmd(0x2b);
    lcd_write_data16(ystar);
    lcd_write_data16(yend);
    lcd_write_cmd(0x2c);
}

void lcd_clear(uint16_t color)
{
    LCD_LOCK();

    lcd_set_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);

    for (int j = 0; j < LCD_CHUNK_SIZE / 2; j++)
    {
        lcd_buf[j * 2]     = color >> 8;
        lcd_buf[j * 2 + 1] = color & 0xFF;
    }

    for (int i = 0; i < (LCD_WIDTH * LCD_HEIGHT * 2) / LCD_CHUNK_SIZE; i++)
    {
        lcd_write_datan(lcd_buf, LCD_CHUNK_SIZE);
    }

    LCD_UNLOCK();
}

void lcd_init(void)
{
    if (lcd_mutex == NULL)
    {
        lcd_mutex = xSemaphoreCreateRecursiveMutex();
        configASSERT(lcd_mutex);
    }

    spi2_init();

    spi_device_interface_config_t spidevice_structure = {0};
    spidevice_structure.clock_source   = SPI_CLK_SRC_DEFAULT;
    spidevice_structure.clock_speed_hz = 40 * 1000 * 1000;   /* 60 MHz es mucho con cables */
    spidevice_structure.mode           = 0;
    spidevice_structure.queue_size     = 7;
    spidevice_structure.spics_io_num   = LCD_PIN_CS;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &spidevice_structure, &spi2_handle));

    /* DC, BLK y RST como salidas */
    gpio_config_t gpio_init_struct = {
        .intr_type    = GPIO_INTR_DISABLE,
        .mode         = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << LCD_PIN_DC) | (1ULL << LCD_PIN_BLK) | (1ULL << LCD_PIN_RST),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&gpio_init_struct));

    LCD_DC(0);
    LCD_BLK(0);
    LCD_RST(1);

    lcd_hard_reset();
    lcd_on();
    vTaskDelay(pdMS_TO_TICKS(100));

    lcd_write_cmd(0x11);
    vTaskDelay(pdMS_TO_TICKS(120));

    lcd_write_cmd(0xB2);
    lcd_write_data(0x0C);
    lcd_write_data(0x0C);
    lcd_write_data(0x00);
    lcd_write_data(0x33);
    lcd_write_data(0x33);

    lcd_write_cmd(0x35);
    lcd_write_data(0x00);

    /* MADCTL: un solo parametro */
    lcd_write_cmd(0x36);
    lcd_write_data(0x70);

    lcd_write_cmd(0x3A);
    lcd_write_data(0x05);

    lcd_write_cmd(0xB7);
    lcd_write_data(0x35);

    lcd_write_cmd(0xBB);
    lcd_write_data(0x2D);

    lcd_write_cmd(0xC0);
    lcd_write_data(0x2C);

    lcd_write_cmd(0xC2);
    lcd_write_data(0x01);

    lcd_write_cmd(0xC3);
    lcd_write_data(0x15);

    lcd_write_cmd(0xC4);
    lcd_write_data(0x20);

    lcd_write_cmd(0xC6);
    lcd_write_data(0x0F);

    lcd_write_cmd(0xD0);
    lcd_write_data(0xA4);
    lcd_write_data(0xA1);

    lcd_write_cmd(0xD6);
    lcd_write_data(0xA1);

    lcd_write_cmd(0xE0);
    lcd_write_data(0x70);
    lcd_write_data(0x05);
    lcd_write_data(0x0A);
    lcd_write_data(0x0B);
    lcd_write_data(0x0A);
    lcd_write_data(0x27);
    lcd_write_data(0x2F);
    lcd_write_data(0x44);
    lcd_write_data(0x47);
    lcd_write_data(0x37);
    lcd_write_data(0x14);
    lcd_write_data(0x14);
    lcd_write_data(0x29);
    lcd_write_data(0x2F);

    lcd_write_cmd(0xE1);
    lcd_write_data(0x70);
    lcd_write_data(0x07);
    lcd_write_data(0x0C);
    lcd_write_data(0x08);
    lcd_write_data(0x08);
    lcd_write_data(0x04);
    lcd_write_data(0x2F);
    lcd_write_data(0x33);
    lcd_write_data(0x46);
    lcd_write_data(0x18);
    lcd_write_data(0x15);
    lcd_write_data(0x15);
    lcd_write_data(0x2B);
    lcd_write_data(0x2D);

    lcd_write_cmd(0x21);   /* inversion on */
    lcd_write_cmd(0x29);   /* display on */
    lcd_write_cmd(0x2C);

    lcd_clear(BLACK);
}

void lcd_set_cursor(uint16_t xpos, uint16_t ypos)
{
    lcd_set_window(xpos, ypos, xpos, ypos);
}

void lcd_draw_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    LCD_LOCK();
    lcd_set_cursor(x, y);
    lcd_write_data16(color);
    LCD_UNLOCK();
}

/* Dibuja un caracter 16x32 en una sola transaccion SPI (1024 bytes) */
void lcd_show_char(uint8_t line, uint8_t column, uint8_t chr, uint16_t fontcolor, uint16_t backgroundcolor)
{
    uint8_t i, j;
    uint16_t idx = 0;
    uint8_t chr_temp;
    uint16_t color;

    if (line < 1 || line > LCD_MAX_LINES || column < 1 || column > LCD_MAX_COLUMNS)
    {
        return;
    }
    if (chr < ' ' || chr > '~')
    {
        chr = '?';
    }

    LCD_LOCK();

    for (i = 0; i < 64; i++)
    {
        chr_temp = ascii_3216[chr - ' '][i];
        for (j = 0; j < 8; j++)
        {
            color = (chr_temp & (0x01 << j)) ? fontcolor : backgroundcolor;
            lcd_buf[idx++] = color >> 8;
            lcd_buf[idx++] = color & 0xFF;
        }
    }

    lcd_set_window((column - 1) * 16, (line - 1) * 32 + 8, column * 16 - 1, line * 32 + 7);
    lcd_write_datan(lcd_buf, 1024);

    LCD_UNLOCK();
}

void lcd_show_string(uint8_t line, uint8_t column, char *string, uint16_t fontcolor, uint16_t backgroundcolor)
{
    LCD_LOCK();
    for (uint8_t i = 0; string[i] != '\0'; i++)
    {
        lcd_show_char(line, column + i, string[i], fontcolor, backgroundcolor);
    }
    LCD_UNLOCK();
}

static uint32_t lcd_pow(uint32_t x, uint32_t y)
{
    uint32_t Result = 1;
    while (y--)
    {
        Result *= x;
    }
    return Result;
}

void lcd_show_num(uint8_t line, uint8_t column, uint32_t number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor)
{
    for (uint8_t i = 0; i < length; i++)
    {
        lcd_show_char(line, column + i, number / lcd_pow(10, length - i - 1) % 10 + '0', fontcolor, backgroundcolor);
    }
}

void lcd_show_hexnum(uint8_t line, uint8_t column, uint32_t number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor)
{
    uint8_t singlenumber;
    for (uint8_t i = 0; i < length; i++)
    {
        singlenumber = number / lcd_pow(16, length - i - 1) % 16;
        if (singlenumber < 10)
        {
            lcd_show_char(line, column + i, singlenumber + '0', fontcolor, backgroundcolor);
        }
        else
        {
            lcd_show_char(line, column + i, singlenumber - 10 + 'A', fontcolor, backgroundcolor);
        }
    }
}

void lcd_show_float(uint8_t line, uint8_t column, float number, uint8_t length, uint16_t fontcolor, uint16_t backgroundcolor)
{
    uint8_t i;
    uint32_t temp;
    uint32_t number1 = number * 100;
    for (i = 0; i < length; i++)
    {
        temp = (number1 / lcd_pow(10, length - i - 1)) % 10;
        if (i == (length - 2))
        {
            lcd_show_char(line, column + length - 2, '.', fontcolor, backgroundcolor);
            i++;
            length += 1;
        }
        lcd_show_num(line, column + i, temp, 1, fontcolor, backgroundcolor);
    }
}

/* Imagen completa 240x240 RGB565, enviada por bloques */
void lcd_show_picture(uint8_t *img)
{
    LCD_LOCK();

    lcd_set_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    for (int j = 0; j < (LCD_WIDTH * LCD_HEIGHT * 2 / LCD_CHUNK_SIZE); j++)
    {
        memcpy(lcd_buf, &img[j * LCD_CHUNK_SIZE], LCD_CHUNK_SIZE);
        lcd_write_datan(lcd_buf, LCD_CHUNK_SIZE);
    }

    LCD_UNLOCK();
}

/* Rellena el buffer con 'n' pixeles del mismo color y lo envia de una vez */
static void lcd_fill_run(int n, uint16_t color)
{
    for (int i = 0; i < n; i++)
    {
        lcd_buf[2 * i]     = color >> 8;
        lcd_buf[2 * i + 1] = color & 0xFF;
    }
    lcd_write_datan(lcd_buf, n * 2);
}

void dibujar_linea_horizontal(int x_inicio, int x_fin, int y, uint16_t color)
{
    if (x_inicio < 0) x_inicio = 0;
    if (x_fin > LCD_WIDTH - 1) x_fin = LCD_WIDTH - 1;
    if (y < 0 || y > LCD_HEIGHT - 1 || x_fin < x_inicio) return;

    LCD_LOCK();
    lcd_set_window(x_inicio, y, x_fin, y);
    lcd_fill_run(x_fin - x_inicio + 1, color);
    LCD_UNLOCK();
}

void dibujar_linea_vertical(int x, int y_inicio, int y_fin, uint16_t color)
{
    if (y_inicio < 0) y_inicio = 0;
    if (y_fin > LCD_HEIGHT - 1) y_fin = LCD_HEIGHT - 1;
    if (x < 0 || x > LCD_WIDTH - 1 || y_fin < y_inicio) return;

    LCD_LOCK();
    lcd_set_window(x, y_inicio, x, y_fin);
    lcd_fill_run(y_fin - y_inicio + 1, color);
    LCD_UNLOCK();
}