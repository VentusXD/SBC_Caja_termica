#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Inicializa el bus 1-Wire y busca UN DS18B20.
 *
 * @param bus_gpio       GPIO del bus 1-Wire.
 * @param enable_pullup  Activar pull-up interno (usa 4.7k externa).
 */
esp_err_t ds18b20_manager_init(gpio_num_t bus_gpio);

/**
 * @brief Dispara conversión, espera 800 ms y lee la temperatura.
 *
 * @param temperature  Salida en °C.
 */
esp_err_t ds18b20_manager_read(float *temperature);

/**
 * @brief Libera el sensor y el bus.
 */
esp_err_t ds18b20_manager_deinit(void);

#ifdef __cplusplus
}
#endif