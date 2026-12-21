/*#include <stdio.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "wifi_provisioning.h"
#include "ota_github.h"
#include "esp_app_desc.h"
#include "mqtt_tb.h"
#include "ssd1306.h"*/

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "hdc1080.h"
//#include "ssd1306.h"
#include "esp_log.h"
#include "driver/i2c_master.h"

#define TAG "APP"


i2c_master_bus_handle_t bus_handle; //i2c master bus part
i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_21,
        .scl_io_num = GPIO_NUM_22,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
};
hdc1080_handle_t sensor; // Data handle humydity and temperature

void i2c_init(void);
void init_hdc1080(void);

void app_main(void)
{
    i2c_init();
    init_hdc1080();

    //taskHandle_t hdc1080_task_handle;
    xTaskCreate(read_hdc1080, "read_hdc1080", 2048, NULL, 5, NULL); // Humidity Temperature
}

void i2c_init(void)
{
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));
}

void init_hdc1080(void)
{
    i2c_device_config_t hdc_dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x40,
        .scl_speed_hz = 400000,
    };
    i2c_master_dev_handle_t hdc_dev_handle;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &hdc_dev_cfg, &hdc_dev_handle));

    hdc1080_init_config_t config = {
        .dev_handle = hdc_dev_handle,
        .sensor_cfg = {
            .humidity_resolution   = HDC1080_HRES_14BIT,
            .temperature_resolution = HDC1080_TRES_14BIT,
            .mode_of_acquisition   = HDC1080_MODE_BOTH,
            .heater                = HDC1080_HEATER_OFF,
        },
    };

    ESP_ERROR_CHECK(hdc1080_init(&config, &sensor));
}

void read_hdc1080(void *param){
    float temp, humidity;
    while (1) {
        esp_err_t rt = hdc1080_get_temperature(sensor, &temp);
        esp_err_t rh = hdc1080_get_humidity(sensor, &humidity);

        if (rt == ESP_OK && rh == ESP_OK) {
            ESP_LOGI(TAG, "T=%.2f C  H=%.2f %%RH", temp, humidity);

        } else {
            ESP_LOGW(TAG, "Lectura falló: T=%s H=%s",
                     esp_err_to_name(rt), esp_err_to_name(rh));
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }

}