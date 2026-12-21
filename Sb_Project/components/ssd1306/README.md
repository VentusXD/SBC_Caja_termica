# ssd1306

Driver I2C para displays OLED SSD1306 (128x64) sobre ESP-IDF 5.x,
usando el driver nuevo `i2c_master`.

## Uso basico

```c
#include "ssd1306.h"

i2c_master_bus_handle_t bus;
i2c_master_bus_config_t bus_cfg = {
    .i2c_port = I2C_NUM_0,
    .sda_io_num = GPIO_NUM_21,
    .scl_io_num = GPIO_NUM_22,
    .clk_source = I2C_CLK_SRC_DEFAULT,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
};
i2c_new_master_bus(&bus_cfg, &bus);

i2c_ssd1306_config_t oled_cfg = {
    .i2c_device_address = 0x3C,
    .i2c_scl_speed_hz = 400000,
    .width = 128,
    .height = 64,
    .wise = SSD1306_BOTTOM_TO_TOP,
};

i2c_ssd1306_handle_t oled;
i2c_ssd1306_init(bus, oled_cfg, &oled);

i2c_ssd1306_buffer_text(&oled, 0, 0, "Hola mundo", false);
i2c_ssd1306_buffer_to_ram(&oled);
```

## Requisitos

- ESP-IDF >= 5.0 (usa `driver/i2c_master.h`).

## Notas de diseño

Las funciones `i2c_ssd1306_*` son genericas: reciben el bus I2C y la
configuracion como parametros, por lo que sirven para cualquier
proyecto sin tocar el codigo del componente. Las funciones de
conveniencia `init_ssd1306()`, `ssd1306_print_str()` y
`ssd1306_display()` son un atajo con pines/direccion fijos (GPIO21/22,
0x3C) pensado solo para pruebas rapidas: en un proyecto real, usa
directamente `i2c_ssd1306_init()` con tu propia configuracion en vez
de `init_ssd1306()`.
