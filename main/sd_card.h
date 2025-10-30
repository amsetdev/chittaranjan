#ifndef SD_CARD_H
#define SD_CARD_H

#include "esp_err.h"
#include "sdmmc_cmd.h"

// SD Card global variables
extern sdmmc_card_t *card;
extern const char mount_point[];
extern bool sd_card_mounted;

// Function declarations
esp_err_t initialize_sd_card(void);
esp_err_t safe_mount_sd_card(void);
void unmount_sd_card(const char *mount_point, sdmmc_card_t *card);
void publish_sd_card_data(void *pvParameters);
void process_all_files(const char *directory_path);
void create_file(const char *file_path, const char *data);
bool is_sd_card_mounted(void);
const char* get_sd_card_mount_point(void);

// Backward compatibility - use initialize_sd_card instead
esp_err_t mount_sd_card(void);

#endif