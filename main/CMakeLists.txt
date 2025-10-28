set(srcs "app_main.c" "uart.c" "parameters.c" "mqtt.c" "modbus.c" "wifi.c" "cJSON.c" "sd_card.c" "json.c" "ds3231.c" "i2cdev.c" "rtc_ds3231.c")
idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "."
                       REQUIRES fatfs sd_card json nvs_flash esp_netif mqtt i2cdev ds3231 nvs_sec_provider
                       PRIV_REQUIRES esp_wifi app_update esp_http_server
                       WHOLE_ARCHIVE
                    )