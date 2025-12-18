#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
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
static volatile bool wifi_connected = false;
static EventGroupHandle_t s_wifi_event_group = NULL;
static bool wifi_initialized = false;  // ADDED: Track initialization state

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

unsigned visitor_count = 0;

// Simple WiFi event handler
void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        ESP_LOGI(TAG, "WiFi started, connecting...");
        esp_wifi_connect();
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        wifi_connected = false;
        ESP_LOGI(TAG, "WiFi disconnected");
        
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY)
        {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retry to connect to AP (%d/%d)", s_retry_num, EXAMPLE_ESP_MAXIMUM_RETRY);
        }
        else
        {
            ESP_LOGI(TAG, "Maximum retries reached");
            if (s_wifi_event_group) {
                xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
            }
        }
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        wifi_connected = true;
        if (s_wifi_event_group) {
            xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        }
        
        // Start mDNS service
        start_mdns_service();
        
        // Start MQTT client
        mqtt_app_start();
    }
}

// Load WiFi credentials from NVS
esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &my_handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }

    // Get SSID
    size_t required_size = 0;
    err = nvs_get_str(my_handle, "ssid", NULL, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting SSID size: %s", esp_err_to_name(err));
        return err;
    }
    
    if (required_size > ssid_len) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "SSID buffer too small");
        return ESP_FAIL;
    }
    
    err = nvs_get_str(my_handle, "ssid", ssid, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting SSID: %s", esp_err_to_name(err));
        return err;
    }

    // Get password
    required_size = 0;
    err = nvs_get_str(my_handle, "password", NULL, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting password size: %s", esp_err_to_name(err));
        return err;
    }
    
    if (required_size > password_len) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Password buffer too small");
        return ESP_FAIL;
    }
    
    err = nvs_get_str(my_handle, "password", password, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting password: %s", esp_err_to_name(err));
        return err;
    }

    nvs_close(my_handle);
    ESP_LOGI(TAG, "Loaded WiFi: SSID='%s'", ssid);
    return ESP_OK;
}

// Check if WiFi credentials exist
bool has_wifi_credentials(void)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &my_handle);
    
    if (err != ESP_OK) {
        return false;
    }
    
    size_t required_size = 0;
    err = nvs_get_str(my_handle, "ssid", NULL, &required_size);
    nvs_close(my_handle);
    
    return (err == ESP_OK && required_size > 0);
}

// Initialize WiFi in station mode
static void wifi_init_sta(void)
{
    ESP_LOGI(TAG, "Starting WiFi Station mode");
    
    char ssid[32] = {0};
    char password[64] = {0};
    
    esp_err_t load_err = load_wifi_credentials(ssid, sizeof(ssid), password, sizeof(password));
    
    if (load_err == ESP_OK) {
        wifi_config_t wifi_config = {
            .sta = {
                .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
                .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
                .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
            },
        };
        
        strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
        strncpy((char*)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
        
        wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
        wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';
        
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
        ESP_ERROR_CHECK(esp_wifi_start());
        
        ESP_LOGI(TAG, "Connecting to %s...", ssid);
        
        // Create event group if it doesn't exist
        if (!s_wifi_event_group) {
            s_wifi_event_group = xEventGroupCreate();
        }
        
        EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE, pdFALSE, 15000 / portTICK_PERIOD_MS);

        if (bits & WIFI_CONNECTED_BIT) {
            ESP_LOGI(TAG, "Connected to WiFi");
        } else if (bits & WIFI_FAIL_BIT) {
            ESP_LOGI(TAG, "Failed to connect");
        } else {
            ESP_LOGE(TAG, "Connection timeout");
        }
        
        // Clean up event group after use
        if (s_wifi_event_group) {
            vEventGroupDelete(s_wifi_event_group);
            s_wifi_event_group = NULL;
        }
    } else {
        ESP_LOGE(TAG, "No WiFi credentials found");
    }
}

// Simple mDNS service
static bool mdns_initialized = false;

void start_mdns_service(void) {
    if (mdns_initialized) {
        return;
    }
    
    esp_err_t err = mdns_init();
    if (err) {
        ESP_LOGE(TAG, "mDNS init failed: %d", err);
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
        ESP_LOGE(TAG, "Failed to add mDNS service");
        return;
    }
    
    mdns_initialized = true;
    ESP_LOGI(TAG, "mDNS started: esp32-device.local");
}

// Main WiFi initialization
void wifi_init(void)
{
    if (wifi_initialized) {
        ESP_LOGW(TAG, "WiFi already initialized");
        return;
    }
    
    ESP_LOGI(TAG, "Initializing WiFi");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGI(TAG, "Erasing NVS");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize networking
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    
    // Initialize WiFi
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
    
    wifi_initialized = true;  // Mark as initialized

    // Start WiFi if credentials exist
    if (has_wifi_credentials()) {
        wifi_init_sta();
    } else {
        ESP_LOGW(TAG, "No WiFi credentials. Send via UART:");
        ESP_LOGW(TAG, "{\"wifi\": {\"ssid\": \"YOUR_SSID\", \"password\": \"YOUR_PASSWORD\"}}");
    }
}

// Clear WiFi credentials
esp_err_t clear_wifi_credentials(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);
    
    if (err != ESP_OK) {
        return err;
    }
    
    err = nvs_erase_key(nvs_handle, "ssid");
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(nvs_handle);
        return err;
    }
    
    err = nvs_erase_key(nvs_handle, "password");
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(nvs_handle);
        return err;
    }
    
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "WiFi credentials cleared");
    }
    
    return err;
}

// Set WiFi credentials
esp_err_t set_wifi_credentials_manually(const char* ssid, const char* password)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);
    
    if (err != ESP_OK) {
        return err;
    }
    
    err = nvs_set_str(nvs_handle, "ssid", ssid);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        return err;
    }
    
    err = nvs_set_str(nvs_handle, "password", password);
    if (err != ESP_OK) {
        nvs_close(nvs_handle);
        return err;
    }
    
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "WiFi saved: %s", ssid);
    }
    
    return err;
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

// Add this function to check if WiFi is connected
bool is_wifi_connected(void)
{
    return wifi_connected;
}