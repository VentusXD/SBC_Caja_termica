#include "ds18b20_sub.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "onewire_bus.h"
#include "onewire_device.h"
#include "ds18b20.h"

static const char *TAG = "DS18B20";

static onewire_bus_handle_t    s_bus    = NULL;
static ds18b20_device_handle_t s_sensor = NULL;

esp_err_t ds18b20_manager_init(gpio_num_t bus_gpio)
{
    if (s_bus || s_sensor) return ESP_ERR_INVALID_STATE;

    /* 1. Bus 1-Wire (RMT) */
    onewire_bus_config_t bus_cfg = {
        .bus_gpio_num = bus_gpio,
        .flags = { .en_pull_up = true },
    };
    onewire_bus_rmt_config_t rmt_cfg = { .max_rx_bytes = 10 };

    esp_err_t err = onewire_new_bus_rmt(&bus_cfg, &rmt_cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "onewire_new_bus_rmt: %s", esp_err_to_name(err));
        return err;
    }

    /* 2. Coger SOLO el primer dispositivo del bus */
    onewire_device_iter_handle_t iter = NULL;
    err = onewire_new_device_iter(s_bus, &iter);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "onewire_new_device_iter: %s", esp_err_to_name(err));
        onewire_bus_del(s_bus); s_bus = NULL;
        return err;
    }

    onewire_device_t next;
    err = onewire_device_iter_get_next(iter, &next);
    if (err == ESP_OK) {
        ds18b20_config_t ds_cfg = { };
        err = ds18b20_new_device_from_enumeration(&next, &ds_cfg, &s_sensor);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "El dispositivo no es un DS18B20: %s",
                     esp_err_to_name(err));
        }
    } else if (err == ESP_ERR_NOT_FOUND) {
        ESP_LOGE(TAG, "No hay ningún DS18B20 en el bus (revisa cableado y pull-up)");
    }

    onewire_del_device_iter(iter);

    if (err != ESP_OK) {
        onewire_bus_del(s_bus); s_bus = NULL;
        return err;
    }

    onewire_device_address_t addr;
    ds18b20_get_device_address(s_sensor, &addr);
    ESP_LOGI(TAG, "DS18B20 en GPIO%d listo, dirección %016llX",
             bus_gpio, (unsigned long long)addr);
    return ESP_OK;
}

esp_err_t ds18b20_manager_read(float *temperature)
{
    if (!s_bus || !s_sensor) return ESP_ERR_INVALID_STATE;
    if (!temperature)        return ESP_ERR_INVALID_ARG;

    esp_err_t err = ds18b20_trigger_temperature_conversion(s_sensor);
    if (err != ESP_OK) return err;

    vTaskDelay(pdMS_TO_TICKS(800));   /* 12-bit típico ~750 ms */

    return ds18b20_get_temperature(s_sensor, temperature);
}

esp_err_t ds18b20_manager_deinit(void)
{
    if (s_sensor) { ds18b20_del_device(s_sensor); s_sensor = NULL; }
    if (s_bus)    { onewire_bus_del(s_bus);        s_bus    = NULL; }
    return ESP_OK;
}