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
#include <inttypes.h>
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
#include "sd_card.h"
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
    wifi_init_sta();
    ESP_ERROR_CHECK(mount_sd_card(mount_point,card));
    ESP_ERROR_CHECK(master_init());
    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    

    nvs_flash_erase();

    // wifi_init_sta();
    // setClock();
    mqtt_app_start();
    vTaskDelay(5000 / portTICK_PERIOD_MS);
    load_rule_schedule_once();
    pumpFreq = load_frequency(FREQ_TYPE_PUMP);
    sensorFreq = load_frequency(FREQ_TYPE_SENSOR);
    printf("Frequency of pump loaded in main: %d\n", pumpFreq);
    printf("Frequency of sensor loaded in main: %d\n", sensorFreq);

    xTaskCreate(&monitoring1, "monitoring1", 4096, NULL, 5, NULL);
    xTaskCreate(&alert_check, "alert_check", 4096, NULL, 5, NULL);
    xTaskCreate(&sch_check, "sch_check", 4096, NULL, 5, &sch_check_handle);
    xTaskCreate(&rule_check, "rule_check", 4096, NULL, 5, &rule_check_handle);
    xTaskCreate(&sensor, "sensor", 4096, NULL, 5, NULL);
}
