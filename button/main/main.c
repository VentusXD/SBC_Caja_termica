#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "TEMP";

/* ============================================================
 *  CONFIGURACIÓN
 * ============================================================ */
#define TEMP_MIN       0
#define TEMP_MAX       100
#define TEMP_PASO      1
#define TEMP_INICIAL   20

#define GPIO_BTN_UP    GPIO_NUM_5
#define GPIO_BTN_DOWN  GPIO_NUM_18
#define GPIO_BTN_RESET GPIO_NUM_19
#define GPIO_BTN_SET   GPIO_NUM_23      /* pin nuevo */

#define DEBOUNCE_MS    20

/* ============================================================
 *  EVENTOS Y ESTADOS
 * ============================================================ */
typedef enum {
    BTN_UP,
    BTN_DOWN,
    BTN_RESET,
    BTN_SET,
} btn_id_t;

typedef enum {
    ESTADO_SELECCION,   /* UP/DOWN activos */
    ESTADO_BLOQUEADO,   /* SET ya ejecutado, UP/DOWN ignorados */
} modo_t;

/* ============================================================
 *  ESTADO GLOBAL (solo lo escribe app_task)
 * ============================================================ */
static int            g_temperatura = TEMP_INICIAL;
static modo_t         g_modo        = ESTADO_SELECCION;
static QueueHandle_t  g_queue;

/* ============================================================
 *  ACCIÓN que se invoca al pulsar SET
 * ============================================================ */
static void accion(int temp) {
    /* Aquí va lo que quieras hacer con la temperatura confirmada.
       De momento solo un log, para verificar el flujo. */
    ESP_LOGI(TAG, ">>> accion(%d) invocada <<<", temp);
}

/* ============================================================
 *  BOTÓN: instancia + antirrebote (igual que antes)
 * ============================================================ */
typedef enum {
    BTN_IDLE,
    BTN_DEBOUNCE_DOWN,
    BTN_PRESSED,
    BTN_DEBOUNCE_UP,
} btn_state_t;

typedef struct {
    gpio_num_t       gpio;
    btn_id_t         id;
    QueueHandle_t    queue;
    TaskHandle_t     task;
    btn_state_t      state;
    int64_t          last_change_ms;
} btn_ctx_t;

static void IRAM_ATTR btn_isr(void *arg) {
    btn_ctx_t *ctx = (btn_ctx_t *)arg;
    int nivel = gpio_get_level(ctx->gpio);
    BaseType_t woken = pdFALSE;
    xQueueSendFromISR(ctx->queue, &nivel, &woken); // interrupt context, send the GPIO level to the button's queue
    if (woken) portYIELD_FROM_ISR();
}

static void btn_task(void *arg) {
    btn_ctx_t *ctx = (btn_ctx_t *)arg;
    int nivel;

    while (1) {
        int64_t now = esp_timer_get_time() / 1000;

        if (xQueueReceive(ctx->queue, &nivel, pdMS_TO_TICKS(DEBOUNCE_MS))) { 
            bool pressed = (nivel == 0);

            switch ((*ctx).state) {
                case BTN_IDLE:
                    if (pressed) {
                        ctx->state = BTN_DEBOUNCE_DOWN;
                        ctx->last_change_ms = now;
                    }
                    break;

                case BTN_DEBOUNCE_DOWN:
                    if (pressed && (now - ctx->last_change_ms) >= DEBOUNCE_MS) {
                        ctx->state = BTN_PRESSED;
                        xQueueSend(g_queue, &ctx->id, 0);
                    } else if (!pressed) {
                        ctx->state = BTN_IDLE;
                    }
                    break;

                case BTN_PRESSED:
                    if (!pressed) {
                        ctx->state = BTN_DEBOUNCE_UP;
                        ctx->last_change_ms = now;
                    }
                    break;

                case BTN_DEBOUNCE_UP:
                    if (!pressed && (now - ctx->last_change_ms) >= DEBOUNCE_MS) {
                        ctx->state = BTN_IDLE;
                    } else if (pressed) {
                        ctx->state = BTN_PRESSED;
                    }
                    break;
            }
        } else {
            int raw = gpio_get_level(ctx->gpio);
            bool pressed = (raw == 0);

            if (ctx->state == BTN_DEBOUNCE_DOWN &&
                (now - ctx->last_change_ms) >= DEBOUNCE_MS) {
                if (pressed) {
                    ctx->state = BTN_PRESSED;
                    xQueueSend(g_queue, &ctx->id, 0);
                } else {
                    ctx->state = BTN_IDLE;
                }
            } else if (ctx->state == BTN_DEBOUNCE_UP &&
                       (now - ctx->last_change_ms) >= DEBOUNCE_MS) {
                ctx->state = pressed ? BTN_PRESSED : BTN_IDLE;
            }
        }
    }
}

static esp_err_t boton_crear(gpio_num_t gpio, btn_id_t id, btn_ctx_t *out) {
    out->gpio  = gpio;
    out->id    = id;
    out->state = BTN_IDLE;
    out->last_change_ms = 0;

    out->queue = xQueueCreate(10, sizeof(int));
    if (!out->queue) return ESP_ERR_NO_MEM;

    gpio_config_t io = {
        .pin_bit_mask = (1ULL << gpio),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_ANYEDGE,
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) return err;

    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    err = gpio_isr_handler_add(gpio, btn_isr, out);
    if (err != ESP_OK) return err;

    BaseType_t ok = xTaskCreate(btn_task, "btn_task", 4096, out, 10, &out->task);
    if (ok != pdPASS) return ESP_ERR_NO_MEM;

    return ESP_OK;
}

/* ============================================================
 *  APP: única tarea que escribe g_temperatura y g_modo
 * ============================================================ */
static void app_task(void *arg) {
    btn_id_t id;

    while (1) {
        if (xQueueReceive(g_queue, &id, portMAX_DELAY) != pdTRUE) continue;

        switch (id) {

            case BTN_UP:
                if (g_modo != ESTADO_SELECCION) break;      /* bloqueado → ignorar */
                if (g_temperatura < TEMP_MAX) {
                    g_temperatura += TEMP_PASO;
                } else {
                    ESP_LOGW(TAG, "Máximo alcanzado (%d)", TEMP_MAX);
                }
                break;

            case BTN_DOWN:
                if (g_modo != ESTADO_SELECCION) break;      /* bloqueado → ignorar */
                if (g_temperatura > TEMP_MIN) {
                    g_temperatura -= TEMP_PASO;
                } else {
                    ESP_LOGW(TAG, "Mínimo alcanzado (%d)", TEMP_MIN);
                }
                break;

            case BTN_SET:
                if (g_modo != ESTADO_SELECCION) break;      /* ya bloqueado → ignorar */
                g_modo = ESTADO_BLOQUEADO;
                accion(g_temperatura);                      /* ← acción externa */
                ESP_LOGI(TAG, "SET pulsado → bloqueado");
                break;

            case BTN_RESET:
                g_modo = ESTADO_SELECCION;                  /* desbloquea */
                g_temperatura = 0;                          /* y vuelve a 0 */
                ESP_LOGI(TAG, "RESET → selección, temp = 0");
                break;
        }

        ESP_LOGI(TAG, "Modo=%s | Temp=%d °C",
                 g_modo == ESTADO_SELECCION ? "SELECCION" : "BLOQUEADO",
                 g_temperatura);
    }
}

/* ============================================================
 *  MAIN
 * ============================================================ */
void app_main(void) {
    ESP_LOGW(TAG, "Reset reason: %d", esp_reset_reason());

    g_queue = xQueueCreate(16, sizeof(btn_id_t));
    configASSERT(g_queue);

    xTaskCreate(app_task, "app_task", 4096, NULL, 5, NULL);

    static btn_ctx_t b_up, b_down, b_reset, b_set;
    ESP_ERROR_CHECK(boton_crear(GPIO_BTN_UP,    BTN_UP,    &b_up));
    ESP_ERROR_CHECK(boton_crear(GPIO_BTN_DOWN,  BTN_DOWN,  &b_down));
    ESP_ERROR_CHECK(boton_crear(GPIO_BTN_RESET, BTN_RESET, &b_reset));
    ESP_ERROR_CHECK(boton_crear(GPIO_BTN_SET,   BTN_SET,   &b_set));

    ESP_LOGI(TAG, "Listo. Modo=SELECCION | Temp=%d °C", g_temperatura);

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}