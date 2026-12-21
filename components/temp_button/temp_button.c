#include "temp_button.h"
#include "button.h"          /* btn_id_t */

#include <stdlib.h>
#include "freertos/task.h"
#include "esp_log.h"

#include <stdbool.h>

static const char *TAG = "TEMP";

/* Configuración del dominio */
#define TEMP_MIN       0
#define TEMP_MAX       100
#define TEMP_PASO      1
#define TEMP_INICIAL   20

typedef enum {
    ESTADO_SELECCION,
    ESTADO_BLOQUEADO,
} modo_t;

typedef struct {
    QueueHandle_t     btn_queue;
    temp_set_cb_t  action_cb;
    temp_reset_cb_t reset_cb;
    int               temperatura;
    modo_t            modo;
} temp_ctrl_t;

static temp_ctrl_t *ctrl = NULL;

static void app_task(void *arg) {
    *(&ctrl) = (temp_ctrl_t *)arg;
    btn_id_t id;

    while (1) {
        if (xQueueReceive(ctrl->btn_queue, &id, portMAX_DELAY) != pdTRUE) continue;

        switch (id) {
            case BTN_UP:
                if (ctrl->modo != ESTADO_SELECCION) break;
                if (ctrl->temperatura < TEMP_MAX) ctrl->temperatura += TEMP_PASO;
                else ESP_LOGW(TAG, "Máximo alcanzado (%d)", TEMP_MAX);
                break;

            case BTN_DOWN:
                if (ctrl->modo != ESTADO_SELECCION) break;
                if (ctrl->temperatura > TEMP_MIN) ctrl->temperatura -= TEMP_PASO;
                else ESP_LOGW(TAG, "Mínimo alcanzado (%d)", TEMP_MIN);
                break;

            case BTN_SET:
                if (ctrl->modo != ESTADO_SELECCION) break;
                ctrl->modo = ESTADO_BLOQUEADO;
                if (ctrl->action_cb) ctrl->action_cb(ctrl->temperatura); // Callback de Set
                ESP_LOGI(TAG, "SET pulsado → bloqueado");
                break;

            case BTN_RESET:
                ctrl->modo = ESTADO_SELECCION;
                ctrl->temperatura = 20;
                if (ctrl->reset_cb) ctrl->reset_cb(); // Callback de Reset
                ESP_LOGI(TAG, "RESET → selección, temp = 20 °C");
                break;
        }

        ESP_LOGI(TAG, "Modo=%s | Temp=%d °C",
                 ctrl->modo == ESTADO_SELECCION ? "SELECCION" : "BLOQUEADO",
                 ctrl->temperatura);
    }
}

esp_err_t temp_control_start(QueueHandle_t btn_queue, temp_set_cb_t action_cb, temp_reset_cb_t reset_cb) {
    if (!btn_queue) return ESP_ERR_INVALID_ARG;

    temp_ctrl_t *ctrl = calloc(1, sizeof(*ctrl));
    if (!ctrl) return ESP_ERR_NO_MEM;

    ctrl->btn_queue   = btn_queue;
    ctrl->action_cb   = action_cb;
    ctrl->reset_cb    = reset_cb;   
    ctrl->temperatura = TEMP_INICIAL;
    ctrl->modo        = ESTADO_SELECCION;


    BaseType_t ok = xTaskCreate(app_task, "temp_task", 4096, ctrl, 5, NULL);
    if (ok != pdPASS) { free(ctrl); return ESP_ERR_NO_MEM; }

    return ESP_OK;
}

int get_temp(void){
    return ctrl != NULL ? ctrl->temperatura : -1;
}

bool temp_control_is_locked(void){
    return ctrl != NULL && ctrl->modo == ESTADO_BLOQUEADO;
}