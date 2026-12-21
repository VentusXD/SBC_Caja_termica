#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Sentido de giro del motor / ventilador en Pmod HB3.
 */
typedef enum {
    PMODHB3_DIR_0 = 0,
    PMODHB3_DIR_1 = 1
} pmodhb3_dir_t;

/**
 * @brief Configuración del componente Pmod HB3.
 */
typedef struct {
    gpio_num_t en_gpio;          /*!< GPIO conectado a EN (PWM) */
    gpio_num_t dir_gpio;         /*!< GPIO conectado a DIR (sentido) */
    pmodhb3_dir_t initial_dir;   /*!< Sentido inicial */
    uint32_t resolution_hz;      /*!< Resolución del timer MCPWM en Hz (ej. 10000000 = 10 MHz) */
    uint32_t freq_hz;            /*!< Frecuencia PWM en Hz (ej. 25000 = 25 kHz) */
    int group_id;                /*!< Grupo MCPWM (0 o 1 según chip) */
} pmodhb3_config_t;

/**
 * @brief Valores por defecto para ESP32 / ESP-IDF con EN=GPIO18, DIR=GPIO19 y PWM=25 kHz.
 */
#define PMODHB3_DEFAULT_CONFIG() {        \
    .en_gpio       = GPIO_NUM_18,         \
    .dir_gpio      = GPIO_NUM_19,         \
    .initial_dir   = PMODHB3_DIR_0,       \
    .resolution_hz = 10000000,            \
    .freq_hz       = 25000,               \
    .group_id      = 0,                   \
}

/**
 * @brief Manejador opaco de una instancia de Pmod HB3.
 */
typedef struct pmodhb3_dev_t *pmodhb3_handle_t;

/**
 * @brief Inicializa el hardware (GPIO DIR y periférico MCPWM) para el Pmod HB3.
 *
 * @param[in]  config   Puntero a la configuración.
 * @param[out] out_dev  Manejador creado.
 * @return
 *      - ESP_OK si se inicializó correctamente
 *      - ESP_ERR_INVALID_ARG si los punteros o parámetros son inválidos
 *      - Otros códigos esp_err_t en caso de error
 */
esp_err_t pmodhb3_init(const pmodhb3_config_t *config, pmodhb3_handle_t *out_dev);

/**
 * @brief Ajusta la velocidad mediante ciclo de trabajo PWM (0..100 %).
 *
 * @param[in] dev      Manejador del dispositivo.
 * @param[in] percent  Porcentaje de ciclo de trabajo (se satura a [0, 100]).
 * @return ESP_OK si se aplicó correctamente.
 */
esp_err_t pmodhb3_set_speed(pmodhb3_handle_t dev, int percent);

/**
 * @brief Cambia el sentido de giro (pin DIR).
 *
 * @param[in] dev  Manejador del dispositivo.
 * @param[in] dir  Sentido (PMODHB3_DIR_0 o PMODHB3_DIR_1).
 * @return ESP_OK si se aplicó correctamente.
 */
esp_err_t pmodhb3_set_dir(pmodhb3_handle_t dev, pmodhb3_dir_t dir);

/**
 * @brief Detiene la salida PWM (0 % de duty cycle).
 *
 * @param[in] dev  Manejador del dispositivo.
 * @return ESP_OK si se aplicó correctamente.
 */
esp_err_t pmodhb3_stop(pmodhb3_handle_t dev);

/**
 * @brief Libera los recursos MCPWM y deja el pin EN en bajo.
 *
 * @param[in] dev  Manejador del dispositivo.
 * @return ESP_OK si se liberó correctamente.
 */
esp_err_t pmodhb3_deinit(pmodhb3_handle_t dev);

#ifdef __cplusplus
}
#endif