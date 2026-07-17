set(PROJECT_NAME "modbus_slave")

idf_component_register(
    SRCS
        "slave.c"
        "wifi.c"
        "mqtt.c"
        "app_main.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        nvs_sec_provider
        nvs_flash
        json
    PRIV_REQUIRES
        esp_wifi
        mdns
        esp_http_server
        mqtt
        esp_partition
        espressif__esp-modbus
        driver
)