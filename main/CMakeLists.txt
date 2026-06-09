set(PROJECT_NAME "modbus_slave")

idf_component_register(SRCS "slave.c" "wifi.c" "mqtt.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_wifi nvs_flash mdns esp_http_server mqtt  
                    # WHOLE_ARCHIVE
                    )
