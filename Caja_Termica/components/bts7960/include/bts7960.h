/*
 * =====================================================================
 *  peltier_ctrl  -  Componente de control de un Peltier con BTS7960
 * =====================================================================
 *
 *  El componente NO lee ningún sensor ni botón. Quien lo use (main):
 *     - le manda la temperatura objetivo   -> peltier_set_target()
 *     - lo apaga                           -> peltier_reset()
 *     - le pasa la temperatura actual      -> peltier_update()
 *
 *  Dentro de peltier_update() se calcula:
 *        error = objetivo - actual
 *  y un control PI convierte ese error en potencia (-100..+100 %):
 *        positivo -> CALENTAR   (PWM en RPWM)
 *        negativo -> ENFRIAR    (PWM en LPWM)
 *
 *  Las funciones se pueden llamar desde distintas tareas (usa un mutex).
 *  NO las llames desde una interrupción (ISR).
 * =====================================================================
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* Pines */
    int pin_rpwm;                  /* PWM para CALENTAR                          */
    int pin_lpwm;                  /* PWM para ENFRIAR                           */
    int pin_en;                    /* R_EN y L_EN del BTS7960 (unidos)           */
    int pin_aux;                   /* bombas + ventiladores (a través de MOSFET) */

    /* Control PI */
    float kp;                      /* % de potencia por cada °C de error         */
    float ki;                      /* % extra por cada °C·s de error acumulado   */

    /* Límites de potencia (%) */
    float max_output_pct;          /* tope de potencia (protege la fuente)       */
    float min_output_pct;          /* por debajo de esto se apaga                */

    /* Límites de temperatura (°C) */
    float target_min_c;            /* objetivo mínimo aceptado                   */
    float target_max_c;            /* objetivo máximo aceptado                   */
    float sensor_min_c;            /* lectura mínima creíble                     */
    float sensor_max_c;            /* lectura máxima creíble                     */

    /* Tiempos */
    uint32_t pwm_freq_hz;          /* frecuencia del PWM (20000 recomendado)     */
    uint32_t reverse_delay_s;      /* pausa al cambiar entre frío y calor        */
    uint32_t startup_delay_ms;     /* bombas/ventiladores antes que el Peltier   */
    uint32_t aux_off_delay_s;      /* bombas/ventiladores siguen tras apagar     */
    uint32_t max_invalid_readings; /* lecturas malas seguidas antes de parar     */
} peltier_config_t;

/* Valores por defecto para un TEC1-12708 con fuente de 12 V / 8 A. */
#define PELTIER_CONFIG_DEFAULT(RPWM, LPWM, EN, AUX) { \
    .pin_rpwm = (RPWM), .pin_lpwm = (LPWM),           \
    .pin_en = (EN),     .pin_aux = (AUX),             \
    .kp = 10.0f, .ki = 0.02f,                         \
    .max_output_pct = 90.0f, .min_output_pct = 8.0f,  \
    .target_min_c = 5.0f,  .target_max_c = 45.0f,     \
    .sensor_min_c = 0.0f,  .sensor_max_c = 55.0f,     \
    .pwm_freq_hz = 20000,  .reverse_delay_s = 30,     \
    .startup_delay_ms = 3000, .aux_off_delay_s = 30,  \
    .max_invalid_readings = 3 }

/* Prepara pines y MCPWM. Se llama una sola vez al arrancar. El Peltier
 * queda APAGADO hasta que alguien llame a peltier_set_target(). */
esp_err_t peltier_init(const peltier_config_t *cfg);

/* Activa el control con esta temperatura objetivo (°C).
 * Si ya estaba activo, solo cambia el objetivo.
 * Devuelve ESP_ERR_INVALID_ARG si está fuera de rango. */
esp_err_t peltier_set_target(float target_c);

/* Apaga el Peltier al instante y deja el control en reposo.
 * Las bombas y ventiladores siguen aux_off_delay_s segundos más. */
void peltier_reset(void);

/* Se llama cada ciclo con la temperatura ACTUAL medida por el sensor.
 *   actual_c : temperatura medida (pasa NAN si la lectura falló)
 *   dt_s     : segundos desde la llamada anterior
 * Calcula error = objetivo - actual y actualiza la potencia. */
esp_err_t peltier_update(float actual_c, float dt_s);

bool  peltier_is_enabled(void);    /* ¿el control está activo?             */
float peltier_get_target(void);    /* objetivo actual (°C)                 */
float peltier_get_output(void);    /* potencia aplicada (-100..+100 %)     */

#ifdef __cplusplus
}
#endif
