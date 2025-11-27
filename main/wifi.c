#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_http_server.h"
#include "esp_netif_types.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "esp_system.h"
#include "mdns.h"
#include "nvs.h"
#include "mqtt.h"
#include "uart.h"
#include "wifi.h"

#define EXAMPLE_ESP_MAXIMUM_RETRY 10
#define RECONNECT_TASK_PRIORITY 2
#define RECONNECT_INTERVAL_MS 2000

#if CONFIG_ESP_WPA3_SAE_PWE_HUNT_AND_PECK
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HUNT_AND_PECK
#define EXAMPLE_H2E_IDENTIFIER ""
#elif CONFIG_ESP_WPA3_SAE_PWE_HASH_TO_ELEMENT
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HASH_TO_ELEMENT
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#elif CONFIG_ESP_WPA3_SAE_PWE_BOTH
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_BOTH
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#endif

#if CONFIG_ESP_WIFI_AUTH_OPEN
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_OPEN
#elif CONFIG_ESP_WIFI_AUTH_WEP
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WEP
#elif CONFIG_ESP_WIFI_AUTH_WPA_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WAPI_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WAPI_PSK
#endif

static const char *TAG = "wifi";
static int s_retry_num = 0;

/* FreeRTOS event group to signal when we are connected*/
EventGroupHandle_t s_wifi_event_group;
volatile bool wifi_connected = false;
volatile bool wifi_reconnect_enabled = false;
TaskHandle_t wifi_reconnect_task_handle = NULL;

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

unsigned visitor_count = 0;

// WiFi Reconnection Task
void wifi_reconnect_task(void *pvParameters)
{
    ESP_LOGI(TAG, "WiFi reconnect task started");
    
    while (wifi_reconnect_enabled) {
        // Check if WiFi is disconnected
        if (!wifi_connected) {
            ESP_LOGI(TAG, "WiFi disconnected. Attempting to reconnect...");
            esp_wifi_connect();
        }
        
        // Wait 2 seconds before next attempt
        vTaskDelay(RECONNECT_INTERVAL_MS / portTICK_PERIOD_MS);
    }
    
    ESP_LOGI(TAG, "WiFi reconnect task stopped");
    wifi_reconnect_task_handle = NULL;
    vTaskDelete(NULL);
}

// Start the WiFi reconnection task
void start_wifi_reconnect_task(void)
{
    if (wifi_reconnect_task_handle == NULL) {
        wifi_reconnect_enabled = true;
        xTaskCreate(wifi_reconnect_task, "wifi_reconnect", 2048, NULL, RECONNECT_TASK_PRIORITY, &wifi_reconnect_task_handle);
        ESP_LOGI(TAG, "WiFi reconnect task created");
    }
}

// Stop the WiFi reconnection task
void stop_wifi_reconnect_task(void)
{
    wifi_reconnect_enabled = false;
    if (wifi_reconnect_task_handle != NULL) {
        vTaskDelete(wifi_reconnect_task_handle);
        wifi_reconnect_task_handle = NULL;
        ESP_LOGI(TAG, "WiFi reconnect task stopped");
    }
}

void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        wifi_connected = false;
        ESP_LOGI(TAG, "WiFi disconnected. Starting reconnection task...");
        start_wifi_reconnect_task();
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
        ESP_LOGI(TAG, "Station started, attempting to connect...");
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        wifi_connected = true;
        
        // Stop reconnection task when connected
        stop_wifi_reconnect_task();
        
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        
        // Start mDNS service when connected
        start_mdns_service();
        
        // Start MQTT client
        mqtt_app_start();
    }
}

// Function to load Wi-Fi credentials from NVS (from wifi_creds namespace)
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &nvs_handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle for wifi_creds: %s", esp_err_to_name(err));
        return err;
    }

    // Get SSID
    size_t required_size = 0;
    err = nvs_get_str(nvs_handle, "ssid", NULL, &required_size);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error getting SSID size: %s", esp_err_to_name(err));
        return err;
    }
    
    if (required_size > ssid_len) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "SSID buffer too small: required %d, available %d", required_size, ssid_len);
        return ESP_FAIL;
    }
    
    err = nvs_get_str(nvs_handle, "ssid", ssid, &required_size);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error getting SSID: %s", esp_err_to_name(err));
        return err;
    }

    // Get password
    required_size = 0;
    err = nvs_get_str(nvs_handle, "password", NULL, &required_size);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error getting password size: %s", esp_err_to_name(err));
        return err;
    }
    
    if (required_size > password_len) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Password buffer too small: required %d, available %d", required_size, password_len);
        return ESP_FAIL;
    }
    
    err = nvs_get_str(nvs_handle, "password", password, &required_size);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error getting password: %s", esp_err_to_name(err));
        return err;
    }

    nvs_close(nvs_handle);
    ESP_LOGI(TAG, "Loaded Wi-Fi credentials: SSID='%s', Password length=%d", ssid, strlen(password));
    return ESP_OK;
}

// Check if WiFi credentials exist in NVS
bool has_wifi_credentials(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &nvs_handle);
    
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "No wifi_creds namespace found: %s", esp_err_to_name(err));
        return false;
    }
    
    size_t required_size = 0;
    err = nvs_get_str(nvs_handle, "ssid", NULL, &required_size);
    nvs_close(nvs_handle);
    
    bool has_creds = (err == ESP_OK && required_size > 0);
    ESP_LOGI(TAG, "WiFi credentials check: %s", has_creds ? "Found" : "Not found");
    return has_creds;
}

// Function to read WiFi config from NVS (for debugging)
void read_wifi_config_from_nvs() {
    ESP_LOGI(TAG, "Reading WiFi configuration from NVS...");
    
    // Check in wifi_creds namespace
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening wifi_creds namespace: %s", esp_err_to_name(err));
        return;
    }
    
    // Read SSID
    char ssid[32] = {0};
    size_t ssid_len = sizeof(ssid);
    err = nvs_get_str(nvs_handle, "ssid", ssid, &ssid_len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading SSID from wifi_creds: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "WiFi SSID from wifi_creds: %s", ssid);
    }
    
    // Read Password
    char password[64] = {0};
    size_t password_len = sizeof(password);
    err = nvs_get_str(nvs_handle, "password", password, &password_len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading password from wifi_creds: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "WiFi Password from wifi_creds: %s", password);
    }
    
    // Close NVS handle
    nvs_close(nvs_handle);
}

void erase_nvs_flash() {
    esp_err_t err = nvs_flash_erase();
    if (err == ESP_OK) {
        ESP_LOGI("NVS", "NVS flash erased successfully.");
    } else {
        ESP_LOGE("NVS", "Failed to erase NVS flash: %s", esp_err_to_name(err));
    }
    err = nvs_flash_init();
    if (err == ESP_OK) {
        ESP_LOGI("NVS", "NVS flash initialized successfully.");
    } else {
        ESP_LOGE("NVS", "Failed to initialize NVS flash: %s", esp_err_to_name(err));
    }
}

// Initialize Wi-Fi in station mode using credentials from NVS
void wifi_init_sta(void)
{
    ESP_LOGI(TAG, "Initializing Wi-Fi Station mode");
    
    char ssid[32] = {0};
    char password[64] = {0};
    
    // Try to load credentials from NVS
    esp_err_t load_err = load_wifi_credentials(ssid, sizeof(ssid), password, sizeof(password));
    ESP_LOGI(TAG, "Load credentials result: %s", esp_err_to_name(load_err));
    
    if (load_err == ESP_OK) {
        ESP_LOGI(TAG, "Found WiFi credentials: SSID='%s', Password length: %d", ssid, strlen(password));
        
        wifi_config_t wifi_config = {
            .sta = {
                .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
                .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
                .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
            },
        };
        
        // Copy credentials to wifi config
        strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
        strncpy((char*)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
        
        // Ensure null-termination
        wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
        wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';
        
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
        ESP_ERROR_CHECK(esp_wifi_start());
        
        ESP_LOGI(TAG, "WiFi started in STA mode, connecting to %s", ssid);
        
        // Wait for connection result
        EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE, pdFALSE, 15000 / portTICK_PERIOD_MS);

        if (bits & WIFI_CONNECTED_BIT) {
            ESP_LOGI(TAG, "Connected to AP successfully");
        } else if (bits & WIFI_FAIL_BIT) {
            ESP_LOGI(TAG, "Failed to connect to AP");
        } else {
            ESP_LOGE(TAG, "WiFi connection timeout");
        }
        
    } else {
        ESP_LOGE(TAG, "No WiFi credentials found in NVS. Please configure WiFi credentials via UART.");
    }
}

static bool mdns_initialized = false;

void start_mdns_service(void) {
    if (mdns_initialized) {
        ESP_LOGI(TAG, "mDNS service already initialized");
        return;
    }
    
    // Initialize mDNS
    esp_err_t err = mdns_init();
    if (err) {
        ESP_LOGE(TAG, "MDNS Init failed: %d", err);
        return;
    }
    
    mdns_hostname_set("esp32-device");
    mdns_instance_name_set("ESP32 Device");
    
    mdns_txt_item_t serviceTxtData[] = {
        {"board", "esp32"},
        {"path", "/"}
    };
    
    err = mdns_service_add("ESP32-WebServer", "_http", "_tcp", 80, serviceTxtData, 2);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add mDNS service: %s", esp_err_to_name(err));
        return;
    }
    
    mdns_initialized = true;
    ESP_LOGI(TAG, "mDNS service started: esp32-device.local");
}

// Function to initialize NVS and Wi-Fi
void wifi_init()
{
    ESP_LOGI(TAG, "Initializing WiFi...");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGI(TAG, "Erasing NVS and reinitializing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize Wi-Fi
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // Create default interface for STA only
    esp_netif_create_default_wifi_sta();
    
    // Initialize Wi-Fi with default config
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // Register event handlers
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    // Create event group
    s_wifi_event_group = xEventGroupCreate();

    // Debug: Read and display current WiFi config from NVS
    read_wifi_config_from_nvs();

    // Start in STA mode only if credentials exist
    if (has_wifi_credentials()) {
        ESP_LOGI(TAG, "Wi-Fi credentials found, starting STA mode");
        wifi_init_sta();
    } else {
        ESP_LOGW(TAG, "No Wi-Fi credentials found in NVS. Device will not connect to WiFi.");
        ESP_LOGW(TAG, "Please send WiFi credentials via UART in the format:");
        ESP_LOGW(TAG, "{\"wifi\": {\"ssid\": \"YOUR_SSID\", \"password\": \"YOUR_PASSWORD\"}, ...}");
    }
}

// Function to clear WiFi credentials from NVS
esp_err_t clear_wifi_credentials(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle for wifi_creds: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_erase_key(nvs_handle, "ssid");
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error erasing SSID: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_erase_key(nvs_handle, "password");
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error erasing password: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi credentials cleared from NVS");
    } else {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
    }
    
    return err;
}

// Function to manually set WiFi credentials (useful for testing)
esp_err_t set_wifi_credentials_manually(const char* ssid, const char* password)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    
    // Save SSID
    err = nvs_set_str(nvs_handle, "ssid", ssid);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error saving SSID: %s", esp_err_to_name(err));
        return err;
    }
    
    // Save Password
    err = nvs_set_str(nvs_handle, "password", password);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        ESP_LOGE(TAG, "Error saving password: %s", esp_err_to_name(err));
        return err;
    }
    
    // Commit changes
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "WiFi credentials saved manually: SSID='%s'", ssid);
    } else {
        ESP_LOGE(TAG, "Error committing NVS: %s", esp_err_to_name(err));
    }
    
    return err;
}