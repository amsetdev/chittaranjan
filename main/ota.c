#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "nvs_flash.h"
#include "mqtt.h"
#include "esp_wifi.h"
#include "esp_efuse.h"
#include "esp_crt_bundle.h"

// ota.c — HTTPS OTA triggered by MQTT RPC, no polling
//
// Flow
// ────
// ThingsBoard sends MQTT RPC:
//   method : "OTA_UPDATE"
//   params : { "version": "1.0.16" }
//
// mqtt_event_handler() calls ota_start_https("1.0.16")
//   → URL constructed from GitHub release pattern defined in ota.h
//   → Background task downloads firmware via HTTPS (esp_https_ota)
//   → On success: boot partition updated, device reboots in 3 s
//   → Status published back via telemetry_publish()

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_system.h"
#include "esp_event.h"

#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_efuse.h"


#include "ota.h"
#include "mqtt.h"

static const char *TAG = "OTA";

typedef enum {
    OTA_STATE_IDLE,
    OTA_STATE_IN_PROGRESS,
} ota_state_t;

static volatile ota_state_t s_state = OTA_STATE_IDLE;

typedef struct {
    char url[256];
    char version[32];
} ota_task_data_t;


static void event_handler(void* arg, esp_event_base_t event_base,
                          int32_t event_id, void* event_data)
{
    if (event_base == ESP_HTTPS_OTA_EVENT) {
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(TAG, "OTA abort");
                break;
        }
    }
}


static esp_err_t validate_image_header(esp_app_desc_t *new_app_info)
{
    if (new_app_info == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_app_desc_t running_app_info;
    if (esp_ota_get_partition_description(running, &running_app_info) == ESP_OK) {
        ESP_LOGI(TAG, "Running firmware version: %s", running_app_info.version);
    }

#ifndef CONFIG_EXAMPLE_SKIP_VERSION_CHECK
    // if (memcmp(new_app_info->version, running_app_info.version, sizeof(new_app_info->version)) == 0)
    //  {
    //     ESP_LOGW(TAG, "Current running version is the same as a new. We will not continue the update.");
    //     return ESP_FAIL;
    // }
#endif

#ifdef CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK
    const uint32_t hw_sec_version = esp_efuse_read_secure_version();
    if (new_app_info->secure_version < hw_sec_version) {
        ESP_LOGW(TAG, "New firmware security version is less than eFuse programmed, %"PRIu32" < %"PRIu32, new_app_info->secure_version, hw_sec_version);
        return ESP_FAIL;
    }
#endif

    return ESP_OK;
}

static esp_err_t _http_client_init_cb(esp_http_client_handle_t http_client)
{
    esp_err_t err = ESP_OK;
    return err;
}


static void register_ota_event_handlers(void)
{
    ESP_LOGI(TAG, "Registering OTA event handlers...");
    
    esp_err_t ret = esp_event_handler_register(ESP_HTTPS_OTA_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register OTA event handler: %s", esp_err_to_name(ret));
        return;
    }

#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE)
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;
    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
        if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
                ESP_LOGI(TAG, "App is valid, rollback cancelled successfully");
            } else {
                ESP_LOGE(TAG, "Failed to cancel rollback");
            }
        }
    }
#endif
}

void ota_init(void)
{
    register_ota_event_handlers();
    ESP_LOGI(TAG, "OTA initialised (v%s)", FIRMWARE_VERSION);
}

static void ota_task(void *arg)
{
    ota_task_data_t *data = (ota_task_data_t *)arg;
    perform_ota_update(data->url);
    s_state = OTA_STATE_IDLE;
    free(data);
    vTaskDelete(NULL);
}

void ota_start_https(const char *version)
{
    if (!version || strlen(version) == 0) {
        ESP_LOGE(TAG, "ota_start_https: empty version string");
        return;
    }
    if (s_state == OTA_STATE_IN_PROGRESS) {
        ESP_LOGW(TAG, "OTA already in progress — ignoring duplicate request");
        return;
    }

    ota_task_data_t *data = malloc(sizeof(ota_task_data_t));
    if (!data) {
        ESP_LOGE(TAG, "ota_start_https: malloc failed");
        return;
    }

    snprintf(data->url, sizeof(data->url),"https://github.com/Aishwarya20042002/OTA_test/raw/main/mqtt_ssl.bin");
    strncpy(data->version, version, sizeof(data->version) - 1);
    data->version[sizeof(data->version) - 1] = '\0';

    s_state = OTA_STATE_IN_PROGRESS;
    ESP_LOGI(TAG, "OTA scheduled: %s", data->url);

    if (xTaskCreate(ota_task, "ota_task", 8192, data, 15, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create OTA task");
        free(data);
        s_state = OTA_STATE_IDLE;
    }
}

void perform_ota_update(const char *firmware_url)
{
    if (firmware_url == NULL || strlen(firmware_url) == 0) {
        ESP_LOGE(TAG, "Invalid OTA URL provided!");
        return;
    }
    ESP_LOGI(TAG, "╔══════════════════════════════════════╗");
    ESP_LOGI(TAG, "║ Starting OTA update                  ║ ");
    ESP_LOGI(TAG, "║ URL: %s", firmware_url);
    ESP_LOGI(TAG, "╚══════════════════════════════════════╝");
    register_ota_event_handlers();

    esp_err_t ota_finish_err = ESP_OK;
    
    // Configure HTTP client
    esp_http_client_config_t config = {
        .url = firmware_url,
        .timeout_ms = 50000,
        .keep_alive_enable = true,
        .skip_cert_common_name_check = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };

    // Configure OTA
    esp_https_ota_config_t ota_config = {
        .http_config = &config,
        .http_client_init_cb = _http_client_init_cb,
#ifdef CONFIG_EXAMPLE_ENABLE_PARTIAL_HTTP_DOWNLOAD
        .partial_http_download = true,
        .max_http_request_size = CONFIG_EXAMPLE_HTTP_REQUEST_SIZE,
#endif
    };

    esp_https_ota_handle_t https_ota_handle = NULL;
    esp_err_t err = esp_https_ota_begin(&ota_config, &https_ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ESP HTTPS OTA Begin failed: %s", esp_err_to_name(err));
        return;
    }

    esp_app_desc_t app_desc;
    err = esp_https_ota_get_img_desc(https_ota_handle, &app_desc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_https_ota_get_img_desc failed: %s", esp_err_to_name(err));
        goto ota_end;
    }
    
    // Validate the image header
    err = validate_image_header(&app_desc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Image header verification failed");
        goto ota_end;
    }

    // Perform the OTA update
    ESP_LOGI(TAG, "Downloading and flashing firmware...");
    while (1) {
        err = esp_https_ota_perform(https_ota_handle);
        if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
            break;
        }
        ESP_LOGD(TAG, "Image bytes read: %d", esp_https_ota_get_image_len_read(https_ota_handle));
    }

    // Check if complete data was received
    if (esp_https_ota_is_complete_data_received(https_ota_handle) != true) {
        ESP_LOGE(TAG, "Complete data was not received.");
    } else {
        // Finish the OTA process
        ota_finish_err = esp_https_ota_finish(https_ota_handle);
        if ((err == ESP_OK) && (ota_finish_err == ESP_OK)) {
            ESP_LOGI(TAG, "╔══════════════════════════════════════╗");
            ESP_LOGI(TAG, "║ OTA update successful!               ║");
            ESP_LOGI(TAG, "║ Rebooting in 3 seconds...            ║");
            ESP_LOGI(TAG, "╚══════════════════════════════════════╝");
        
            vTaskDelay(3000 / portTICK_PERIOD_MS);
            esp_restart();
        } else {
            if (ota_finish_err == ESP_ERR_OTA_VALIDATE_FAILED) {
                ESP_LOGE(TAG, "Image validation failed, image is corrupted");
            }
            ESP_LOGE(TAG, "OTA update failed: %s", esp_err_to_name(ota_finish_err));
        }
    }

ota_end:
    if (https_ota_handle) {
        esp_https_ota_abort(https_ota_handle);
    }
    ESP_LOGE(TAG, "OTA update failed");
}


