#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "hdc1080.h" // idf.py add-dependency "grstat/hdc1080^1.0.2"
#include "esp_log.h"
#include "driver/i2c_master.h"

//#include "onewire_bus.h" // idf.py add-dependency "espressif/onewire_bus"
#include "ds18b20_sub.h" // https://components.espressif.com/components/espressif/ds18b20/versions/0.4.0/readme

#include "pmodhb3.h" // H

#include "temp_button.h" // dependency of button
#include "button.h"
#define GPIO_BTN_UP    GPIO_NUM_5
#define GPIO_BTN_DOWN  GPIO_NUM_18
#define GPIO_BTN_RESET GPIO_NUM_19
#define GPIO_BTN_SET   GPIO_NUM_23


#include "bts7960.h"      // el .h donde está peltier_config_t y PELTIER_CONFIG_DEFAULT
#define PIN_RPWM    25
#define PIN_LPWM    26
#define PIN_BTS_EN  27
#define PIN_AUX     33

static const char *TAG = "HDC1080";
float tempagua = 0.0f;
float tempambient = 0.0f;
float humidity = 0.0f;

static i2c_master_bus_handle_t bus_handle; // i2c master bus part
static i2c_master_bus_config_t bus_cfg = {
    .i2c_port = I2C_NUM_0,
    .sda_io_num = GPIO_NUM_21,
    .scl_io_num = GPIO_NUM_22,
    .clk_source = I2C_CLK_SRC_DEFAULT,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
};
static hdc1080_handle_t sensor; // Data handle humidity and temperature
static pmodhb3_handle_t fan = NULL;

void i2c_init(void);
void init_hdc1080(void);
void read_hdc1080(void *param);

void read_ds18b20(void *param);


void init_pmodhb3(void);
void pmodhb3_task(void *param);


// ---------------------------------------------
//static task_handle_t peltier_handle = NULL; Problemas de tarea (abandonada)

void init_bts7960(void){
    peltier_config_t cfg = PELTIER_CONFIG_DEFAULT(PIN_RPWM, PIN_LPWM, PIN_BTS_EN, PIN_AUX);
    ESP_ERROR_CHECK(peltier_init(&cfg));
    ESP_LOGI("Peltier listo a uso ", "BTS7960 listo");
}

static void buttonSet(int temp) {
    ESP_LOGI(TAG, ">>> accion(%d) invocada <<<", temp);
    esp_err_t err = peltier_set_target(temp);  // posible error por recurso compartido con updatepeltier() mutex
    if(err != ESP_OK){  //
        ESP_LOGE("PELTIER", "Error de inicio set Target prueba de nuevo");
    }/* else {
        xtaskCreate(peltier_handle, "peltier_task", 4096, NULL, 5, &peltier_handle); 
    }*/
}

static void buttonReset(void){
    ESP_LOGI(TAG, ">>> reset invocado <<<");
    peltier_reset();
    
    /*else {
        if ( peltier_handle != NULL){
            vTaskDelete(peltier_handle);
            peltier_handle = NULL;
        }
    }*/
}
// VCC ++ tempact < tempob
// Peltier Vcc + GND - cold
// Cara con letra VCC => M- GND => M+
static void peltier_task(void *param){
    float dt_s = 1.0f; // tiempo entre lecturas 1s para integral
    while(1){
        //ds18b20_manager_read(&tempagua);
        ESP_LOGI("Peltier task", "Actual temp: %0.2f C", tempambient);
        esp_err_t err = peltier_update(tempambient, dt_s);
        if(err != ESP_OK){
            ESP_LOGE("Peltier task", "Error de update");
        }
        vTaskDelay(pdMS_TO_TICKS((int)(dt_s*1000)));
    }
}
// ---------------------------------------------

void app_main(void)
{

    //i2c_init();
    //init_pmodhb3();
    //init_hdc1080();
    ds18b20_manager_init(GPIO_NUM_4);
    init_bts7960();


    ESP_LOGW(TAG, "Reset reason: %d", esp_reset_reason());

    QueueHandle_t q = xQueueCreate(2 ,sizeof(btn_id_t)); // limitado para no tener acumulacion
    configASSERT(q); // check que se crea la cola correctamente

    ESP_ERROR_CHECK(temp_control_start(q, buttonSet,buttonReset)); // 

    static btn_ctx_t *b_up, *b_down, *b_reset, *b_set;
    ESP_ERROR_CHECK(button_create(GPIO_BTN_UP,    BTN_UP,    q, &b_up)); // con semaforo si das rapido hay posibilidad 
    ESP_ERROR_CHECK(button_create(GPIO_BTN_DOWN,  BTN_DOWN,  q, &b_down)); // de acumulacion de pulsos.
    ESP_ERROR_CHECK(button_create(GPIO_BTN_RESET, BTN_RESET, q, &b_reset));
    ESP_ERROR_CHECK(button_create(GPIO_BTN_SET,   BTN_SET,   q, &b_set));

    ESP_LOGI(TAG, "Listo. Modo=SELECCION | Temp=20 °C");

    xTaskCreate(read_ds18b20, "read_ds18b20", 2048, NULL, 5, NULL); // Agua temp
    xTaskCreate(read_hdc1080, "read_hdc1080", 2048, NULL, 5, NULL); // Humidity Temperature
    xTaskCreate(peltier_task, "peltier_task",4096,NULL,5,NULL); // BTS7960 => Peltier control
    //xTaskCreate(pmodhb3_task, "pmodhb3_task", 2048, NULL, 5, NULL); // Fan control
}

void read_ds18b20(void *param){
    while(1){
        ds18b20_manager_read(&tempagua);
        ESP_LOGI("DS18B20 ","TEMP act %0.2f",tempagua);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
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

void read_hdc1080(void *param)
{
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

void init_pmodhb3(void){
    pmodhb3_config_t cfg = PMODHB3_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(pmodhb3_init(&cfg, &fan));
}

/*
void pmodhb3_task(void *param) // EN 18 DIR 19 
{
    while (1) {
        ESP_ERROR_CHECK(pmodhb3_set_speed(fan, 70));
        vTaskDelay(pdMS_TO_TICKS(5000));

        ESP_ERROR_CHECK(pmodhb3_set_speed(fan, 80));
        vTaskDelay(pdMS_TO_TICKS(5000));

        ESP_ERROR_CHECK(pmodhb3_set_speed(fan, 100));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}*/