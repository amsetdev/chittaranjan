#ifndef SD_CARD_H
#define SD_CARD_H

#include "esp_log.h"         // For logging
#include "sdmmc_cmd.h"       // For SDMMC driver and sdmmc_card_t
#include "esp_vfs_fat.h"     // For mounting FAT filesystem
#include "driver/sdspi_host.h"  // For SDSPI driver (if using SPI interface)
#define MOUNT_POINT "/sdcard"
#define DATA_FILE MOUNT_POINT"/data.json"
extern sdmmc_card_t *card;
extern const char mount_point[];

extern bool sd_card_mounted;
esp_err_t check_file_exist(const char *path); 
// Mount the SD card at the specified mount point and return the card object
esp_err_t mount_sd_card(const char *mount_point, sdmmc_card_t *card);

// Unmount the SD card from the specified mount point and release resources
void unmount_sd_card(const char *mount_point,  sdmmc_card_t *card);

// Append a JSON entry to an existing file on the SD card
esp_err_t append_json_to_file(const char *path, const char *new_entry, char* field);

// Read a file and publish its contents in chunks, useful for large files
void read_and_publish_file_chunks(const char *file_path);
void print_file_info(const char *file_path);

// Read and process a file from the SD card
esp_err_t s_example_read_file(const char *path);

// Process the contents of a JSON file (parsing, handling data, etc.)
esp_err_t process_json_file(const char *file_path);

// Delete a file from the SD card
esp_err_t delete_file(const char *filepath);

// Write data to a file (perhaps creating the file if it doesn't exist)
esp_err_t s_example_write_file(const char *path, const char *data, char *data1);

void create_file(const char *file_path, const char *data);

void process_file(const char *file_path);

void process_all_files(const char *dir_path);

void publish_sd_card_data(void *pvParameters);

#endif // SD_CARD_H