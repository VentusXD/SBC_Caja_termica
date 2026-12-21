#include "uart_bridge.h"

#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#define UART_RX_BUFFER_SIZE 2048
#define UART_TX_BUFFER_SIZE 1024
#define UART_LINE_MAX       512
#define UART_RX_TASK_STACK  8192
#define UART_RX_TASK_PRIO   8

static const char *TAG = "UART_BRIDGE";
static bool s_initialized = false;
static uart_port_t s_uart_num = UART_NUM_1;
static uart_bridge_rx_callback_t s_rx_callback = NULL;
static void *s_rx_context = NULL;
static SemaphoreHandle_t s_tx_mutex = NULL;

static void uart_bridge_rx_task(void *arg)
{
    (void)arg;
    uint8_t rx_chunk[128];
    char line[UART_LINE_MAX];
    size_t used = 0;

    for (;;) {
        int received = uart_read_bytes(s_uart_num, rx_chunk, sizeof(rx_chunk),
                                       pdMS_TO_TICKS(100));
        if (received <= 0) {
            continue;
        }

        for (int i = 0; i < received; ++i) {
            char ch = (char)rx_chunk[i];

            if (ch == '\r') {
                continue;
            }

            if (ch == '\n') {
                if (used > 0) {
                    line[used] = '\0';
                    if (s_rx_callback != NULL) {
                        s_rx_callback(line, s_rx_context);
                    }
                    used = 0;
                }
                continue;
            }

            if (used < sizeof(line) - 1) {
                line[used++] = ch;
            } else {
                ESP_LOGW(TAG, "RX line too long; discarding until next newline");
                used = 0;
            }
        }
    }
}

esp_err_t uart_bridge_init(const uart_bridge_config_t *config,
                       uart_bridge_rx_callback_t callback,
                       void *context)
{
    if (config == NULL || callback == NULL || config->baud_rate <= 0 ||
        config->tx_gpio_num < 0 || config->rx_gpio_num < 0 ||
        config->tx_gpio_num == config->rx_gpio_num) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    uart_config_t uart_config = {
        .baud_rate = config->baud_rate,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_param_config(config->uart_num, &uart_config);
    if (err != ESP_OK) return err;

    err = uart_set_pin(config->uart_num,
                       config->tx_gpio_num,
                       config->rx_gpio_num,
                       UART_PIN_NO_CHANGE,
                       UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;

    err = uart_driver_install(config->uart_num,
                               UART_RX_BUFFER_SIZE,
                               UART_TX_BUFFER_SIZE,
                               0, NULL, 0);
    if (err != ESP_OK) return err;

    s_uart_num = config->uart_num;
    s_rx_callback = callback;
    s_rx_context = context;
    s_tx_mutex = xSemaphoreCreateMutex();
    if (s_tx_mutex == NULL) {
        uart_driver_delete(config->uart_num);
        return ESP_ERR_NO_MEM;
    }

    BaseType_t task_ok = xTaskCreate(uart_bridge_rx_task,
                                     "uart_bridge_rx",
                                     UART_RX_TASK_STACK,
                                     NULL,
                                     UART_RX_TASK_PRIO,
                                     NULL);
    if (task_ok != pdPASS) {
        vSemaphoreDelete(s_tx_mutex);
        s_tx_mutex = NULL;
        uart_driver_delete(config->uart_num);
        return ESP_ERR_NO_MEM;
    }

    s_initialized = true;
    ESP_LOGI(TAG, "UART ready: port=%d TX=GPIO%d RX=GPIO%d baud=%d",
             (int)config->uart_num, config->tx_gpio_num,
             config->rx_gpio_num, config->baud_rate);
    return ESP_OK;
}

esp_err_t uart_bridge_send_line(const char *line)
{
    if (!s_initialized || line == NULL) return ESP_ERR_INVALID_STATE;

    size_t length = strlen(line);
    if (length == 0 || length >= UART_LINE_MAX) return ESP_ERR_INVALID_SIZE;

    if (xSemaphoreTake(s_tx_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    int written = uart_write_bytes(s_uart_num, line, length);
    if (written == (int)length) {
        const uint8_t newline = '\n';
        written = uart_write_bytes(s_uart_num, &newline, 1);
    } else {
        written = -1;
    }

    xSemaphoreGive(s_tx_mutex);
    return (written == 1) ? ESP_OK : ESP_FAIL;
}
