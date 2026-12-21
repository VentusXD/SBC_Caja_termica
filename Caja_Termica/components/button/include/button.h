#pragma once

#include "esp_err.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BTN_UP,
    BTN_DOWN,
    BTN_RESET,
    BTN_SET,
} btn_id_t;

/* Handle opaco del botón */
typedef struct btn_ctx btn_ctx_t;

/**
 * Crea un pulsador con antirrebote por software.
 *
 * @param gpio       GPIO del pulsador (activo a nivel bajo, pull-up interno).
 * @param id         Identificador que se enviará a la cola al pulsar.
 * @param out_queue  Cola donde se publicará el btn_id_t al confirmar la pulsación.
 * @param out        Devuelve el handle creado.
 */
esp_err_t button_create(gpio_num_t gpio,
                        btn_id_t id,
                        QueueHandle_t out_queue,
                        btn_ctx_t **out);

#ifdef __cplusplus
}
#endif