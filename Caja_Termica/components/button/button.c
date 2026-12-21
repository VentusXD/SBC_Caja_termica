#include "button.h"

#include <stdlib.h>
#include "esp_timer.h"
#include "freertos/task.h"

#define DEBOUNCE_MS 20

typedef enum {
    BTN_IDLE,
    BTN_DEBOUNCE_DOWN,
    BTN_PRESSED,
    BTN_DEBOUNCE_UP,
} btn_state_t;

struct btn_ctx {
    gpio_num_t    gpio;
    btn_id_t      id;
    QueueHandle_t queue;       /* ISR  -> tarea (nivel)     */
    QueueHandle_t out_queue;   /* tarea -> aplicación (id)  */
    TaskHandle_t  task;
    btn_state_t   state;
    int64_t       last_change_ms;
};

static void IRAM_ATTR btn_isr(void *arg) {
    btn_ctx_t *ctx = (btn_ctx_t *)arg;
    int nivel = gpio_get_level(ctx->gpio);
    BaseType_t woken = pdFALSE; // woken flag for ISR context
    xQueueSendFromISR(ctx->queue, &nivel, &woken); // interrupt
    if (woken) portYIELD_FROM_ISR();
}

static void btn_task(void *arg) {
    btn_ctx_t *ctx = (btn_ctx_t *)arg;
    int nivel;

    while (1) {
        int64_t now = esp_timer_get_time() / 1000;

        if (xQueueReceive(ctx->queue, &nivel, pdMS_TO_TICKS(DEBOUNCE_MS))) {
            bool pressed = (nivel == 0);

            switch (ctx->state) {
                case BTN_IDLE:
                    if (pressed) {
                        ctx->state = BTN_DEBOUNCE_DOWN;
                        ctx->last_change_ms = now;
                    }
                    break;

                case BTN_DEBOUNCE_DOWN:
                    if (pressed && (now - ctx->last_change_ms) >= DEBOUNCE_MS) {
                        ctx->state = BTN_PRESSED;
                        xQueueSend(ctx->out_queue, &ctx->id, 0); // Presionado enviar Temp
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
                    xQueueSend(ctx->out_queue, &ctx->id, 0);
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

esp_err_t button_create(gpio_num_t gpio,
                        btn_id_t id,
                        QueueHandle_t out_queue,
                        btn_ctx_t **out) {
    if (!out || !out_queue) return ESP_ERR_INVALID_ARG;

    btn_ctx_t *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) return ESP_ERR_NO_MEM;

    ctx->gpio       = gpio;
    ctx->id         = id;
    ctx->out_queue  = out_queue;
    ctx->state      = BTN_IDLE;

    ctx->queue = xQueueCreate(1, sizeof(int)); 
    if (!ctx->queue) { free(ctx); return ESP_ERR_NO_MEM; }

    gpio_config_t io = {
        .pin_bit_mask = (1ULL << gpio),
        .mode         = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,  // usando pmod pb200-077 pulsado => 1  
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .intr_type    = GPIO_INTR_ANYEDGE, // interrupcion en dos edge GPIO_INTR_ANYEDGE
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) goto fail;

    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) goto fail;

    err = gpio_isr_handler_add(gpio, btn_isr, ctx);
    if (err != ESP_OK) goto fail;

    BaseType_t ok = xTaskCreate(btn_task, "btn_task", 4096, ctx, 10, &ctx->task);
    if (ok != pdPASS) { err = ESP_ERR_NO_MEM; goto fail; }

    *out = ctx;
    return ESP_OK;

fail:
    if (ctx->queue) vQueueDelete(ctx->queue);
    free(ctx);
    return err;
}