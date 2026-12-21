#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Start the ThingsBoard MQTT client. */
void tb_mqtt_start(void);

/* Returns true after MQTT_EVENT_CONNECTED. */
bool tb_mqtt_is_connected(void);

/* Publish one JSON telemetry payload to v1/devices/me/telemetry. */
esp_err_t tb_mqtt_publish_json(const char *json_payload);

#ifdef __cplusplus
}
#endif
