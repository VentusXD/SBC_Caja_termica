#include "pmodhb3.h"
#include <stdlib.h>
#include "esp_check.h"
#include "esp_log.h"
#include "driver/mcpwm_prelude.h"

static const char *TAG = "PMODHB3";

struct pmodhb3_dev_t {
    gpio_num_t en_gpio;
    gpio_num_t dir_gpio;
    uint32_t period_ticks;
    mcpwm_timer_handle_t timer;
    mcpwm_oper_handle_t oper;
    mcpwm_cmpr_handle_t comparator;
    mcpwm_gen_handle_t generator;
};

esp_err_t pmodhb3_init(const pmodhb3_config_t *config, pmodhb3_handle_t *out_dev)
{
    ESP_RETURN_ON_FALSE(config != NULL && out_dev != NULL, ESP_ERR_INVALID_ARG, TAG, "Argumentos nulos");
    ESP_RETURN_ON_FALSE(GPIO_IS_VALID_OUTPUT_GPIO(config->en_gpio), ESP_ERR_INVALID_ARG, TAG, "EN GPIO invalido");
    ESP_RETURN_ON_FALSE(GPIO_IS_VALID_OUTPUT_GPIO(config->dir_gpio), ESP_ERR_INVALID_ARG, TAG, "DIR GPIO invalido");
    ESP_RETURN_ON_FALSE(config->resolution_hz > 0 && config->freq_hz > 0, ESP_ERR_INVALID_ARG, TAG, "Frecuencia o resolucion invalida");

    uint32_t period_ticks = config->resolution_hz / config->freq_hz;
    ESP_RETURN_ON_FALSE(period_ticks > 0, ESP_ERR_INVALID_ARG, TAG, "period_ticks resulta 0 (revisa freq_hz y resolution_hz)");

    struct pmodhb3_dev_t *dev = calloc(1, sizeof(struct pmodhb3_dev_t));
    ESP_RETURN_ON_FALSE(dev != NULL, ESP_ERR_NO_MEM, TAG, "Sin memoria para pmodhb3");

    dev->en_gpio = config->en_gpio;
    dev->dir_gpio = config->dir_gpio;
    dev->period_ticks = period_ticks;

    esp_err_t ret = ESP_OK;

    // 1. Configurar pin DIR
    gpio_config_t dir_io_conf = {
        .pin_bit_mask = (1ULL << config->dir_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_GOTO_ON_ERROR(gpio_config(&dir_io_conf), err_cleanup, TAG, "Error configurando DIR GPIO");
    ESP_GOTO_ON_ERROR(gpio_set_level(config->dir_gpio, (uint32_t)config->initial_dir), err_cleanup, TAG, "Error fijando nivel inicial de DIR");

    // 2. Configurar Timer MCPWM
    mcpwm_timer_config_t timer_cfg = {
        .group_id = config->group_id,
        .clk_src = MCPWM_TIMER_CLK_SRC_DEFAULT,
        .resolution_hz = config->resolution_hz,
        .period_ticks = period_ticks,
        .count_mode = MCPWM_TIMER_COUNT_MODE_UP,
    };
    ESP_GOTO_ON_ERROR(mcpwm_new_timer(&timer_cfg, &dev->timer), err_cleanup, TAG, "Error creando timer MCPWM");

    // 3. Configurar Operador y conectar al timer
    mcpwm_operator_config_t oper_cfg = {
        .group_id = config->group_id,
    };
    ESP_GOTO_ON_ERROR(mcpwm_new_operator(&oper_cfg, &dev->oper), err_cleanup, TAG, "Error creando operador MCPWM");
    ESP_GOTO_ON_ERROR(mcpwm_operator_connect_timer(dev->oper, dev->timer), err_cleanup, TAG, "Error conectando operador a timer");

    // 4. Configurar Comparador (duty inicial = 0)
    mcpwm_comparator_config_t cmp_cfg = {
        .flags.update_cmp_on_tez = true,
    };
    ESP_GOTO_ON_ERROR(mcpwm_new_comparator(dev->oper, &cmp_cfg, &dev->comparator), err_cleanup, TAG, "Error creando comparador MCPWM");
    ESP_GOTO_ON_ERROR(mcpwm_comparator_set_compare_value(dev->comparator, 0), err_cleanup, TAG, "Error inicializando compare");

    // 5. Configurar Generador en EN GPIO
    mcpwm_generator_config_t gen_cfg = {
        .gen_gpio_num = config->en_gpio,
    };
    ESP_GOTO_ON_ERROR(mcpwm_new_generator(dev->oper, &gen_cfg, &dev->generator), err_cleanup, TAG, "Error creando generador MCPWM");

    // 6. Acciones de evento: HIGH al inicio del periodo, LOW al alcanzar compare
    ESP_GOTO_ON_ERROR(
        mcpwm_generator_set_action_on_timer_event(
            dev->generator,
            MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, MCPWM_TIMER_EVENT_EMPTY, MCPWM_GEN_ACTION_HIGH)),
        err_cleanup, TAG, "Error configurando accion de timer");

    ESP_GOTO_ON_ERROR(
        mcpwm_generator_set_action_on_compare_event(
            dev->generator,
            MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP, dev->comparator, MCPWM_GEN_ACTION_LOW)),
        err_cleanup, TAG, "Error configurando accion de comparador");

    // 7. Habilitar y arrancar timer
    ESP_GOTO_ON_ERROR(mcpwm_timer_enable(dev->timer), err_cleanup, TAG, "Error habilitando timer MCPWM");
    ESP_GOTO_ON_ERROR(mcpwm_timer_start_stop(dev->timer, MCPWM_TIMER_START_NO_STOP), err_cleanup, TAG, "Error arrancando timer MCPWM");

    *out_dev = dev;
    ESP_LOGI(TAG, "Inicializado en EN=GPIO%d, DIR=GPIO%d a %" PRIu32 " Hz (periodo=%" PRIu32 " ticks)",
             config->en_gpio, config->dir_gpio, config->freq_hz, period_ticks);
    return ESP_OK;

err_cleanup:
    pmodhb3_deinit(dev);
    return ret;
}

esp_err_t pmodhb3_set_speed(pmodhb3_handle_t dev, int percent)
{
    ESP_RETURN_ON_FALSE(dev != NULL && dev->comparator != NULL, ESP_ERR_INVALID_ARG, TAG, "Manejador invalido");

    if (percent < 0)   percent = 0;
    if (percent > 100) percent = 100;

    uint32_t cmp = (dev->period_ticks * (uint32_t)percent) / 100U;
    ESP_RETURN_ON_ERROR(mcpwm_comparator_set_compare_value(dev->comparator, cmp), TAG, "Error actualizando duty");
    ESP_LOGI(TAG, "Velocidad = %d %% (cmp=%" PRIu32 "/%" PRIu32 ")", percent, cmp, dev->period_ticks);
    return ESP_OK;
}

esp_err_t pmodhb3_set_dir(pmodhb3_handle_t dev, pmodhb3_dir_t dir)
{
    ESP_RETURN_ON_FALSE(dev != NULL, ESP_ERR_INVALID_ARG, TAG, "Manejador invalido");
    ESP_RETURN_ON_FALSE(dir == PMODHB3_DIR_0 || dir == PMODHB3_DIR_1, ESP_ERR_INVALID_ARG, TAG, "Direccion invalida");

    ESP_RETURN_ON_ERROR(gpio_set_level(dev->dir_gpio, (uint32_t)dir), TAG, "Error cambiando DIR");
    ESP_LOGI(TAG, "Sentido DIR = %d", (int)dir);
    return ESP_OK;
}

esp_err_t pmodhb3_stop(pmodhb3_handle_t dev)
{
    return pmodhb3_set_speed(dev, 0);
}

esp_err_t pmodhb3_deinit(pmodhb3_handle_t dev)
{
    if (dev == NULL) {
        return ESP_OK;
    }

    if (dev->timer) {
        mcpwm_timer_start_stop(dev->timer, MCPWM_TIMER_STOP_EMPTY);
        mcpwm_timer_disable(dev->timer);
    }
    if (dev->generator) {
        mcpwm_del_generator(dev->generator);
    }
    if (dev->comparator) {
        mcpwm_del_comparator(dev->comparator);
    }
    if (dev->oper) {
        mcpwm_del_operator(dev->oper);
    }
    if (dev->timer) {
        mcpwm_del_timer(dev->timer);
    }

    gpio_set_level(dev->en_gpio, 0);
    free(dev);
    return ESP_OK;
}