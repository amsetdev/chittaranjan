#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "sd_test_io.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "protocol_examples_common.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include <sys/param.h>
#include <dirent.h>
#include <sys/dirent.h>
#include "json.h"
#include "mqtt.h"
#include "sd_card.h"
#include <i2cdev.h>
#include <ds3231.h>
#include "rtc_ds3231.h"
#include <errno.h>

#ifdef CONFIG_HEAP_TRACING
#include "esp_heap_trace.h"
#endif

#if SOC_SDMMC_IO_POWER_EXTERNAL
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#endif

#define EXAMPLE_MAX_CHAR_SIZE 256

static const char *TAG = "SD_CARD";

#define MOUNT_POINT "/sdcard"

// SD Card global variables
sdmmc_card_t *card = NULL;
const char mount_point[] = MOUNT_POINT;
sdmmc_host_t host = SDSPI_HOST_DEFAULT();
bool sd_card_mounted = false;

// Pin assignments
#define PIN_NUM_MISO 19
#define PIN_NUM_MOSI 23
#define PIN_NUM_CLK 18
#define PIN_NUM_CS 5

static char buffer[4096]; // Reusable buffer

// Function declarations
esp_err_t initialize_sd_card(void);
esp_err_t safe_mount_sd_card(void);
void retry_sd_card_mount(void *pvParameters);

void process_file(const char *file_path) {
    if (!file_path || !sd_card_mounted) {
        ESP_LOGE(TAG, "Invalid file path or SD card not mounted");
        return;
    }

    FILE *file = fopen(file_path, "r");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open file: %s (errno: %d)", file_path, errno);
        return;
    }

    // Determine file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    if (file_size <= 0) {
        ESP_LOGE(TAG, "Invalid file size: %ld for file: %s", file_size, file_path);
        fclose(file);
        return;
    }

    // Check if file fits in the static buffer
    if (file_size >= (long)sizeof(buffer)) {
        ESP_LOGE(TAG, "File %s too large (%ld bytes) for buffer (%d bytes)", 
                 file_path, file_size, sizeof(buffer));
        fclose(file);
        return;
    }

    ESP_LOGI(TAG, "Processing file: %s, Size: %ld bytes", file_path, file_size);

    // Read file into the static buffer
    size_t bytes_read = fread(buffer, 1, file_size, file);
    if (bytes_read != (size_t)file_size) {
        ESP_LOGE(TAG, "Failed to read full file %s: expected %ld, read %d", 
                 file_path, file_size, bytes_read);
        fclose(file);
        return;
    }
    buffer[file_size] = '\0'; // Null-terminate the string

    fclose(file);

    // Check if MQTT client is available and connected
    if (!client || !mqtt_connected) {
        ESP_LOGE(TAG, "MQTT client not available or not connected");
        return;
    }

    // Process based on filename
    if (strstr(file_path, "tel_")) {
        int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", buffer, strlen(buffer), 0, 0);
        if (msg == -1) {
            ESP_LOGE(TAG, "Failed to publish telemetry data");
        } else {
            ESP_LOGI(TAG, "Telemetry data published successfully");
            
            // Delete the file after successful publishing
            if (remove(file_path) == 0) {
                ESP_LOGI(TAG, "File deleted successfully: %s", file_path);
            } else {
                ESP_LOGE(TAG, "Failed to delete file: %s (errno: %d)", file_path, errno);
            }
        }
    }

    vTaskDelay(pdMS_TO_TICKS(1000));
}

void publish_sd_card_data(void *pvParameters) {
    const char* directory_path = (const char*)pvParameters;
    
    // Wait for SD card to be mounted
    int retry_count = 0;
    while (!sd_card_mounted && retry_count < 10) {
        ESP_LOGW(TAG, "SD card not mounted, waiting... (%d/10)", retry_count + 1);
        vTaskDelay(pdMS_TO_TICKS(1000));
        retry_count++;
    }
    
    if (!sd_card_mounted) {
        ESP_LOGE(TAG, "SD card not mounted after retries, aborting task");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Starting SD card data publishing task");

    while (1) {
        if (!sd_card_mounted) {
            ESP_LOGW(TAG, "SD card unmounted during operation, waiting for remount...");
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        DIR *dir = opendir(directory_path);
        if (!dir) {
            ESP_LOGE(TAG, "Failed to open directory: %s (errno: %d)", directory_path, errno);
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        struct dirent *entry;
        bool files_processed = false;
        
        while ((entry = readdir(dir)) != NULL) {
            // Skip `.` and `..`
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            // Check if we should stop processing due to MQTT disconnect
            if (!mqtt_connected) {
                ESP_LOGW(TAG, "MQTT disconnected, pausing file processing");
                break;
            }

            // Construct file path with safe buffer size
            char file_path[EXAMPLE_MAX_CHAR_SIZE];
            int required_size = snprintf(file_path, sizeof(file_path), "%s/%s", directory_path, entry->d_name);
            
            // Check if the path was truncated
            if (required_size >= (int)sizeof(file_path)) {
                ESP_LOGW(TAG, "File path too long, skipping: %s", entry->d_name);
                continue;
            }

            // Process telemetry JSON files
            if (strstr(entry->d_name, "tel_") && strstr(entry->d_name, ".json")) {
                process_file(file_path);
                files_processed = true;
            }
            
            vTaskDelay(pdMS_TO_TICKS(500)); // Small delay between files
        }

        closedir(dir);
        
        if (!files_processed) {
            // No files to process, wait longer before checking again
            vTaskDelay(pdMS_TO_TICKS(5000));
        } else {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    
    // This point should never be reached
    vTaskDelete(NULL);
}

void process_all_files(const char *directory_path) {
    if (!sd_card_mounted) {
        ESP_LOGE(TAG, "SD card not mounted, cannot process files");
        return;
    }

    DIR *dir = opendir(directory_path);
    if (!dir) {
        ESP_LOGE(TAG, "Failed to open directory: %s", directory_path);
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Construct file path with safe buffer size
        char file_path[EXAMPLE_MAX_CHAR_SIZE];
        int required_size = snprintf(file_path, sizeof(file_path), "%s/%s", directory_path, entry->d_name);
        
        // Check if the path was truncated
        if (required_size >= (int)sizeof(file_path)) {
            ESP_LOGW(TAG, "File path too long, skipping: %s", entry->d_name);
            continue;
        }

        if (strstr(entry->d_name, "tel_") && strstr(entry->d_name, ".json")) {
            process_file(file_path);
        }
        
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    closedir(dir);
}

void create_file(const char *file_path, const char *data) {
    if (!sd_card_mounted) {
        ESP_LOGE(TAG, "SD card not mounted, cannot create file");
        return;
    }

    // Construct full path with safe buffer size
    char full_path[EXAMPLE_MAX_CHAR_SIZE];
    int required_size = snprintf(full_path, sizeof(full_path), "%s/%s", MOUNT_POINT, file_path);
    
    // Check if the path was truncated
    if (required_size >= (int)sizeof(full_path)) {
        ESP_LOGE(TAG, "File path too long: %s", file_path);
        return;
    }

    FILE *file = fopen(full_path, "w");
    if (!file) {
        ESP_LOGE(TAG, "Failed to create file: %s (errno: %d, %s)", 
               full_path, errno, strerror(errno));
        return;
    }
    
    if (data) {
        fprintf(file, "%s", data);
    }
    
    fclose(file);
    ESP_LOGI(TAG, "File created successfully: %s", full_path);
}

esp_err_t initialize_sd_card(void) {
    // First, try to unmount if already mounted (clean state)
    if (sd_card_mounted && card) {
        unmount_sd_card(mount_point, card);
        sd_card_mounted = false;
        card = NULL;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    return safe_mount_sd_card();
}

esp_err_t safe_mount_sd_card(void) {
    esp_err_t ret;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };

#if CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_INTERNAL_IO
    sd_pwr_ctrl_ldo_config_t ldo_config = {
        .ldo_chan_id = CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_IO_ID,
    };
    sd_pwr_ctrl_handle_t pwr_ctrl_handle = NULL;

    ret = sd_pwr_ctrl_new_on_chip_ldo(&ldo_config, &pwr_ctrl_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create a new on-chip LDO power control driver");
        return ret;
    }
    host.pwr_ctrl_handle = pwr_ctrl_handle;
#endif

    // Initialize SPI bus
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = PIN_NUM_MOSI,
        .miso_io_num = PIN_NUM_MISO,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };

    ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configure SD SPI device
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = host.slot;

    ESP_LOGI(TAG, "Mounting filesystem on %s", mount_point);
    
    ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount filesystem: %s", esp_err_to_name(ret));
        
        // Clean up SPI bus on failure
        spi_bus_free(host.slot);
        
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount filesystem. "
                     "If you want the card to be formatted, set format_if_mount_failed to true.");
        } else {
            ESP_LOGE(TAG, "Failed to initialize the SD card (%s). "
                     "Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret));
        }
        return ret;
    }

    sd_card_mounted = true;
    ESP_LOGI(TAG, "Filesystem mounted successfully on %s", mount_point);
    
    // Print card info
    sdmmc_card_print_info(stdout, card);
    
    return ESP_OK;
}

void unmount_sd_card(const char *mount_point, sdmmc_card_t *card) {
    if (!sd_card_mounted || !card) {
        ESP_LOGW(TAG, "SD card already unmounted or invalid card");
        return;
    }

    ESP_LOGI(TAG, "Unmounting SD card from %s", mount_point);
    
    // Unmount the file system
    esp_vfs_fat_sdcard_unmount(mount_point, card);

#if CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_INTERNAL_IO
    if (card->host.pwr_ctrl_handle != NULL) {
        esp_err_t ret = sd_pwr_ctrl_delete(card->host.pwr_ctrl_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to deinitialize SD power control: %s", esp_err_to_name(ret));
        }
    }
#endif

    // Free the SPI bus
    spi_bus_free(host.slot);
    
    sd_card_mounted = false;
    ESP_LOGI(TAG, "SD card unmounted successfully");
}

void retry_sd_card_mount(void *pvParameters) {
    ESP_LOGI(TAG, "Starting SD card mount retry task");
    
    while (1) {
        if (!sd_card_mounted) {
            ESP_LOGW(TAG, "Attempting to mount SD card...");
            esp_err_t ret = initialize_sd_card();
            
            if (ret == ESP_OK) {
                ESP_LOGI(TAG, "SD card mounted successfully after retry");
            } else {
                ESP_LOGE(TAG, "SD card mount retry failed: %s", esp_err_to_name(ret));
            }
        }
        
        // Check every 10 seconds if SD card is not mounted
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
    
    vTaskDelete(NULL);
}

// Public function to check SD card status
bool is_sd_card_mounted(void) {
    return sd_card_mounted;
}

// Public function to get SD card mount point
const char* get_sd_card_mount_point(void) {
    return mount_point;
}
// Backward compatibility function
esp_err_t mount_sd_card(void) {
    return initialize_sd_card();
}