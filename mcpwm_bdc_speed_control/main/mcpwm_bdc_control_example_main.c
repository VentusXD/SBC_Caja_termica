#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/mcpwm_prelude.h"
#include "driver/gpio.h"

static const char *TAG = "FAN";

// --- Pines del Pmod HB3 ---
#define FAN_EN_GPIO     18     // EN → PWM (control de velocidad)
#define FAN_DIR_GPIO    19     // DIR → nivel fijo (sentido de giro)

// --- MCPWM ---
#define MCPWM_RESOLUTION_HZ  10000000  // 10 MHz → 1 tick = 0.1 µs
#define MCPWM_FREQ_HZ        25000     // 25 kHz (dentro del rango audible, ideal para motores)
#define MCPWM_PERIOD_TICKS   (MCPWM_RESOLUTION_HZ / MCPWM_FREQ_HZ)  // 400 ticks

static mcpwm_timer_handle_t     s_timer;
static mcpwm_cmpr_handle_t      s_comparator;
static mcpwm_gen_handle_t s_generator; 

static void fan_init(void)
{
    // 1. DIR fijo. 0 = un sentido, 1 = el otro (según cableado M+/M-).
    gpio_set_direction(FAN_DIR_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(FAN_DIR_GPIO, 0);

    // 2. Timer MCPWM
    mcpwm_timer_config_t timer_cfg = {
        .group_id      = 0,
        .clk_src       = MCPWM_TIMER_CLK_SRC_DEFAULT,
        .resolution_hz = MCPWM_RESOLUTION_HZ,
        .period_ticks  = MCPWM_PERIOD_TICKS,
        .count_mode    = MCPWM_TIMER_COUNT_MODE_UP,
    };
    ESP_ERROR_CHECK(mcpwm_new_timer(&timer_cfg, &s_timer));

    // 3. Operador + conexión al timer
    mcpwm_oper_handle_t oper;
    mcpwm_operator_config_t oper_cfg = { .group_id = 0 };
    ESP_ERROR_CHECK(mcpwm_new_operator(&oper_cfg, &oper));
    ESP_ERROR_CHECK(mcpwm_operator_connect_timer(oper, s_timer));

    // 4. Comparador (define el duty)
    mcpwm_comparator_config_t cmp_cfg = { .flags.update_cmp_on_tez = true };
    ESP_ERROR_CHECK(mcpwm_new_comparator(oper, &cmp_cfg, &s_comparator));

    // 5. Generador sobre GPIO18 (EN)
    mcpwm_generator_config_t gen_cfg = { .gen_gpio_num = FAN_EN_GPIO };
    ESP_ERROR_CHECK(mcpwm_new_generator(oper, &gen_cfg, &s_generator));

    // 6. Acciones: pin alto al inicio del periodo, bajo al alcanzar el compare
    ESP_ERROR_CHECK(mcpwm_generator_set_action_on_timer_event(s_generator,
        MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                     MCPWM_TIMER_EVENT_EMPTY,
                                     MCPWM_GEN_ACTION_HIGH)));
    ESP_ERROR_CHECK(mcpwm_generator_set_action_on_compare_event(s_generator,
        MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                       s_comparator,
                                       MCPWM_GEN_ACTION_LOW)));

    // 7. Habilitar y arrancar
    ESP_ERROR_CHECK(mcpwm_timer_enable(s_timer));
    ESP_ERROR_CHECK(mcpwm_timer_start_stop(s_timer, MCPWM_TIMER_START_NO_STOP));

    ESP_LOGI(TAG, "PWM listo en GPIO%d a %d Hz", FAN_EN_GPIO, MCPWM_FREQ_HZ);
}

// percent: 0..100 → duty cycle
static void fan_set_speed(int percent)
{
    if (percent < 0)   percent = 0;
    if (percent > 100) percent = 100;
    uint32_t cmp = (MCPWM_PERIOD_TICKS * percent) / 100;
    ESP_ERROR_CHECK(mcpwm_comparator_set_compare_value(s_comparator, cmp));
    ESP_LOGI(TAG, "Velocidad = %d %%", percent);
}

void app_main(void)
{
    fan_init();

    // Rampa de prueba: 0% → 100% → 0%, en pasos de 10% cada 500 ms
    while (1) {

        fan_set_speed(50);
        ESP_LOGI(TAG, "Velocidad = %d %%", 50);
        vTaskDelay(pdMS_TO_TICKS(5000)); // 5s
        
        fan_set_speed(70);
        ESP_LOGI(TAG, "Velocidad = %d %%", 70);
        vTaskDelay(pdMS_TO_TICKS(5000)); // 5s
        
        fan_set_speed(100);
        ESP_LOGI(TAG, "Velocidad = %d %%", 100);
        vTaskDelay(pdMS_TO_TICKS(5000)); // 5s

    }
}