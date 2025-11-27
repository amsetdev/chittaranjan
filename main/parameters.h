#ifndef PARAMETERS_H
#define PARAMETERS_H

#include <esp_err.h>
#include <stdbool.h>
#include "esp_log.h"
#include "uart.h"
#include "modbus.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the device parameters system
 * 
 * This function handles the complete parameter loading flow:
 * - Checks if parameters are stored in NVS
 * - Loads them if available and initializes Modbus
 * - Falls back to UART initialization if no stored data
 * 
 * The function performs the following steps:
 * 1. Checks if device parameters are stored in NVS
 * 2. If stored, loads parameters and initializes Modbus
 * 3. If not stored or loading fails, initializes UART for first-time setup
 * 4. Copies loaded parameters to device_parameters array
 * 5. Starts Modbus task if parameters are successfully loaded
 */
void parameters_init(void);
void memory_cleanup_task(void *pvParameters);
#ifdef __cplusplus
}
#endif

#endif // PARAMETERS_H