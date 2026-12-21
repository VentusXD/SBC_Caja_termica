
#include "bts7960.h"

#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/mcpwm_prelude.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "peltier_ctrl";

/* El temporizador del MCPWM cuenta a 10 MHz (1 tick = 0,1 µs). */
#define MCPWM_RES_HZ  10000000

/* Si una llamada falla, lo anota en el log y devuelve el error. */
#define CHECK(x) do {                                              \
        esp_err_t _e = (x);                                        \
        if (_e != ESP_OK) {                                        \
            ESP_LOGE(TAG, "%s -> %s", #x, esp_err_to_name(_e));    \
            return _e;                                             \
        }                                                          \
    } while (0)

/* ---------------------------------------------------------------------
 * PASO 1: VARIABLES INTERNAS
 * --------------------------------------------------------------------- */
static peltier_config_t   s_cfg;
static SemaphoreHandle_t  s_lock = NULL;   /* evita choques entre tareas */
static bool               s_inited = false;
static uint32_t           s_period_ticks = 0;

/* "Mandos" del MCPWM */
static mcpwm_cmpr_handle_t s_cmp_heat = NULL;
static mcpwm_cmpr_handle_t s_cmp_cool = NULL;
static mcpwm_gen_handle_t  s_gen_heat = NULL;
static mcpwm_gen_handle_t  s_gen_cool = NULL;

/* Estado del control */
static bool    s_enabled = false;   /* ¿control activo (se pulsó SET)?          */
static bool    s_en_on = false;     /* ¿BTS7960 habilitado?                     */
static bool    s_aux_on = false;    /* ¿bombas y ventiladores encendidos?       */
static bool    s_active = false;    /* ¿el Peltier está dando potencia?         */
static int     s_last_dir = 0;      /* última dirección: +1 calor, -1 frío      */
static float   s_target = 22.0f;    /* temperatura objetivo                     */
static float   s_i = 0.0f;          /* parte integral del PI (en %)             */
static float   s_output = 0.0f;     /* potencia realmente aplicada              */
static uint32_t s_invalid = 0;      /* lecturas malas seguidas                  */
static int64_t s_enabled_us = 0;    /* instante en que se activó                */
static int64_t s_disabled_us = 0;   /* instante en que se apagó                 */
static int64_t s_off_us = 0;        /* instante en que se paró (pausa inversión)*/

/* =====================================================================
 * PASO 2: PWM CON MCPWM
 *
 *  Organización (de dentro hacia fuera):
 *    TEMPORIZADOR : cuenta de 0 a (periodo-1) una y otra vez.
 *    OPERADOR     : agrupa dos canales que comparten ese temporizador.
 *    COMPARADOR   : fija el ancho del pulso (cuánta potencia).
 *    GENERADOR    : saca la señal al pin. Sube al empezar el ciclo y baja
 *                   cuando el contador llega al valor del comparador.
 *  Un generador para RPWM (calentar) y otro para LPWM (enfriar).
 * ===================================================================== */
static esp_err_t pwm_init(void)
{
    /* 2.1 Temporizador */
    mcpwm_timer_handle_t timer = NULL;
    mcpwm_timer_config_t timer_cfg = {
        .group_id = 0,
        .clk_src = MCPWM_TIMER_CLK_SRC_DEFAULT,
        .resolution_hz = MCPWM_RES_HZ,
        .count_mode = MCPWM_TIMER_COUNT_MODE_UP,
        .period_ticks = s_period_ticks,
    };
    CHECK(mcpwm_new_timer(&timer_cfg, &timer));

    /* 2.2 Operador conectado al temporizador */
    mcpwm_oper_handle_t oper = NULL;
    mcpwm_operator_config_t oper_cfg = { .group_id = 0 };
    CHECK(mcpwm_new_operator(&oper_cfg, &oper));
    CHECK(mcpwm_operator_connect_timer(oper, timer));

    /* 2.3 Dos comparadores. El valor nuevo se aplica al inicio del
     *     siguiente ciclo, así no hay pulsos cortados. */
    mcpwm_comparator_config_t cmp_cfg = { .flags.update_cmp_on_tez = true };
    CHECK(mcpwm_new_comparator(oper, &cmp_cfg, &s_cmp_heat));
    CHECK(mcpwm_new_comparator(oper, &cmp_cfg, &s_cmp_cool));

    /* 2.4 Dos generadores, uno por pin */
    mcpwm_generator_config_t gen_cfg = { .gen_gpio_num = s_cfg.pin_rpwm };
    CHECK(mcpwm_new_generator(oper, &gen_cfg, &s_gen_heat));
    gen_cfg.gen_gpio_num = s_cfg.pin_lpwm;
    CHECK(mcpwm_new_generator(oper, &gen_cfg, &s_gen_cool));

    /* 2.5 Reglas: al empezar el ciclo -> pin ALTO;
     *             al llegar al comparador -> pin BAJO. */
    CHECK(mcpwm_generator_set_action_on_timer_event(s_gen_heat,
        MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                     MCPWM_TIMER_EVENT_EMPTY,
                                     MCPWM_GEN_ACTION_HIGH)));
    CHECK(mcpwm_generator_set_action_on_compare_event(s_gen_heat,
        MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                       s_cmp_heat,
                                       MCPWM_GEN_ACTION_LOW)));
    CHECK(mcpwm_generator_set_action_on_timer_event(s_gen_cool,
        MCPWM_GEN_TIMER_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                     MCPWM_TIMER_EVENT_EMPTY,
                                     MCPWM_GEN_ACTION_HIGH)));
    CHECK(mcpwm_generator_set_action_on_compare_event(s_gen_cool,
        MCPWM_GEN_COMPARE_EVENT_ACTION(MCPWM_TIMER_DIRECTION_UP,
                                       s_cmp_cool,
                                       MCPWM_GEN_ACTION_LOW)));

    /* 2.6 Empezar con los dos pines forzados a 0 (potencia 0 %) */
    CHECK(mcpwm_generator_set_force_level(s_gen_heat, 0, true));
    CHECK(mcpwm_generator_set_force_level(s_gen_cool, 0, true));

    /* 2.7 Arrancar el temporizador */
    CHECK(mcpwm_timer_enable(timer));
    CHECK(mcpwm_timer_start_stop(timer, MCPWM_TIMER_START_NO_STOP));
    return ESP_OK;
}

/* Ajusta UN canal a pct (0..100 %).
 *   0 %  -> pin forzado a 0 (sin pulsos residuales).
 *   >0 % -> se quita el forzado y se fija el ancho del pulso. */
static void pwm_channel_set(mcpwm_gen_handle_t gen, mcpwm_cmpr_handle_t cmp, float pct)
{
    uint32_t ticks = (uint32_t)(pct * s_period_ticks / 100.0f);
    if (ticks > s_period_ticks - 1) ticks = s_period_ticks - 1;

    if (ticks == 0) {
        mcpwm_generator_set_force_level(gen, 0, true);
    } else {
        mcpwm_comparator_set_compare_value(cmp, ticks);
        mcpwm_generator_set_force_level(gen, -1, true);
    }
}

/* Pone la salida: pct de -100 a +100 (+ = calentar, - = enfriar).
 * Solo UN lado del puente recibe PWM; el otro queda a 0. */
static void drive(float pct)
{
    float a = fabsf(pct);
    if (a > 100.0f) a = 100.0f;
    pwm_channel_set(s_gen_heat, s_cmp_heat, pct > 0 ? a : 0.0f);
    pwm_channel_set(s_gen_cool, s_cmp_cool, pct < 0 ? a : 0.0f);
    s_output = pct;
}

/* =====================================================================
 * PASO 3: PROTECCIÓN AL INVERTIR EL SENTIDO
 *  Pasar de frío a calor de golpe estresa el Peltier. Esta función
 *  para el módulo y espera reverse_delay_s antes de invertir.
 *  (Se llama siempre con el mutex tomado.)
 * ===================================================================== */
static void apply_output(float u_pct)
{
    int want = (u_pct > 0) - (u_pct < 0);       /* +1 calor, -1 frío, 0 parado */
    int64_t now = esp_timer_get_time();

    /* 3.1 ¿Piden el sentido contrario al último usado? */
    if (want != 0 && s_last_dir != 0 && want != s_last_dir) {
        if (s_active) {                         /* primero paramos */
            drive(0);
            s_active = false;
            s_off_us = now;
        }
        if (now - s_off_us < (int64_t)s_cfg.reverse_delay_s * 1000000LL) {
            return;                             /* aún hay que esperar */
        }
    }

    /* 3.2 Si piden "parado", apagamos y apuntamos la hora */
    if (want == 0) {
        if (s_active) {
            s_active = false;
            s_off_us = now;
        }
        drive(0);
        return;
    }

    /* 3.3 Todo bien: aplicamos la potencia pedida */
    drive(u_pct);
    s_active = true;
    s_last_dir = want;
}

/* =====================================================================
 * PASO 4: FUNCIONES PÚBLICAS
 * ===================================================================== */

/* 4.1 Inicialización (una sola vez) */
esp_err_t peltier_init(const peltier_config_t *cfg)
{
    if (s_inited) return ESP_ERR_INVALID_STATE;
    if (cfg == NULL || cfg->pwm_freq_hz == 0) return ESP_ERR_INVALID_ARG;

    s_cfg = *cfg;
    s_period_ticks = MCPWM_RES_HZ / s_cfg.pwm_freq_hz;
    if (s_period_ticks < 20) return ESP_ERR_INVALID_ARG;   /* frecuencia demasiado alta */

    s_lock = xSemaphoreCreateMutex();
    if (s_lock == NULL) return ESP_ERR_NO_MEM;

    /* Pines de enable y aux como salidas, apagados */
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << s_cfg.pin_en) | (1ULL << s_cfg.pin_aux),
        .mode = GPIO_MODE_OUTPUT,
    };
    CHECK(gpio_config(&io));
    gpio_set_level(s_cfg.pin_en, 0);
    gpio_set_level(s_cfg.pin_aux, 0);

    CHECK(pwm_init());

    s_inited = true;
    ESP_LOGI(TAG, "Listo. PWM %u Hz, potencia maxima %.0f %%",
             (unsigned)s_cfg.pwm_freq_hz, s_cfg.max_output_pct);
    return ESP_OK;
}

/* 4.2 SET: activa el control con una temperatura objetivo */
esp_err_t peltier_set_target(float target_c)
{
    if (!s_inited) return ESP_ERR_INVALID_STATE;
    if (isnan(target_c) || target_c < s_cfg.target_min_c || target_c > s_cfg.target_max_c) {
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_target = target_c;

    if (!s_enabled) {                       /* primer SET tras un reset */
        s_enabled = true;
        s_enabled_us = esp_timer_get_time();
        s_i = 0.0f;
        s_invalid = 0;

        /* Bombas y ventiladores primero; el Peltier arrancará tras
         * startup_delay_ms (lo gestiona peltier_update). */
        gpio_set_level(s_cfg.pin_aux, 1);
        s_aux_on = true;
        ESP_LOGI(TAG, "SET: objetivo %.1f C. Bombas ON, Peltier en %u ms",
                 target_c, (unsigned)s_cfg.startup_delay_ms);
    } else {
        ESP_LOGI(TAG, "SET: nuevo objetivo %.1f C", target_c);
    }
    xSemaphoreGive(s_lock);
    return ESP_OK;
}

/* 4.3 RESET: apaga el Peltier al instante */
void peltier_reset(void)
{
    if (!s_inited) return;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_enabled) {
        s_enabled = false;
        s_disabled_us = esp_timer_get_time();   /* para el retardo de bombas */
        ESP_LOGI(TAG, "RESET: Peltier apagado. Bombas siguen %u s",
                 (unsigned)s_cfg.aux_off_delay_s);
    }
    s_i = 0.0f;
    apply_output(0);                            /* PWM a 0 de inmediato     */
    gpio_set_level(s_cfg.pin_en, 0);            /* puente H deshabilitado   */
    s_en_on = false;
    xSemaphoreGive(s_lock);
}

/* 4.4 UPDATE: calcula el error y la potencia. Se llama cada ciclo. */
esp_err_t peltier_update(float actual_c, float dt_s)
{
    if (!s_inited) return ESP_ERR_INVALID_STATE;
    if (dt_s <= 0.0f) dt_s = 1.0f;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    int64_t now = esp_timer_get_time();

    /* 4.4.1 En reposo: salida a 0 y, pasado el retardo, apagar bombas */
    if (!s_enabled) {
        apply_output(0);
        if (s_aux_on &&
            (now - s_disabled_us) >= (int64_t)s_cfg.aux_off_delay_s * 1000000LL) {
            gpio_set_level(s_cfg.pin_aux, 0);
            s_aux_on = false;
            ESP_LOGI(TAG, "Bombas y ventiladores apagados");
        }
        xSemaphoreGive(s_lock);
        return ESP_OK;
    }

    /* 4.4.2 Arranque: esperar a que las bombas muevan agua antes de
     *       habilitar el puente H. */
    if (!s_en_on) {
        if (now - s_enabled_us < (int64_t)s_cfg.startup_delay_ms * 1000LL) {
            xSemaphoreGive(s_lock);
            return ESP_OK;
        }
        gpio_set_level(s_cfg.pin_en, 1);
        s_en_on = true;
    }

    /* 4.4.3 Comprobar que la lectura es creíble. Si hay varias malas
     *       seguidas, se apaga la salida (el control sigue activo y
     *       se reanuda solo cuando vuelva una lectura buena). */
    if (isnan(actual_c) || actual_c < s_cfg.sensor_min_c || actual_c > s_cfg.sensor_max_c) {
        if (s_invalid < 1000) s_invalid++;
        if (s_invalid >= s_cfg.max_invalid_readings) {
            apply_output(0);
            s_i = 0.0f;
            ESP_LOGE(TAG, "Lectura invalida (%u seguidas): salida a 0",
                     (unsigned)s_invalid);
        }
        xSemaphoreGive(s_lock);
        return ESP_ERR_INVALID_RESPONSE;
    }
    s_invalid = 0;

    /* 4.4.4 ERROR = OBJETIVO - ACTUAL
     *       e > 0: hace falta calor.   e < 0: hace falta frío. */
    float e = s_target - actual_c;

    /* 4.4.5 Control PI:
     *       parte proporcional (error de ahora) +
     *       parte integral (corrige el error que se arrastra). */
    float i_new = s_i + s_cfg.ki * e * dt_s;
    float u = s_cfg.kp * e + i_new;

    /* 4.4.6 Anti-windup: si está saturado, la integral solo cambia si
     *       ayuda a salir de la saturación. */
    if (u > 100.0f) {
        u = 100.0f;
        if (e < 0) s_i = i_new;
    } else if (u < -100.0f) {
        u = -100.0f;
        if (e > 0) s_i = i_new;
    } else {
        s_i = i_new;
    }

    /* 4.4.7 Límites de potencia para proteger la fuente y el Peltier */
    if (u >  s_cfg.max_output_pct) u =  s_cfg.max_output_pct;
    if (u < -s_cfg.max_output_pct) u = -s_cfg.max_output_pct;
    if (fabsf(u) < s_cfg.min_output_pct) u = 0.0f;

    /* 4.4.8 Mandar la orden al puente H (con la pausa de inversión) */
    apply_output(u);

    xSemaphoreGive(s_lock);
    return ESP_OK;
}

/* 4.5 Consultas */
bool peltier_is_enabled(void)
{
    return s_enabled;
}

float peltier_get_target(void)
{
    return s_target;
}

float peltier_get_output(void)
{
    return s_output;
}
