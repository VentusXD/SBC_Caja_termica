#pragma once

#include <stddef.h>
#include "esp_err.h"
#include "driver/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*uart_bridge_rx_callback_t)(const char *line, void *context);

typedef struct {
    uart_port_t uart_num;
    int tx_gpio_num;
    int rx_gpio_num;
    int baud_rate;
} uart_bridge_config_t;

/**
 * Initialize a line-oriented UART link. Each outgoing line is terminated with '\n'.
 * RX callback receives one complete, NUL-terminated JSON line without CR/LF.
 */
esp_err_t uart_bridge_init(const uart_bridge_config_t *config,
                       uart_bridge_rx_callback_t callback,
                       void *context);

/** Send one UTF-8/JSON line. A newline is appended automatically. */
esp_err_t uart_bridge_send_line(const char *line);

#ifdef __cplusplus
}
#endif
