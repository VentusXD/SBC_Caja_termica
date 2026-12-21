#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "driver/gpio.h"

#include "control_temp.h"
#include "lcd.h"



static const char *TAG = "TEMP";

#define TEMP_MIN       0
#define TEMP_MAX       100
#define TEMP_PASO      1
#define TEMP_INICIAL   20

// Layout de pantalla (fuente 16x32 -> 15 columnas, 7 filas)
#define FILA_SENSORES   2
#define COL_TANQUE      1      // ocupa columnas 1-7
#define COL_AMBIENTE    9      // ocupa columnas 9-15
#define FILA_BOTONES    5
#define FILA_MODO       6
#define FILA_ACCION     7

// Cada mitad de pantalla admite 7 caracteres: "%5.1f C" -> " 25.3 C"
#define TEMP_STR_LEN        16
#define TEMP_PLACEHOLDER    " -- C  "

// Política de fallos de los sensores
#define SENSOR_MAX_FALLOS        3   // lecturas fallidas seguidas antes de mostrar "-- C"
#define SENSOR_REINTENTO_CICLOS  5   // cada cuántos ciclos se reintenta la inicialización
#define SENSOR_PERIODO_MS        1000

typedef enum {
    ESTADO_SELECCION,
    ESTADO_BLOQUEADO,
} modo_t;

static void accion(int temp) {
    ESP_LOGI(TAG, ">>> accion(%d) invocada <<<", temp);
    lcd_show_string(FILA_ACCION, 1, ">> SET OK! <<  ", RED, BLACK);
}

// =========================================================
// ACTUALIZACIÓN DE PANTALLA: BOTONES (T Esperada y Modo)
// =========================================================
void actualizar_pantalla_botones(int temperatura, modo_t modo) {
    char buf[24];
    snprintf(buf, sizeof(buf), "   %3d C      ", temperatura);
    lcd_show_string(FILA_BOTONES, 1, buf, GREEN, BLACK);

    snprintf(buf, sizeof(buf), "MODO: %-9s",
             modo == ESTADO_SELECCION ? "SELECCION" : "BLOQUEADO");
    lcd_show_string(FILA_MODO, 1, buf, GREEN, BLACK);
}

// =========================================================
// ACTUALIZACIÓN DE PANTALLA: TEMPERATURA DE UN SENSOR
// Solo repinta si el texto ha cambiado respecto al anterior.
// =========================================================
void pintar_temp(uint8_t columna, bool valido, float temp, char *ultimo) {
    char buf[TEMP_STR_LEN];

    if (valido) {
        snprintf(buf, sizeof(buf), "%5.1f C", temp);
    } else {
        snprintf(buf, sizeof(buf), TEMP_PLACEHOLDER);
    }

    if (strcmp(buf, ultimo) != 0) {
        lcd_show_string(FILA_SENSORES, columna, buf, GREEN, BLACK);
        snprintf(ultimo, TEMP_STR_LEN, "%s", buf);
    }
}


void ui_init(void) {
    lcd_clear(BLACK);

    // Líneas de la interfaz
    dibujar_linea_horizontal(10, 230, 75, GREEN);
    dibujar_linea_vertical(120, 10, 70, GREEN);

    // Títulos superiores
    lcd_show_string(1, COL_TANQUE, "T_Tank:", GREEN, BLACK);
    lcd_show_string(1, COL_AMBIENTE, "T_Amb:", GREEN, BLACK);

    // Texto inferior
    lcd_show_string(4, 1, "T_ESPERADA:", GREEN, BLACK);

    // Placeholders iniciales (7 caracteres, caben en cada mitad)
    lcd_show_string(FILA_SENSORES, COL_TANQUE, TEMP_PLACEHOLDER, GREEN, BLACK);
    lcd_show_string(FILA_SENSORES, COL_AMBIENTE, TEMP_PLACEHOLDER, GREEN, BLACK);
}