#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "sd_test_io.h"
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

esp_err_t delete_file(const char *filepath)
{
    // Try to delete the file
    if (remove(filepath) != 0)
    {
        ESP_LOGE(TAG, "Failed to delete file: %s", filepath);
        return ESP_FAIL;
    }
    else
    {
        ESP_LOGI(TAG, "File deleted successfully: %s", filepath);
        return ESP_OK;
    }
}

esp_err_t process_json_file(const char *file_path)
{
    // Open the file
    FILE *file = fopen(file_path, "r");
    if (file == NULL)
    {
        ESP_LOGE(TAG, "Failed to open file (process_json): %s", file_path);
        return ESP_FAIL;
    }

    // Find the size of the file
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    // Allocate memory for the file content
    char *file_content = (char *)malloc(file_size + 1);
    if (file_content == NULL)
    {
        ESP_LOGE(TAG, "Failed to allocate memory for file content");
        fclose(file);
        free(file_content);
        return ESP_FAIL;
    }

    // Read the file content into memory
    size_t bytes_read = fread(file_content, 1, file_size, file);
    if (bytes_read != file_size)
    {
        ESP_LOGE(TAG, "Failed to read the entire file content (only %zu bytes read)", bytes_read);
        free(file_content);
        fclose(file);
        return ESP_FAIL;
    }
    file_content[file_size] = '\0'; // Null-terminate the string

    fclose(file);

    if (strcmp(file_path, "/sdcard/data.json") == 0)
    {
        // Parse the JSON data
        cJSON *json = cJSON_ParseWithLength(file_content, file_size);
        if (json == NULL)
        {
            ESP_LOGE(TAG, "Due to file content null failed to parse JSON file");
            free(file_content);
            return ESP_FAIL;
        }
        char* data = cJSON_Print(json);
        printf("JSON_DATA%s\n", data);
        char* fieldArray[] = {"telemetry", "attribute"};

        for(int i = 0; i < 2; i++)
        {
            cJSON *json_array = cJSON_GetObjectItem(json, fieldArray[i]);
            if (json_array == NULL || !cJSON_IsArray(json_array))
            {
                ESP_LOGE(TAG, "No '%s' is not an array", fieldArray[i]);
                free(file_content);
                continue;
            }
            size_t array_size = cJSON_GetArraySize(json_array);
            char *json_string = cJSON_Print(json_array);
            if (json_string == NULL)
            {
                ESP_LOGE(TAG, "Failed to print JSON array to string");
            }
            else
            {
                printf("JSON_DATA in sd_card%s\n", json_string);
                free(json_string);
            }
            ESP_LOGI(TAG, "Array size: %zu", array_size);
            for (size_t j = 0; j < array_size; j++)
            {
                // Parse the JSON string to ensure it's valid (optional)
                cJSON *json_obj = cJSON_GetArrayItem(json_array, j);
                if (json_obj == NULL)
                {
                    printf("Error parsing JSON object at index %zu\n", j);
                    continue;
                }
                ESP_LOGI(TAG, "Parsing JSON object at index %zu", j);
                // Convert the parsed JSON object back to a string
                char *json1 = cJSON_Print(json_obj);
                if (json1 != NULL)
                {
                   if(i == 0)
                   {
                       telemetry_publish(json1);
                   }
                   else
                   {
                       attribute_publish(json1);
                   }
                   free(json1);
                }else{
                    ESP_LOGE(TAG, "Failed to parse JSON object at index %zu", j);
                }
            }
            // free(json_string);
        }
        // Clean up
        cJSON_Delete(json);
    }
    free(file_content);
    return ESP_OK;
}

esp_err_t check_file_exist(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0)
    {
        ESP_LOGE(TAG, "File does not exist check_file_exist: %s", path);
        return ESP_FAIL;
    }
    return ESP_OK;
}

void print_file_info(const char *file_path) {
    struct stat file_stat;

    if (stat(file_path, &file_stat) == 0) {
        printf("File: %s\n", file_path);
        printf("Size: %lld bytes\n", (long long)file_stat.st_size);
        printf("Block size: %ld bytes\n", (long)file_stat.st_blksize);
        printf("Blocks allocated: %ld\n", (long)file_stat.st_blocks);
        printf("Inode: %ld\n", (long)file_stat.st_ino);
    } else {
        printf("Failed to retrieve info for file: %s\n", file_path);
    }
}
// Function to process a single file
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
  
    ESP_LOGI(TAG,"Available heap before allocation: %" PRIu32 "\n", esp_get_free_heap_size());
    // Allocate buffer to read file contents
    char *buffer = malloc(file_size + 1);

    if (buffer == NULL) {
        printf("Memory allocation failed for file: %s\n", file_path);
        fclose(file);
        return;
    }
    ESP_LOGI(TAG,"After allocation, Free Heap: %" PRIu32 "\n", esp_get_free_heap_size());
    if (buffer) {
        fread(buffer, 1, file_size, file);
        buffer[file_size] = '\0'; // Null-terminate the string

        // Process the JSON data here
        ESP_LOGI("TAG", "Processing file: %s, Size: %ld, Heap: %" PRIu32 "\n", 
         file_path, file_size, esp_get_free_heap_size());
        printf("Data: %s\n", buffer);
        // Check the filename and publish accordingly
        if (strstr(file_path, "data_tel_")) {
            telemetry_publish(buffer); // Publish telemetry data
        } else if (strstr(file_path, "data_att_")) {   
            printf("In attribute publish 1\n"); 
            attribute_publish(buffer); // Publish attribute data
        }
        // Free buffer
        free(buffer);
        ESP_LOGI(TAG, "After freeing, Free Heap: %" PRIu32 "\n", esp_get_free_heap_size());
    } else {
        ESP_LOGI(TAG,"Memory allocation failed for file: %s \n", file_path);
    }

    fclose(file);

      // Delete the file after processing
    if (remove(file_path) == 0) {
        printf("File deleted successfully: %s\n", file_path);
    } else {
        printf("Failed to delete file: %s\n", file_path);
    }
}


// Function to list and process files in a directory
void process_all_files(const char *directory_path) {
    DIR *dir = opendir(directory_path);
    if (!dir) {
        printf("Failed to open directory: %s\n", directory_path);
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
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
            if (strstr(entry->d_name, "data_") && strstr(entry->d_name, ".json")) {
                process_file(file_path);
            }

            // Free the dynamically allocated memory
            free(file_path);
        } else {
            printf("Memory allocation failed for file path\n");
        }
    }

    closedir(dir);
}

void create_file(const char *file_path, const char *data) {
    // Open the file in write mode
    FILE *file = fopen(file_path, "w");
    if (!file) {
        printf("Failed to create file: %s\n", file_path);
        return;
    }

    // Write data to the file
    fprintf(file, "%s", data);

    // Close the file
    fclose(file);

    printf("File created successfully: %s\n", file_path);
}
// Function to append the new data to the JSON array in the file
esp_err_t append_json_to_file(const char *path, const char *new_entry, char* field)
{
    cJSON *item = cJSON_Parse(new_entry);
    if (item == NULL) {
        ESP_LOGE(TAG, "Failed to parse new telemetry data");
        return ESP_FAIL;
    }
    FILE *f = fopen(path, "r+"); // Open the file for reading and writing
    if (f == NULL)
    {   
        ESP_LOGI(TAG, "File not found, creating a new one.");
        f = fopen(path, "w"); // Create a new file if it doesn't exist
        if (f == NULL)
        {
            ESP_LOGE(TAG, "Failed to create file");
            return ESP_FAIL;
        }

        // Create a new JSON array and add the new entry
        cJSON *root = cJSON_CreateObject();
        cJSON *telemetry = cJSON_CreateArray();
        cJSON *attribute = cJSON_CreateArray();
        cJSON_AddItemToObject(root, "telemetry", telemetry);
        cJSON_AddItemToObject(root, "attribute", attribute);
        if(strcmp(field, "telemetry") == 0)
        {
            cJSON *new_item = cJSON_Parse(new_entry);
            cJSON_AddItemToArray(telemetry, new_item);
        }
        else if(strcmp(field, "attribute") == 0)
        {
            cJSON *new_item = cJSON_Parse(new_entry);
            cJSON_AddItemToArray(attribute, new_item);
        } 
        else{
            ESP_LOGE(TAG, "Field not found in sd card");
            fclose(f);
            cJSON_Delete(root);
            return ESP_FAIL;
        }
        // Write the JSON array to the file
        char *json_data = cJSON_Print(root);
        int result = fprintf(f, "%s", json_data);

        if (result < 0) {
            // Handle the error (failure to write)
            printf("Error writing to file\n");
        } else {
            // Successfully written
            printf("Successfully wrote %d characters\n", result);
        }
        fclose(f);
        free(json_data);
        cJSON_Delete(root);
    }
    else
    {
        // File exists, load the existing JSON
        fseek(f, 0, SEEK_END);
        long file_size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (file_size == 0)
        {
            // File is empty, start a new JSON array
            ESP_LOGI(TAG, "File is empty, creating new JSON arrays.");
            cJSON *root = cJSON_CreateObject();
            cJSON *telemetry = cJSON_CreateArray();
            cJSON *attribute = cJSON_CreateArray();
            cJSON_AddItemToObject(root, "telemetry", telemetry);
            cJSON_AddItemToObject(root, "attribute", attribute);
            if(strcmp(field, "telemetry") == 0)
            {
                cJSON *new_item = cJSON_Parse(new_entry);
                cJSON_AddItemToArray(telemetry, new_item);
            }
            else if(strcmp(field, "attribute") == 0)
            {
                cJSON *new_item = cJSON_Parse(new_entry);
                cJSON_AddItemToArray(attribute, new_item);
            } 
            else{
                ESP_LOGE(TAG, "Field not found in sd card");
                cJSON_Delete(root);
                fclose(f);
                return ESP_FAIL;
            }
            if (!f) {
                ESP_LOGE(TAG, "Failed to reopen file for writing");
                cJSON_Delete(root);
                return ESP_FAIL;
            }
            // Write the new JSON array to the file
            f = freopen(path, "w", f); // Reopen file to write
            char *json_data = cJSON_Print(root);
            if (!json_data) {
                ESP_LOGE(TAG, "Failed to serialize JSON data");
                fclose(f);
                cJSON_Delete(root);
                return ESP_FAIL;
            }

            int result = fprintf(f, "%s", json_data);
            fflush(f); // Ensure data is written to the file before closing
            if (result < 0) {
            // Handle the error (failure to write)
            printf("Error writing to file\n");
            } else {
                // Successfully written
                printf("Successfully wrote %d characters\n", result);
            }
            fclose(f);
            free(json_data);
            cJSON_Delete(root);
        }
        else
        {
            // File is not empty, read and parse the content
            char *file_content = malloc(file_size + 1);
            fread(file_content, 1, file_size, f);
            file_content[file_size] = '\0'; // Null-terminate the string

            // Parse the existing JSON content
            cJSON *root = cJSON_Parse(file_content);
            if (root == NULL || !cJSON_IsObject(root))
            {
                ESP_LOGE(TAG, "Failed to parse existing JSON or not a object. File content: %s", file_content);
                free(file_content);
                cJSON_Delete(root); 
                fclose(f);
                return ESP_FAIL;
            }
            cJSON *telemetry = cJSON_GetObjectItem(root, "telemetry");
            cJSON *attribute = cJSON_GetObjectItem(root, "attribute");
            
            if (telemetry == NULL || !cJSON_IsArray(telemetry) || attribute == NULL || !cJSON_IsArray(attribute))
            {
                ESP_LOGE(TAG, "No 'telemetry' or 'attribute' field or not an array");
                cJSON_Delete(root);
                free(file_content);
                fclose(f);
                return ESP_FAIL;
            }
            cJSON *new_item = cJSON_Parse(new_entry);
            if(strcmp(field, "telemetry") == 0)
            {
                cJSON_AddItemToArray(telemetry, new_item);  
            }
            else if(strcmp(field, "attribute") == 0)
            {
                cJSON_AddItemToArray(attribute, new_item);
            }
            else{
                ESP_LOGE(TAG, "Field not found in sd card");
                free(file_content);
                cJSON_Delete(new_item);
                cJSON_Delete(root);
                return ESP_FAIL;
            }
                        // Write the updated JSON back to the file
            f = freopen(path, "w", f); // Reopen file to write
            f = freopen(path, "w", f);
            if (f == NULL) {
                printf("Error reopening the file\n");
                return ESP_FAIL; // Or an appropriate error code
            }

            char *updated_json = cJSON_Print(root);
            if (updated_json == NULL) {
                printf("Error creating JSON string\n");
                return ESP_FAIL; // Handle error gracefully
            }
            int result = fprintf(f, "%s", updated_json);
            if (result < 0) {
            // Handle the error (failure to write)
            printf("Error writing to file\n");
            } else {
                // Successfully written
                printf("Successfully wrote %d characters\n", result);
            }
            fclose(f);
            free(file_content);
            free(updated_json);
            cJSON_Delete(root);
        }
    }

    return ESP_OK;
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