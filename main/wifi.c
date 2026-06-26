/**
 * @file wifi.c
 * @brief WiFi STA/AP management, captive portal provisioning, and mDNS service.
 *
 * Provides WiFi initialization in STA mode (using NVS-stored credentials) or
 * AP mode with a captive portal HTTP server for first-time provisioning.
 * Includes automatic reconnection, mDNS advertisement, and NVS credential
 * management functions.
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "mdns.h"
#include "nvs.h"
#include "esp_http_server.h"
#include "mqtt.h"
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

EventGroupHandle_t s_wifi_event_group;
static bool wifi_connected = false;
static bool wifi_reconnect_enabled = false;
static TaskHandle_t wifi_reconnect_task_handle = NULL;
static bool mdns_initialized = false;


static httpd_handle_t s_httpd = NULL;

void start_mdns_service(void);
static void wifi_reconnect_task(void *pvParameters);
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data);

// ═════════════════════════════════════════════════════════════════════════════
//  Captive portal — HTML page
// ═════════════════════════════════════════════════════════════════════════════

static const char PROVISIONING_HTML[] =
    "<!DOCTYPE html><html><head>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP32 WiFi Setup</title>"
    "<style>"
    "body{font-family:sans-serif;margin:0;padding:20px;background:#f0f0f0}"
    ".c{max-width:360px;margin:40px auto;background:#fff;padding:30px;border-radius:8px;box-shadow:0 2px 8px rgba(0,0,0,.15)}"
    "h2{margin:0 0 20px;text-align:center;color:#333}"
    "label{display:block;margin:12px 0 4px;font-size:14px;color:#555}"
    "input[type=text],input[type=password]{width:100%;padding:10px;border:1px solid #ccc;border-radius:4px;box-sizing:border-box;font-size:15px}"
    "button{width:100%;padding:12px;margin-top:20px;background:#2196F3;color:#fff;border:none;border-radius:4px;font-size:16px;cursor:pointer}"
    "button:hover{background:#1976D2}"
    "</style></head><body>"
    "<div class='c'>"
    "<h2>WiFi Setup</h2>"
    "<form method='POST' action='/save'>"
    "<label>SSID</label>"
    "<input type='text' name='ssid' maxlength='31' required>"
    "<label>Password</label>"
    "<input type='password' name='password' maxlength='63'>"
    "<button type='submit'>Save &amp; Connect</button>"
    "</form></div></body></html>";

static const char PROVISIONING_OK_HTML[] =
    "<!DOCTYPE html><html><head>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Saved</title>"
    "<style>body{font-family:sans-serif;text-align:center;padding:60px 20px}h2{color:#4CAF50}</style>"
    "</head><body><h2>Credentials Saved</h2><p>Device is restarting...</p></body></html>";

/**
 * @brief Decode a URL-encoded string in place.
 *
 * Converts percent-encoded characters (%XX) and '+' (space) back to their
 * original characters.
 *
 * @param[in]  src     URL-encoded source string.
 * @param[out] dst     Destination buffer for decoded output.
 * @param[in]  dst_len Size of the destination buffer.
 * @return Number of characters written to dst (excluding null terminator).
 */
static int url_decode(const char *src, char *dst, size_t dst_len)
{
    size_t si = 0, di = 0;
    while (src[si] && di < dst_len - 1) {
        if (src[si] == '%' && src[si+1] && src[si+2]) {
            char hex[3] = { src[si+1], src[si+2], 0 };
            dst[di++] = (char)strtol(hex, NULL, 16);
            si += 3;
        } else if (src[si] == '+') {
            dst[di++] = ' ';
            si++;
        } else {
            dst[di++] = src[si++];
        }
    }
    dst[di] = '\0';
    return (int)di;
}

/**
 * @brief Extract a named field value from a URL-encoded form body.
 *
 * Searches for "key=value" pairs separated by '&' and URL-decodes the result.
 *
 * @param[in]  body    URL-encoded POST body string.
 * @param[in]  key     Field name to search for.
 * @param[out] out     Buffer to receive the decoded field value.
 * @param[in]  out_len Size of the output buffer.
 * @return true if the field was found and extracted, false otherwise.
 */
static bool extract_form_field(const char *body, const char *key, char *out, size_t out_len)
{
    size_t klen = strlen(key);
    const char *p = body;
    while ((p = strstr(p, key)) != NULL) {
        if (p != body && *(p-1) != '&') { p += klen; continue; }
        if (p[klen] != '=') { p += klen; continue; }
        p += klen + 1;
        const char *end = strchr(p, '&');
        size_t vlen = end ? (size_t)(end - p) : strlen(p);
        char encoded[128] = {0};
        if (vlen >= sizeof(encoded)) vlen = sizeof(encoded) - 1;
        memcpy(encoded, p, vlen);
        encoded[vlen] = '\0';
        url_decode(encoded, out, out_len);
        return true;
    }
    return false;
}

/**
 * @brief HTTP GET handler for "/" — serves the WiFi provisioning HTML form.
 *
 * @param[in] req HTTP request handle.
 * @return ESP_OK on success.
 */
static esp_err_t root_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, PROVISIONING_HTML, HTTPD_RESP_USE_STRLEN);
}

/**
 * @brief HTTP POST handler for "/save" — receives WiFi credentials and reboots.
 *
 * Parses the URL-encoded form body for "ssid" and "password" fields,
 * saves them to NVS via set_wifi_credentials_manually(), sends a
 * confirmation page, and restarts the ESP32 after 1 second.
 *
 * @param[in] req HTTP request handle.
 * @return ESP_OK on success, ESP_FAIL on invalid input or NVS error.
 */
static esp_err_t save_post_handler(httpd_req_t *req)
{
    char buf[256] = {0};
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Empty body");
        return ESP_FAIL;
    }
    buf[ret] = '\0';

    char ssid[32] = {0};
    char password[64] = {0};

    if (!extract_form_field(buf, "ssid", ssid, sizeof(ssid)) || strlen(ssid) == 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SSID is required");
        return ESP_FAIL;
    }
    extract_form_field(buf, "password", password, sizeof(password));

    esp_err_t err = set_wifi_credentials_manually(ssid, password);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to save");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, PROVISIONING_OK_HTML, HTTPD_RESP_USE_STRLEN);

    ESP_LOGI(TAG, "Credentials saved — restarting in 1s");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

/**
 * @brief Catch-all HTTP GET handler — redirects all unknown URIs to the root.
 *
 * Returns a 302 redirect to http://192.168.4.1/ to implement captive portal
 * behavior on mobile/desktop clients.
 *
 * @param[in] req HTTP request handle.
 * @return ESP_OK.
 */
static esp_err_t redirect_handler(httpd_req_t *req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
    return httpd_resp_send(req, NULL, 0);
}

/**
 * @brief Start the captive portal HTTP server for WiFi provisioning.
 *
 * Registers three URI handlers:
 * - GET  "/"     — provisioning form
 * - POST "/save" — credential submission
 * - GET  "/*"    — catch-all redirect to "/"
 */
static void start_provisioning_httpd(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;

    if (httpd_start(&s_httpd, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start provisioning HTTP server");
        return;
    }

    static const httpd_uri_t root = {
        .uri = "/", .method = HTTP_GET, .handler = root_get_handler };
    static const httpd_uri_t save = {
        .uri = "/save", .method = HTTP_POST, .handler = save_post_handler };
    static const httpd_uri_t catchall = {
        .uri = "/*", .method = HTTP_GET, .handler = redirect_handler };

    httpd_register_uri_handler(s_httpd, &root);
    httpd_register_uri_handler(s_httpd, &save);
    httpd_register_uri_handler(s_httpd, &catchall);

    ESP_LOGI(TAG, "Provisioning server started at http://192.168.4.1/");
}

/**
 * @brief Initialize WiFi in AP mode for first-time provisioning.
 *
 * Creates an open AP named "ESP32_Setup" on channel 1 and starts
 * the captive portal HTTP server.
 */
static void wifi_init_ap(void)
{
    esp_netif_create_default_wifi_ap();

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = "ESP32_Setup",
            .ssid_len = 11,
            .channel = 1,
            .max_connection = 4,
            .authmode = WIFI_AUTH_OPEN,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi AP started: ESP32_Setup — connect and open 192.168.4.1");

    start_provisioning_httpd();
}

/**
 * @brief Create the WiFi reconnection FreeRTOS task if not already running.
 *
 * The task periodically calls esp_wifi_connect() until the connection
 * is re-established.
 */
static void start_wifi_reconnect_task(void)
{
    if (wifi_reconnect_task_handle == NULL) {
        wifi_reconnect_enabled = true;
        xTaskCreate(wifi_reconnect_task, "wifi_reconnect", 2048, NULL, 
                   RECONNECT_TASK_PRIORITY, &wifi_reconnect_task_handle);
        ESP_LOGI(TAG, "WiFi reconnect task created");
    }
}

/**
 * @brief Stop and delete the WiFi reconnection task.
 */
static void stop_wifi_reconnect_task(void)
{
    wifi_reconnect_enabled = false;
    if (wifi_reconnect_task_handle != NULL) {
        vTaskDelete(wifi_reconnect_task_handle);
        wifi_reconnect_task_handle = NULL;
        ESP_LOGI(TAG, "WiFi reconnect task stopped");
    }
}

/**
 * @brief FreeRTOS task that periodically attempts WiFi reconnection.
 *
 * Runs in a loop calling esp_wifi_connect() every RECONNECT_INTERVAL_MS
 * while wifi_reconnect_enabled is true and wifi_connected is false.
 *
 * @param[in] pvParameters Unused.
 */
static void wifi_reconnect_task(void *pvParameters)
{
    ESP_LOGI(TAG, "WiFi reconnect task started");

    while (wifi_reconnect_enabled) {
        if (!wifi_connected) {
            ESP_LOGI(TAG, "WiFi disconnected. Attempting to reconnect...");
            esp_wifi_connect();
        }
        
        vTaskDelay(RECONNECT_INTERVAL_MS / portTICK_PERIOD_MS);
    }
    
    ESP_LOGI(TAG, "WiFi reconnect task stopped");
    vTaskDelete(NULL);
}

/**
 * @brief Unified WiFi/IP event handler.
 *
 * Handles three events:
 * - WIFI_EVENT_STA_DISCONNECTED: marks WiFi as disconnected and starts
 *   the reconnect task.
 * - WIFI_EVENT_STA_START: initiates the first connection attempt.
 * - IP_EVENT_STA_GOT_IP: logs the assigned IP, stops the reconnect task,
 *   sets WIFI_CONNECTED_BIT, starts mDNS, and launches the MQTT client.
 *
 * @param[in] arg        Unused user argument.
 * @param[in] event_base WIFI_EVENT or IP_EVENT.
 * @param[in] event_id   Specific event within the base.
 * @param[in] event_data Event-specific data pointer.
 */
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_connected = false;
        ESP_LOGI(TAG, "WiFi disconnected. Starting reconnection task...");
        start_wifi_reconnect_task();
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
        ESP_LOGI(TAG, "Station started, attempting to connect...");
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        wifi_connected = true;
        
        stop_wifi_reconnect_task();
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        start_mdns_service();
        ESP_LOGI(TAG, "Starting MQTT client...");
        mqtt_app_start();
    }
}

esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READONLY, &my_handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }

    size_t required_size = ssid_len;
    err = nvs_get_str(my_handle, "ssid", ssid, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting SSID: %s", esp_err_to_name(err));
        return err;
    }

    required_size = password_len;
    err = nvs_get_str(my_handle, "password", password, &required_size);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        ESP_LOGE(TAG, "Error getting password: %s", esp_err_to_name(err));
        return err;
    }

    nvs_close(my_handle);
    ESP_LOGI(TAG, "Loaded Wi-Fi credentials: SSID='%s'", ssid);
    return ESP_OK;
}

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

esp_err_t clear_wifi_credentials(void)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &my_handle);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    
    nvs_erase_key(my_handle, "ssid");
    nvs_erase_key(my_handle, "password");
    
    err = nvs_commit(my_handle);
    nvs_close(my_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi credentials cleared from NVS");
    }
    
    return err;
}

esp_err_t set_wifi_credentials_manually(const char* ssid, const char* password)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &my_handle);
    
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle: %s", esp_err_to_name(err));
        return err;
    }
    
    err = nvs_set_str(my_handle, "ssid", ssid);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_set_str(my_handle, "password", password);
    if (err != ESP_OK) {
        nvs_close(my_handle);
        return err;
    }
    
    err = nvs_commit(my_handle);
    nvs_close(my_handle);
    
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "WiFi credentials saved: SSID='%s'", ssid);
    }
    
    return err;
}

void start_mdns_service(void)
{
    if (mdns_initialized) {
        return;
    }
    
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

/**
 * @brief Initialize WiFi in STA mode using NVS-stored credentials.
 *
 * Loads SSID and password from NVS, configures the WiFi driver, starts
 * connection, and waits up to 15 seconds for WIFI_CONNECTED_BIT or
 * WIFI_FAIL_BIT.
 */
static void wifi_init_sta(void)
{
    ESP_LOGI(TAG, "Initializing Wi-Fi Station mode");
    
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
        
        ESP_LOGI(TAG, "WiFi started in STA mode, connecting to %s", ssid);
        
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
        ESP_LOGE(TAG, "No WiFi credentials found in NVS");
    }
}
/**
 * @brief Initialize WiFi at starting.
 *
 * Initialize wifi and check if there are credentials stored in NVS. If yes, start STA mode, else start AP mode for provisioning.
 * If STA mode is started, it will attempt to connect to the AP using the stored credentials. If the connection fails, it will start a reconnect task to periodically attempt reconnection.
 * If AP mode is started, it will create an open AP and start a captive portal HTTP server.
 */
void wifi_init(void)
{
    ESP_LOGI(TAG, "Initializing WiFi...");
    
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGI(TAG, "Erasing NVS and reinitializing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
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

    s_wifi_event_group = xEventGroupCreate();

    if (has_wifi_credentials()) {
        ESP_LOGI(TAG, "Wi-Fi credentials found, starting STA mode");
        wifi_init_sta();
    } else {
        ESP_LOGW(TAG, "No Wi-Fi credentials found in NVS — starting AP provisioning");
        wifi_init_ap();
    }
}