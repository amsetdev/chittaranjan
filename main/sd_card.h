#ifndef SD_CARD_H
#define SD_CARD_H

#include "esp_log.h"            // For logging
#include "sdmmc_cmd.h"          // For SDMMC driver and sdmmc_card_t
#include "esp_vfs_fat.h"        // For mounting FAT filesystem
#include "driver/sdspi_host.h"  // For SDSPI driver (if using SPI interface)
#define MOUNT_POINT "/sdcard"
#define DATA_FILE MOUNT_POINT   "/data.json"
extern sdmmc_card_t *card;
extern const char mount_point[];

extern bool sd_card_mounted;

// Mount the SD card at the specified mount point and return the card object
esp_err_t mount_sd_card(const char *mount_point, sdmmc_card_t *card);
void save_data_to_sd(const char *json_str, uint64_t timestamp);
void create_file(const char *file_path, const char *data);
void publish_sd_card_data(void *pvParameters);
void process_all_files(const char *dir_path);
#endif // SD_CARD_H