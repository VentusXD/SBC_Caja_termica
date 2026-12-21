#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

// Callback para SET (temperatura confirmada)
typedef void (*temp_set_cb_t)(int temp);

// Callback para Reset
typedef void (*temp_reset_cb_t)(void);


// INICIALIZAR
esp_err_t temp_control_start(QueueHandle_t btn_queue, temp_set_cb_t action_cb,temp_reset_cb_t reset_cb);

int get_temp(void);
bool temp_control_is_locked(void);

#ifdef __cplusplus
}
#endif