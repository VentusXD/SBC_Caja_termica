#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "cJSON.h"

#include "wifi_provisioning.h"
#include "mqtt_tb.h"
#include "uart_bridge.h"

/* ESP32-S3 UART1 pins. UART0 console remains on the board's USB/UART pins. */
#define GW_UART_PORT       UART_NUM_1
#define GW_UART_TX_GPIO    17
#define GW_UART_RX_GPIO    18
#define GW_UART_BAUD       115200

#define TELEMETRY_JSON_MAX 384
#define TELEMETRY_QUEUE_LEN 1
#define DEFAULT_PUBLISH_PERIOD_SEC 2

static const char *TAG = "GW_MAIN";

typedef struct {
    char json[TELEMETRY_JSON_MAX];
    uint32_t sequence;
} telemetry_frame_t;

static QueueHandle_t s_telemetry_queue = NULL;
static const uint16_t s_publish_period_sec = DEFAULT_PUBLISH_PERIOD_SEC;

static void gateway_uart_rx_callback(const char *line, void *context)
{
    (void)context;
    ESP_LOGI("UART_GW", "RX: %s", line);

    cJSON *root = cJSON_Parse(line);
    if (root == NULL) {
        ESP_LOGW("UART_GW", "Invalid JSON line from controller");
        return;
    }

    const cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "type");
    if (cJSON_IsString(type) && strcmp(type->valuestring, "telemetry") == 0) {
        const cJSON *seq = cJSON_GetObjectItemCaseSensitive(root, "seq");
        const cJSON *water = cJSON_GetObjectItemCaseSensitive(root, "water_temperature");
        const cJSON *space = cJSON_GetObjectItemCaseSensitive(root, "space_temperature");
        const cJSON *humidity = cJSON_GetObjectItemCaseSensitive(root, "humidity");
        const cJSON *setpoint = cJSON_GetObjectItemCaseSensitive(root, "set_temperature");
        telemetry_frame_t frame = {0};

        if (!cJSON_IsNumber(water) || !cJSON_IsNumber(space) ||
            !cJSON_IsNumber(humidity) || !cJSON_IsNumber(setpoint)) {
            ESP_LOGW("UART_GW", "Telemetry frame missing one or more numeric fields");
        } else {
            int written = snprintf(frame.json, sizeof(frame.json),
                "{\"water_temperature\":%.2f,\"space_temperature\":%.2f,\"humidity\":%.2f,\"set_temperature\":%.0f}",
                cJSON_GetNumberValue(water), cJSON_GetNumberValue(space),
                cJSON_GetNumberValue(humidity), cJSON_GetNumberValue(setpoint));

            if (written > 0 && (size_t)written < sizeof(frame.json)) {
                frame.sequence = cJSON_IsNumber(seq) ?
                                 (uint32_t)cJSON_GetNumberValue(seq) : 0;
                if (s_telemetry_queue != NULL) {
                    xQueueOverwrite(s_telemetry_queue, &frame);
                    ESP_LOGI("UART_GW", "Telemetry parsed: seq=%lu",
                             (unsigned long)frame.sequence);
                }
            } else {
                ESP_LOGW("UART_GW", "Could not format telemetry frame");
            }
        }
    }

    cJSON_Delete(root);
}

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting ESP32-S3 ThingsBoard gateway");
    init_nvs();

    s_telemetry_queue = xQueueCreate(TELEMETRY_QUEUE_LEN, sizeof(telemetry_frame_t));
    configASSERT(s_telemetry_queue != NULL);

    const uart_bridge_config_t uart_cfg = {
        .uart_num = GW_UART_PORT,
        .tx_gpio_num = GW_UART_TX_GPIO,
        .rx_gpio_num = GW_UART_RX_GPIO,
        .baud_rate = GW_UART_BAUD,
    };
    ESP_ERROR_CHECK(uart_bridge_init(&uart_cfg, gateway_uart_rx_callback, NULL));

    ESP_LOGI(TAG, "Waiting for telemetry from controller ESP32 on UART1");

    wifi_provisioning_init();
    httpd_handle_t server = wifi_provisioning_start_webserver();
    if (server == NULL) {
        ESP_LOGE(TAG, "Wi-Fi provisioning web server failed to start");
    }

    bool mqtt_started = false;
    bool have_latest_telemetry = false;
    telemetry_frame_t latest = {0};
    TickType_t last_published = 0;

    for (;;) {
        telemetry_frame_t incoming;
        if (xQueueReceive(s_telemetry_queue, &incoming, pdMS_TO_TICKS(100)) == pdTRUE) {
            latest = incoming;
            have_latest_telemetry = true;
        }

        wifi_prov_info_t wifi_info = {0};
        wifi_provisioning_get_status(&wifi_info);
        if (wifi_info.status == WIFI_PROV_STATUS_CONNECTED && !mqtt_started) {
            ESP_LOGI(TAG, "Wi-Fi connected (%s); starting ThingsBoard MQTT", wifi_info.ip_str);
            tb_mqtt_start();
            mqtt_started = true;
        }

        if (tb_mqtt_is_connected() && have_latest_telemetry) {
            TickType_t now = xTaskGetTickCount();
            TickType_t period = pdMS_TO_TICKS((uint32_t)s_publish_period_sec * 1000U);
            if (last_published == 0 || (now - last_published) >= period) {
                esp_err_t err = tb_mqtt_publish_json(latest.json);
                if (err == ESP_OK) {
                    ESP_LOGI(TAG, "Forwarded controller telemetry seq=%lu",
                             (unsigned long)latest.sequence);
                    last_published = now;
                    have_latest_telemetry = false;
                }
            }
        }
    }
}
