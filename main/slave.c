#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "esp_err.h"
#include "mbcontroller.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi.h"
#include "slave.h"
#include "mqtt.h"

#define MB_PORT_NUM     (CONFIG_MB_UART_PORT_NUM)
#define MB_SLAVE_ADDR   (CONFIG_MB_SLAVE_ADDR)
#define MB_DEV_SPEED    (CONFIG_MB_UART_BAUD_RATE)

#define MB_PAR_INFO_GET_TOUT                (10)
#define MB_CHAN_DATA_OFFSET                 (0.2f)
#define MB_READ_MASK                        (MB_EVENT_INPUT_REG_RD \
                                                | MB_EVENT_HOLDING_REG_RD \
                                                | MB_EVENT_DISCRETE_RD \
                                                | MB_EVENT_COILS_RD)
#define MB_WRITE_MASK                       (MB_EVENT_HOLDING_REG_WR \
                                                | MB_EVENT_COILS_WR)
#define MB_READ_WRITE_MASK                  (MB_READ_MASK | MB_WRITE_MASK)

static const char *TAG = "SLAVE_TEST";
static portMUX_TYPE param_lock = portMUX_INITIALIZER_UNLOCKED;

holding_reg_params_t  holding_reg_params  = {0};
input_reg_params_t    input_reg_params    = {0};
coil_reg_params_t     coil_reg_params     = {0};
discrete_reg_params_t discrete_reg_params = {0};

static void setup_reg_data(void)
{
    discrete_reg_params.discrete_input0 = 1;
    discrete_reg_params.discrete_input1 = 0;
    discrete_reg_params.discrete_input2 = 1;
    discrete_reg_params.discrete_input3 = 0;
    discrete_reg_params.discrete_input4 = 1;
    discrete_reg_params.discrete_input5 = 0;
    discrete_reg_params.discrete_input6 = 1;
    discrete_reg_params.discrete_input7 = 0;

    holding_reg_params.holding_data0 = 1.0f;
    holding_reg_params.holding_data1 = 1.1f;
    holding_reg_params.holding_data2 = 1.2f;
    holding_reg_params.holding_data3 = 1.3f;
    holding_reg_params.holding_data4 = 1.4f;
    holding_reg_params.holding_data5 = 1.5f;
    holding_reg_params.holding_data6 = 1.6f;
    holding_reg_params.holding_data7 = 1.7f;

    for (int i = 0; i < 1193; i++) {
        holding_reg_params.holding_data_ext[i] = (float)(i + 8) * 0.1f + 1.0f;
    }

    coil_reg_params.coils_port0 = 0x55;
    coil_reg_params.coils_port1 = 0xAA;

    input_reg_params.input_data0 = 1.12f;
    input_reg_params.input_data1 = 2.34f;
    input_reg_params.input_data2 = 3.56f;
    input_reg_params.input_data3 = 4.78f;
    input_reg_params.input_data4 = 1.12f;
    input_reg_params.input_data5 = 2.34f;
    input_reg_params.input_data6 = 3.56f;
    input_reg_params.input_data7 = 4.78f;
}

// Called by mqtt.c whenever data arrives on subscribed topic /gwtest2
void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len)
{
    char topic_str[64] = {0};
    char data_str[256] = {0};

    snprintf(topic_str, sizeof(topic_str), "%.*s", topic_len, topic);
    snprintf(data_str,  sizeof(data_str),  "%.*s", data_len,  data);

    ESP_LOGI(TAG, "MQTT RX — Topic: %s", topic_str);
    ESP_LOGI(TAG, "MQTT RX — Data:  %s", data_str);

    // ── Act on received commands ──────────────────────────────────────
    // Example: send {"cmd":"reset"} from MQTTX to /gwtest2
    if (strstr(data_str, "reset")) {
        ESP_LOGW(TAG, "Reset command received — restarting...");
        esp_restart();
    }

    // Example: send {"cmd":"status"} to log current holding_data0
    if (strstr(data_str, "status")) {
        ESP_LOGI(TAG, "holding_data0 = %.4f", holding_reg_params.holding_data0);
    }
    // ─────────────────────────────────────────────────────────────────
}

void slave_task(void *pvParameters)
{
    mb_param_info_t reg_info;
    mb_communication_info_t comm_info;
    mb_register_area_descriptor_t reg_area;

    esp_log_level_set(TAG, ESP_LOG_INFO);
    void* mbc_slave_handler = NULL;

    ESP_ERROR_CHECK(mbc_slave_init(MB_PORT_SERIAL_SLAVE, &mbc_slave_handler));

#if CONFIG_MB_COMM_MODE_ASCII
    comm_info.mode = MB_MODE_ASCII;
#elif CONFIG_MB_COMM_MODE_RTU
    comm_info.mode = MB_MODE_RTU;
#endif
    comm_info.slave_addr = MB_SLAVE_ADDR;
    comm_info.port = MB_PORT_NUM;
    comm_info.baudrate = MB_DEV_SPEED;
    comm_info.parity = MB_PARITY_NONE;
    ESP_ERROR_CHECK(mbc_slave_setup((void*)&comm_info));

    reg_area.type = MB_PARAM_HOLDING;
    reg_area.start_offset = 0x0000;
    reg_area.address = (void*)&holding_reg_params;
    reg_area.size = sizeof(holding_reg_params_t) - sizeof(holding_reg_params.test_regs);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type = MB_PARAM_INPUT;
    reg_area.start_offset = 0x0000;
    reg_area.address = (void*)&input_reg_params;
    reg_area.size = sizeof(input_reg_params_t);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type = MB_PARAM_COIL;
    reg_area.start_offset = 0x0000;
    reg_area.address = (void*)&coil_reg_params;
    reg_area.size = sizeof(coil_reg_params);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type = MB_PARAM_DISCRETE;
    reg_area.start_offset = 0x0000;
    reg_area.address = (void*)&discrete_reg_params;
    reg_area.size = sizeof(discrete_reg_params);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    setup_reg_data();

    ESP_ERROR_CHECK(mbc_slave_start());

    ESP_ERROR_CHECK(uart_set_pin(MB_PORT_NUM, CONFIG_MB_UART_TXD,
                            CONFIG_MB_UART_RXD, CONFIG_MB_UART_RTS,
                            UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_set_mode(MB_PORT_NUM, UART_MODE_RS485_HALF_DUPLEX));

    ESP_LOGI(TAG, "Modbus slave stack initialized.");
    ESP_LOGI(TAG, "Start modbus test...");

    while (1) {
        (void)mbc_slave_check_event(MB_READ_WRITE_MASK);
        ESP_ERROR_CHECK_WITHOUT_ABORT(mbc_slave_get_param_info(&reg_info, MB_PAR_INFO_GET_TOUT));
        const char* rw_str = (reg_info.type & MB_READ_MASK) ? "READ" : "WRITE";

        if (reg_info.type & (MB_EVENT_HOLDING_REG_WR | MB_EVENT_HOLDING_REG_RD)) {
            ESP_LOGI(TAG, "HOLDING %s (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            rw_str, reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);

            if (reg_info.address == (uint8_t*)&holding_reg_params.holding_data0) {
                portENTER_CRITICAL(&param_lock);
                holding_reg_params.holding_data0 += MB_CHAN_DATA_OFFSET;
                portEXIT_CRITICAL(&param_lock);
            }
        } else if (reg_info.type & MB_EVENT_INPUT_REG_RD) {
            ESP_LOGI(TAG, "INPUT READ (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp, (unsigned)reg_info.mb_offset,
                            (unsigned)reg_info.type, (uint32_t)reg_info.address,
                            (unsigned)reg_info.size);
        } else if (reg_info.type & MB_EVENT_DISCRETE_RD) {
            ESP_LOGI(TAG, "DISCRETE READ (%" PRIu32 " us): ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp, (unsigned)reg_info.mb_offset,
                            (unsigned)reg_info.type, (uint32_t)reg_info.address,
                            (unsigned)reg_info.size);
        } else if (reg_info.type & (MB_EVENT_COILS_RD | MB_EVENT_COILS_WR)) {
            ESP_LOGI(TAG, "COILS %s (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            rw_str, reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);
        }
    }

    // Never reached
    ESP_ERROR_CHECK(mbc_slave_destroy());
}