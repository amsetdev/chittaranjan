#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h" // Required for FreeRTOS API functions and types
#include "freertos/task.h"     // Required for task-related functions like vTaskDelay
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
#include <sys/unistd.h>
#include "json.h"
#include "mqtt.h"
#include "sd_card.h"
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project
#include "rtc_ds3231.h"
#include <errno.h>
#ifdef CONFIG_HEAP_TRACING
#include "esp_heap_trace.h"
#endif

#if SOC_SDMMC_IO_POWER_EXTERNAL
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#endif

#define EXAMPLE_MAX_CHAR_SIZE 256

static const char *TAG = "example";

#define MOUNT_POINT "/sdcard"

sdmmc_card_t *card = NULL;              // Actual definition
const char mount_point[] = MOUNT_POINT; // Actual definition
sdmmc_host_t host = SDSPI_HOST_DEFAULT();
bool sd_card_mounted = false;

#ifdef CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS
const char *names[] = {"CLK ", "MOSI", "MISO", "CS  "};
const int pins[] = {CONFIG_EXAMPLE_PIN_CLK,
                    CONFIG_EXAMPLE_PIN_MOSI,
                    CONFIG_EXAMPLE_PIN_MISO,
                    CONFIG_EXAMPLE_PIN_CS};

const int pin_count = sizeof(pins) / sizeof(pins[0]);
#if CONFIG_EXAMPLE_ENABLE_ADC_FEATURE
const int adc_channels[] = {CONFIG_EXAMPLE_ADC_PIN_CLK,
                            CONFIG_EXAMPLE_ADC_PIN_MOSI,
                            CONFIG_EXAMPLE_ADC_PIN_MISO,
                            CONFIG_EXAMPLE_ADC_PIN_CS};
#endif // CONFIG_EXAMPLE_ENABLE_ADC_FEATURE

pin_configuration_t config = {
    .names = names,
    .pins = pins,
#if CONFIG_EXAMPLE_ENABLE_ADC_FEATURE
    .adc_channels = adc_channels,
#endif
};
#endif // CONFIG_EXAMPLE_DEBUG_PIN_CONNECTIONS

// Pin assignments can be set in menuconfig
#define PIN_NUM_MISO 19 // MISO pin
#define PIN_NUM_MOSI 23 // MOSI pin
#define PIN_NUM_CLK 18  // SCK pin
#define PIN_NUM_CS 5    // SD_CS pin

static char buffer[4096]; // Reusable buffer

// delete_file(), check_file_exist(), print_file_info() are not requrired it is just for reference

// esp_err_t delete_file(const char *filepath)
// {
//     // Try to delete the file
//     if (remove(filepath) != 0)
//     {
//         ESP_LOGE(TAG, "Failed to delete file: %s", filepath);
//         return ESP_FAIL;
//     }
//     else
//     {
//         ESP_LOGI(TAG, "File deleted successfully: %s", filepath);
//         return ESP_OK;
//     }
// }

// esp_err_t check_file_exist(const char *path)
// {
//     struct stat st;
//     if (stat(path, &st) != 0)
//     {
//         ESP_LOGE(TAG, "File does not exist check_file_exist: %s", path);
//         return ESP_FAIL;
//     }
//     return ESP_OK;
// }

// void print_file_info(const char *file_path) {
//     struct stat file_stat;
//     if (stat(file_path, &file_stat) == 0) {
//         printf("File: %s\n", file_path);
//         printf("Size: %lld bytes\n", (long long)file_stat.st_size);
//         printf("Block size: %ld bytes\n", (long)file_stat.st_blksize);
//         printf("Blocks allocated: %ld\n", (long)file_stat.st_blocks);
//         printf("Inode: %ld\n", (long)file_stat.st_ino);
//     } else {
//         printf("Failed to retrieve info for file: %s\n", file_path);
//     }
// }

void process_file(const char *file_path) {
    FILE *file = fopen(file_path, "r");
    if (!file) {
        printf("Failed to open file: %s\n", file_path);
        return;
    }

    // Determine file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    // Check if file fits in the static buffer
    if (file_size >= sizeof(buffer)) {
        ESP_LOGE(TAG, "File %s too large (%ld bytes) for buffer (%d bytes)", 
                 file_path, file_size, sizeof(buffer));
        fclose(file);
        return;
    }

    ESP_LOGI(TAG, "Available heap before processing: %" PRIu32, esp_get_free_heap_size());

    // Read file into the static buffer
    size_t bytes_read = fread(buffer, 1, file_size, file);
    if (bytes_read != file_size) {
        ESP_LOGE(TAG, "Failed to read full file %s: expected %ld, read %d", 
                 file_path, file_size, bytes_read);
        fclose(file);
        return;
    }
    buffer[file_size] = '\0'; // Null-terminate the string

    // Process the JSON data here
    ESP_LOGI(TAG, "Processing file: %s, Size: %ld, Heap: %" PRIu32, 
             file_path, file_size, esp_get_free_heap_size());

    // Check the filename and publish accordingly
    if (strstr(file_path, "tel_")) {
        // int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", buffer, strlen(buffer), 0, 0);
        publish_json(buffer);
        fclose(file);
        // Delete the file after processing
        if (remove(file_path) == 0) {
            printf("File deleted successfully: %s\n", file_path);
        } else {
            printf("Failed to delete file: %s\n", file_path);
        }
    } 
    // else if (strstr(file_path, "att_")) {   
    //     int msg = esp_mqtt_client_publish(client, "v1/devices/me/attributes", buffer, strlen(buffer), 0, 0);
    //     if (msg == -1) {
    //         ESP_LOGE(TAG, "Failed to publish attribute data");
    //         fclose(file);
    //     } else {
    //         ESP_LOGI(TAG, "Attribute data published successfully");
    //         fclose(file);

    //         // Delete the file after processing
    //         if (remove(file_path) == 0) {
    //             printf("File deleted successfully: %s\n", file_path);
    //         } else {
    //             printf("Failed to delete file: %s\n", file_path);
    //         }
    //     }
    // }

    // No need to free the buffer since it's static
    ESP_LOGI(TAG, "After processing, Free Heap: %" PRIu32, esp_get_free_heap_size());
    vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
}
// Function to list and process files in a directory
void publish_sd_card_data(void *pvParameters) {
    const char* directory_path = (const char*)pvParameters;
    DIR *dir = opendir(directory_path);
    if (!dir) {
        printf("Failed to open directory: %s\n", directory_path);
        return;
    }

    struct dirent *entry;
    while (mqtt_connected && (entry = readdir(dir)) != NULL) {
        // Skip `.` and `..`
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Dynamically allocate buffer based on the length of the directory path and file name
        size_t required_size = strlen(directory_path) + strlen(entry->d_name) + 2; // +2 for '/' and '\0'
        char *file_path = malloc(required_size);
        
        if (file_path) {
            // Construct the full path to the file
            snprintf(file_path, required_size, "%s/%s", directory_path, entry->d_name);

            // Process the file
            if (strstr(entry->d_name, "tel_") && strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }
            // if (strstr(entry->d_name, "att_") && strstr(entry->d_name, ".json")) {
            //     process_file(file_path);
            // }
            // Free the dynamically allocated memory
            free(file_path);
        } else {
            printf("Memory allocation failed for file path\n");
        } 
        vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
    }

    closedir(dir);
    vTaskDelete(NULL); // Delete the task after processing
    // Note: You may want to handle the case where the task is deleted before it finishes processing all files.
    // This can be done by using a flag or a condition variable to signal the task to exit gracefully.
}

void process_all_files(const char *directory_path) {
    DIR *dir = opendir(directory_path);
    if (!dir) {
        printf("Failed to open directory: %s\n", directory_path);
        return;
    }

    struct dirent *entry;
    while (mqtt_connected && (entry = readdir(dir)) != NULL) {
        // Skip `.` and `..`
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Dynamically allocate buffer based on the length of the directory path and file name
        size_t required_size = strlen(directory_path) + strlen(entry->d_name) + 2; // +2 for '/' and '\0'
        char *file_path = malloc(required_size);
        
        if (file_path) {
            // Construct the full path to the file
            snprintf(file_path, required_size, "%s/%s", directory_path, entry->d_name);

            // Process the file
            if (strstr(entry->d_name, "tel_") && strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }
            if (strstr(entry->d_name, "att_") && strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }
            // Free the dynamically allocated memory
            free(file_path);
        } else {
            printf("Memory allocation failed for file path\n");
        } 

       
        vTaskDelay(pdMS_TO_TICKS(1000)); // Delay for 1 second
    }

    closedir(dir);
}

/**
 * @brief Create a file with the given data
 * @param file_path Path/filename relative to mount point
 * @param data Data to write to file (function does NOT take ownership)
 * @return true if file created successfully, false otherwise
 */
bool create_file(const char *file_path, const char *data)
{
    if (!file_path || !data) {
        printf("Error: Invalid parameters for file creation\n");
        return false;
    }
    
    char full_path[256];
    int ret = snprintf(full_path, sizeof(full_path), "%s/%s", MOUNT_POINT, file_path);
    if (ret >= sizeof(full_path)) {
        printf("Error: File path too long: %s/%s\n", MOUNT_POINT, file_path);
        return false;
    }

    FILE *file = fopen(full_path, "w");
    if (!file) {
        printf("Failed to create file: %s (errno: %d, %s)\n", 
               full_path, errno, strerror(errno));
        return false;
    }
    
    size_t data_len = strlen(data);
    size_t written = fwrite(data, 1, data_len, file);
    fclose(file);
    
    if (written != data_len) {
        printf("Error: Failed to write complete data to file: %s\n", full_path);
        return false;
    }
    
    printf("File created successfully: %s (%zu bytes)\n", full_path, written);
    return true;
}


esp_err_t mount_sd_card(const char *mount_point, sdmmc_card_t *card)
{
    esp_err_t ret;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024};

#if CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_INTERNAL_IO
    sd_pwr_ctrl_ldo_config_t ldo_config = {
        .ldo_chan_id = CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_IO_ID,
    };
    sd_pwr_ctrl_handle_t pwr_ctrl_handle = NULL;

    ret = sd_pwr_ctrl_new_on_chip_ldo(&ldo_config, &pwr_ctrl_handle);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to create a new on-chip LDO power control driver");
        return ret;
    }
    host.pwr_ctrl_handle = pwr_ctrl_handle;
#endif

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = PIN_NUM_MOSI,
        .miso_io_num = PIN_NUM_MISO,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };

    ret = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize bus.");
        return ret;
    }

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = host.slot;

    ESP_LOGI(TAG, "Mounting filesystem");
    ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);

    if (ret != ESP_OK)
    {
        if (ret == ESP_FAIL)
        {
            ESP_LOGE(TAG, "Failed to mount filesystem. If you want the card to be formatted, set the CONFIG_EXAMPLE_FORMAT_IF_MOUNT_FAILED menuconfig option.");
        }
        else
        {
            ESP_LOGE(TAG, "Failed to initialize the card (%s). Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret));
        }
        return ret;
    }
    sd_card_mounted = true;
    ESP_LOGI(TAG, "Filesystem mounted on %s", mount_point);
    return ESP_OK;
}

void unmount_sd_card(const char *mount_point, sdmmc_card_t *card)
{
    // Unmount the file system
    esp_vfs_fat_sdcard_unmount(mount_point, card);

// Deinitialize power control if applicable
#if CONFIG_EXAMPLE_SD_PWR_CTRL_LDO_INTERNAL_IO
    if (card->host.pwr_ctrl_handle != NULL)
    {
        esp_err_t ret = sd_pwr_ctrl_delete(card->host.pwr_ctrl_handle);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to deinitialize SD power control.");
        }
    }
#endif

    // Free the SPI bus (assuming you're using host.slot, e.g., SPI2_HOST or VSPI_HOST)
    spi_bus_free(host.slot); // Replace with the actual host if needed, like VSPI_HOST
}