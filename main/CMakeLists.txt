set(srcs "app_main.c" "mqtt.c" "modbus.c" "wifi.c" "json.c" "cJSON.c" "params.c" "sd_card.c" "ds3231.c" "i2cdev.c" "rtc_ds3231.c")
idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "."
                       REQUIRES fatfs sd_card json nvs_flash esp_netif mqtt i2cdev ds3231 
                       PRIV_REQUIRES esp_wifi app_update esp_http_server
                       WHOLE_ARCHIVE
                    )