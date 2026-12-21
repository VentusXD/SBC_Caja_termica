#ifndef CONTROL_TEMP_H
#define CONTROL_TEMP_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"


void pintar_temp(uint8_t columna, bool valido, float temp, char *ultimo);
void actualizar_pantalla_botones(int temperatura, modo_t modo);
void ui_init(void);


#endif // CONTROL_TEMP_H