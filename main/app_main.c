#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "esp_system.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "protocol_examples_common.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_ota_ops.h"
#include <sys/param.h>
#include <i2cdev.h>
#include <ds3231.h>

#include "mqtt.h"
#include "json.h"
#include "wifi.h"
#include "modbus.h"
#include "rtc_ds3231.h" 

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "[APP] Startup..");
    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    ESP_LOGI(TAG, "[APP] IDF version: %s", esp_get_idf_version());

    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("esp-tls", ESP_LOG_VERBOSE);
    esp_log_level_set("mqtt_client", ESP_LOG_VERBOSE);
    esp_log_level_set("mqtt_example", ESP_LOG_VERBOSE);
    esp_log_level_set("transport_base", ESP_LOG_VERBOSE);
    esp_log_level_set("transport", ESP_LOG_VERBOSE);
    esp_log_level_set("outbox", ESP_LOG_VERBOSE);

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    	ESP_ERROR_CHECK(nvs_flash_erase());
    	ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    wifi_init_sta();
    // setClock();
    mqtt_app_start();
    vTaskDelay(5000 / portTICK_PERIOD_MS);
    xTaskCreate(&monitoring1, "monitoring1", 4096, NULL, 5, NULL);
    xTaskCreate(&ext_monitoring1, "ext_monitoring1", 4096, NULL, 5, NULL);
    xTaskCreate(&sensor, "sensor1", 4096, NULL, 5, NULL);
    xTaskCreate(&alert_check, "alert_check", 4096, NULL, 5, NULL);
    xTaskCreate(&sch_check, "sch_check", 4096, NULL, 5, NULL);
    xTaskCreate(&rule_check, "rule_check", 4096, NULL, 5, NULL);
    // xTaskCreate(&control, "control_ack", 4096, NULL, 5, NULL);

    //ESP_ERROR_CHECK(master_init());
    
    // float test1 = master_read_input_register(0);
    // ESP_LOGI(TAG, "Test inp reg value read = %f", test1);
    // float test = master_read_holding_register(1);
    // ESP_LOGI(TAG, "Test hold reg value read = %f", test);
    // bool st = master_read_coil(3);
    // ESP_LOGI(TAG, "Test coil value read = %d", st);
    // master_write_holding_register(1, 400);
    // master_write_coil(3, 0); 
    // printf("time before get_time_from_ds3231 %s\n", time_str);
    // get_time_from_ds3231();

    // char *time = get_time_str();
    // printf("time after get_time_str %s\n", time);
    // free(time);
    // printf("time after get_time_from_ds3231 %s\n", time_str);
}
