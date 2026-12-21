#include <stdbool.h>
#include <stdio.h>

#include "mqtt_tb.h"
#include "esp_log.h"
#include "mqtt_client.h"

static const char *TAG = "TB_MQTT";

/* Keep the existing ThingsBoard broker and device Access Token from the project. */
#define TB_ACCESS_TOKEN "57ZjijiDDMO1c8V7WzCT"
#define TB_BROKER_URI   "mqtt://mqtt.eu.thingsboard.cloud:1883"
#define TB_TOPIC_TELEMETRY "v1/devices/me/telemetry"

static esp_mqtt_client_handle_t s_client = NULL;
static volatile bool s_connected = false;

static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    (void)handler_args;
    (void)base;

    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    if (event == NULL) {
        return;
    }

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            s_connected = true;
            ESP_LOGI(TAG, "Connected to ThingsBoard MQTT broker");
            break;

        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "Telemetry PUBACK received: msg_id=%d", (int)event->msg_id);
            break;

        case MQTT_EVENT_DISCONNECTED:
            s_connected = false;
            ESP_LOGW(TAG, "Disconnected from ThingsBoard MQTT broker");
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "MQTT error event");
            break;

        default:
            break;
    }
}

void tb_mqtt_start(void)
{
    if (s_client != NULL) {
        return;
    }

    esp_mqtt_client_config_t config = {
        .broker.address.uri = TB_BROKER_URI,
        .credentials.username = TB_ACCESS_TOKEN,
    };

    s_client = esp_mqtt_client_init(&config);
    if (s_client == NULL) {
        ESP_LOGE(TAG, "esp_mqtt_client_init failed");
        return;
    }

    esp_err_t err = esp_mqtt_client_register_event(
        s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "MQTT event registration failed: %s", esp_err_to_name(err));
        esp_mqtt_client_destroy(s_client);
        s_client = NULL;
        return;
    }

    err = esp_mqtt_client_start(s_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_mqtt_client_start failed: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "MQTT client started");
    }
}

bool tb_mqtt_is_connected(void)
{
    return s_connected;
}

esp_err_t tb_mqtt_publish_json(const char *json_payload)
{
    if (json_payload == NULL || s_client == NULL || !s_connected) {
        return ESP_ERR_INVALID_STATE;
    }

    int msg_id = esp_mqtt_client_enqueue(s_client,
                                         TB_TOPIC_TELEMETRY,
                                         json_payload,
                                         0,
                                         1,
                                         0,
                                         false);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Telemetry enqueue failed: %d", msg_id);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Telemetry enqueued: %s (msg_id=%d)", json_payload, msg_id);
    return ESP_OK;
}
