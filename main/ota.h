#ifndef OTA_H
#define OTA_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ── Firmware version baked into this build ──────────────────────────────────
#define FIRMWARE_VERSION      "1.0.15"

// ── GitHub release URL pattern ───────────────────────────────────────────────
//  Firmware is downloaded from:
//  https://github.com/<OWNER>/<REPO>/releases/download/v<version>/<BIN>
#define OTA_GITHUB_OWNER      "aishwarya-amset"
#define OTA_GITHUB_REPO       "std_gw-Odisa_OTA"
#define OTA_GITHUB_BIN        "firmware.bin"

// ── Public API ───────────────────────────────────────────────────────────────

/**
 * @brief  Register OTA event logger and confirm valid boot (rollback guard).
 *         Call once from app_main before wifi_init().
 */
void ota_init(void);

/**
 * @brief  Called from mqtt_event_handler when method == "OTA_UPDATE".
 *         Constructs the GitHub release URL from version, then spawns a
 *         background task that downloads and flashes firmware via HTTPS.
 *         Returns immediately — safe to call from MQTT event handler.
 *
 * @param version  Target version string e.g. "1.0.16"
 *
 *  MQTT RPC payload (params only need version — URL is built in code):
 *  { "version": "1.0.16" }
 */
void ota_start_https(const char *version);
void perform_ota_update(const char *firmware_url);

#ifdef __cplusplus
}
#endif

#endif /* OTA_H */
