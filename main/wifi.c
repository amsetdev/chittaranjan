
#include <string.h>
#include <stdio.h>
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
#include "inttypes.h"
#include "driver/gpio.h"
#include "freertos/semphr.h"
// #include "modbus.h"
#include "mqtt.h"
#include "modbus.h"
#include "wifi.h"
#include "cJSON.h"
#include "json.h"
#include "sd_card.h"
#include "esp_heap_caps.h"
#include "esp_task_wdt.h"
#include "sd_card.h"
#include "rtc_ds3231.h"
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project

#define EXAMPLE_ESP_WIFI_SSID CONFIG_ESP_WIFI_SSID
#define EXAMPLE_ESP_WIFI_PASS CONFIG_ESP_WIFI_PASSWORD
#define EXAMPLE_ESP_WIFI_CHANNEL 1
#define EXAMPLE_MAX_STA_CONN 4
#define EXAMPLE_ESP_MAXIMUM_RETRY 7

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
// Declare the task handle for the NVS task
TaskHandle_t nvs_task_handle = NULL;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1
#define INTERRUPT_PIN        33
static const char *TAG = "wifi_sta";
static const char *TAG_F = "wifi_ap_http";
static int s_retry_num = 0;
bool button_state = false;
volatile bool is_wifi = false;
volatile int waiting_time = 5;
// TaskHandle_t xTaskHandle = NULL; // Global variable to hold the task handle
uint32_t last_interrupt_time = 0;  // Timestamp for debouncing (in ticks)
/* FreeRTOS event group to signal when we are connected*/
// static EventGroupHandle_t s_wifi_event_group;
EventGroupHandle_t s_wifi_event_group;  // Ensure the `static` keyword is removed consistently across files.
volatile int32_t time_interval = 5;
#define BUTTON_GPIO    GPIO_NUM_0  // Change this to your button pin
TaskHandle_t xSentToSdTaskHandle = NULL;
// #define MIN(a, b) (((a) < (b)) ? (a) : (b))
// #define CONFIG_HTTPD_MAX_REQ_HDR_LEN 1024n
unsigned visitor_count = 0; // Static or global variable

// HTML form to collect SSID and password
const char *form_html = "<!DOCTYPE html>\
<html>\
<body>\
  <h2>Enter WiFi Credentials</h2>\
  <form action=\"/submit\" method=\"post\">\
    SSID:<br>\
    <input type=\"text\" name=\"ssid\"><br>\
    Password:<br>\
    <input type=\"password\" name=\"password\"><br><br>\
    Time log:<br>\
    <input type=\"number\" name=\"time_interval\"><br><br>\
    <input type=\"submit\" value=\"Submit\">\
  </form>\
</body>\
</html>";
void nvs_task(void *arg);
void start_webserver(void);
static int count = 0;
static bool is_task_running = false;
void sent_to_sd(){
        ESP_LOGI(TAG, "Entered in sent to sd");
        struct tm timeinfo = getClock();
        int minutes = timeinfo.tm_min;
        int seconds = timeinfo.tm_sec;
        // float temp = master_read_holding_register_float_test(74);
        // printf("temp data is %f \n",temp);

        if (is_fault || (minutes % time_interval == 0 && seconds == 0)) {
            printf("Time interval: %" PRIu32 "\n", time_interval);
            printf("is_fault %d\n", is_fault);
            if (!is_wifi || !is_connected)
            {   
                printf("In wifi not connected\n");
                printf("count %d\n", count);
                count++;
                char *telemetry_data = telemetry_json(timeinfo);
                char *attribute_data = attribute_json(timeinfo);
                esp_err_t err = append_json_to_file("/sdcard/data.json", telemetry_data, "telemetry");
                if (err != ESP_OK)
                {
                    printf("Error appending data to SD card\r\n");
                }
                free(telemetry_data); // Free the allocated memory
                err = append_json_to_file("/sdcard/data.json", attribute_data, "attribute");
                if (err != ESP_OK)
                {
                    printf("Error appending data to SD card\r\n");
                }
                free(attribute_data); // Free the allocated memory
                printf("Data appended and count %d\n", count);
            }
        }
}
// void sent_to_sd_task(void *arg)
// {
//     while(1){
//          sent_to_sd();  // Perform SD card operations here
//     }
// }
void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED)
    {
        wifi_event_ap_staconnected_t *event = (wifi_event_ap_staconnected_t *)event_data;
        ESP_LOGI(TAG, "Station " MACSTR " joined, AID=%d",
                 MAC2STR(event->mac), event->aid);
        // Wi-Fi connected, delete the check_wifi_connection_task if it's running 
    }
    
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STADISCONNECTED)
    {
        wifi_event_ap_stadisconnected_t *event = (wifi_event_ap_stadisconnected_t *)event_data;
        ESP_LOGI(TAG, "Station " MACSTR " left, AID=%d, reason:%d",
                 MAC2STR(event->mac), event->aid, event->reason);
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY)
        {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI("sta....", "retry to connect to the AP");
            // vTaskDelay(pdMS_TO_TICKS(4000)); // Delay between retries (10 seconds)
        }
        else
        {
            esp_restart(); // This is the built-in function to restart the ESP32
            // ESP_LOGI(TAG, "Failed to connect, restarting Wi-Fi");
            esp_wifi_disconnect(); // Disconnect before retrying
            esp_wifi_connect();    // Attempt to reconnect
            s_retry_num = 0; // Reset the retry count if needed
        }
        // ESP_LOGI(TAG, "is_wifi: %d", is_wifi);
        // if(is_wifi == false && !is_task_running )
        // {
        //     is_task_running = true;
            // xTaskCreate(sent_to_sd_task, "sent_to_sd_task", 5120, NULL, 15, &xSentToSdTaskHandle);
            // ESP_LOGI(TAG, "Task created");
            // vTaskDelay(pdMS_TO_TICKS(250));
        // }
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
        ESP_LOGI("sta connection ...", "Station started");
        start_webserver(); // Ensure the server is started in STA mode as well
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI("Tag _ sta ...", "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        // ESP_LOGI(TAG, "s_retry_num: %d", s_retry_num);
        // if (xSentToSdTaskHandle != NULL)
        // {
        //     vTaskDelete(xSentToSdTaskHandle);  // Delete the specific task
        //     is_task_running = false;           // Reset task running status
        //     xSentToSdTaskHandle = NULL;        // Clear the task handle
        // }
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        is_wifi = true;  // Wi-Fi connected successfully
    }
}
void check_heap_integrity() {
    if (!heap_caps_check_integrity_all(true)) {
        ESP_LOGE("HEAP_CHECK", "Heap corruption detected!");
    } else {
        ESP_LOGI("HEAP_CHECK", "Heap integrity verified.");
    }
}
// static void IRAM_ATTR gpio_isr_handler(void *arg) {
//     uint32_t current_time = xTaskGetTickCountFromISR();

//     if ((current_time - last_interrupt_time) > (3000 / portTICK_PERIOD_MS)) {
//         // BaseType_t xHigherPriorityTaskWoken = pdFALSE;
//         // vTaskNotifyGiveFromISR(nvs_task_handle, &xHigherPriorityTaskWoken);
//         // last_interrupt_time = current_time;

//         // // Request context switch if a higher-priority task is woken
//         // portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
//             // Create the NVS task
//         // xTaskCreate(nvs_task, "NVS Task", 2048, NULL, 10, &nvs_task_handle);
//     }
// }

// void got_ip_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
// {
//     printf("got ip event handler started ..................\n");
//     ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
//     ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
// }
// Handle HTTP GET request to serve the form
esp_err_t form_get_handler(httpd_req_t *req)
{
    httpd_resp_send(req, form_html, strlen(form_html));
    return ESP_OK;
}

void wifi_init_sta(char ssid[], char password[])
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    // ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
            .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
            .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
        },
    };

    // Copy the SSID and password into the wifi_config structure
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);

    // Ensure null-termination of strings
    wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
    wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE,
                                           pdFALSE,
                                           portMAX_DELAY);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT)
    {
        ESP_LOGI(TAG, "connected to sta SSID:%s password:%s",
                 ssid, password);
    }
    else if (bits & WIFI_FAIL_BIT)
    {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 ssid, password);
    }
    else
    {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
}
void wifi_init_sta_poweroff(char ssid[], char password[])
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {

            .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
            .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
            .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
        },
    };

    // Copy the SSID and password into the wifi_config structure
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);

    // Ensure null-termination of strings
    wifi_config.sta.ssid[sizeof(wifi_config.sta.ssid) - 1] = '\0';
    wifi_config.sta.password[sizeof(wifi_config.sta.password) - 1] = '\0';
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE,
                                           pdFALSE,
                                           portMAX_DELAY);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT)
    {
        ESP_LOGI(TAG, "connected to ap SSID:%s password:%s",
                 ssid, password);
    }
    else if (bits & WIFI_FAIL_BIT)
    {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 ssid, password);
    }
    else
    {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
}

// Function to save Wi-Fi credentials to NVS
static esp_err_t save_wifi_credentials(const char *ssid, const char *password,int waiting_time)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);

    if (err == ESP_OK)
    {
        nvs_set_str(nvs_handle, "ssid", ssid);
        nvs_set_str(nvs_handle, "password", password);
        nvs_set_i32(nvs_handle, "time_interval", waiting_time);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG_F, "Wi-Fi credentials saved to NVS");
        return ESP_OK;
    }
    else
    {
        ESP_LOGE(TAG_F, "Failed to open NVS for writing");
        return ESP_FAIL;
    }
}
// Function to load Wi-Fi credentials from NVS
static esp_err_t load_wifi_credentials(char *ssid, size_t ssid_len, char *password, size_t password_len , int32_t tm_ctr)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("wifi_creds", NVS_READWRITE, &nvs_handle);

    if (err == ESP_OK)
    {
        err = nvs_get_str(nvs_handle, "ssid", ssid, &ssid_len);
        if (err == ESP_OK)
        {
            err = nvs_get_str(nvs_handle, "password", password, &password_len);
            if(err == ESP_OK)
            {
                err = nvs_get_i32(nvs_handle, "time_interval", &tm_ctr);
                if (err == ESP_OK)
                     {
                        ESP_LOGI(TAG_F, "Loaded SSID: %s", ssid);
                        ESP_LOGI(TAG_F, "Loaded Password: %s", password);
                        ESP_LOGI(TAG_F, "Loaded time_interval: %" PRIu32 "\n", tm_ctr);
                        time_interval = tm_ctr;
                        nvs_close(nvs_handle);
                        return ESP_OK;
                     }
                        else
                        {
                            ESP_LOGE(TAG_F, "Failed to load time_interval");
                            ESP_LOGE(TAG_F, "error code %d and error is %s", err, esp_err_to_name(err));
                            nvs_close(nvs_handle);
                            return ESP_FAIL;
                        }
            }
            else
            {
                ESP_LOGE(TAG_F, "Failed to load password");
                ESP_LOGE(TAG_F, "error code %d and error is %s", err, esp_err_to_name(err));
                nvs_close(nvs_handle);
                return ESP_FAIL;
            }
            
        }else{
            ESP_LOGE(TAG_F, "Failed to load NVS data ssid");
            ESP_LOGE(TAG_F, "error code %d and error is %s", err, esp_err_to_name(err));
            nvs_close(nvs_handle);
            return ESP_FAIL;
        }
        nvs_close(nvs_handle);
        return ESP_FAIL;
    }
    else
    {
        ESP_LOGE(TAG_F, "Failed to open NVS for reading");
        return ESP_FAIL;
    }
}
// Function to decode URL-encoded data
void url_decode(char *str) {
    char *src = str, *dest = str;
    while (*src) {
        if (*src == '+') {
            *dest = ' '; // Replace '+' with a space
        } else if (*src == '%' && src[1] && src[2]) {
            // Convert %xy to the corresponding character
            char hex[3] = {src[1], src[2], '\0'};
            *dest = (char)strtol(hex, NULL, 16);
            src += 2; // Skip the next two characters
        } else {
            *dest = *src;
        }
        src++;
        dest++;
    }
    *dest = '\0';
}
static esp_err_t form_post_handler(httpd_req_t *req)
{
    /* Log total visitors (optional, not critical to the main logic) */
    printf("post handler started ..................\n");
    unsigned *visitors = (unsigned *)req->user_ctx;
    if (visitors != NULL)
    {
        ESP_LOGI(TAG_F, "/submit visitor count = %d", ++(*visitors));
    }
    else
    {
        ESP_LOGE(TAG_F, "visitors pointer is NULL");
    }

    char buf[200];                         // Buffer to store incoming request data
    int ret, remaining = req->content_len; // Length of the incoming content

    /* Read data received in the request */
    while (remaining > 0)
    {
        if ((ret = httpd_req_recv(req, buf, MIN(remaining, sizeof(buf)))) <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                httpd_resp_send_408(req); // If time interval out, respond with 408 error
            }
            return ESP_FAIL;
        }
        remaining -= ret;
        buf[ret] = '\0'; // Null-terminate the buffer
    }
    url_decode(buf); // Decode the URL-encoded data

    /* Variables to hold the SSID and password */
    char ssid[32] = {0}, password[64] = {0}; int waiting_time = 5;

    /* Parse the SSID and password from the received data */
    sscanf(buf, "ssid=%[^&]&password=%[^&]&time_interval=%d", ssid, password, &waiting_time);

    /* Log the received SSID and password for debugging */
    ESP_LOGI(TAG_F, "Received SSID: %s", ssid);
    ESP_LOGI(TAG_F, "Received Password: %s", password); 
    ESP_LOGI(TAG_F, "Received time_interval: %d", waiting_time);

    /* Save Wi-Fi credentials to NVS */
    save_wifi_credentials(ssid, password, waiting_time);

    wifi_init_sta(ssid, password);

    const char *resp = "Wi-Fi credentials received and attempting to connect";
    httpd_resp_send(req, resp, strlen(resp));

    return ESP_OK;
}

// Set up HTTP server
void start_webserver(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    // Modify the HTTP server configuration to increase limits

    config.max_uri_handlers = 1024; // Increase URI length (default is 512)
    // config.max_req_handlers = 1024;  // Increase request header length (default is 512)
    config.max_resp_headers = 1024; // Increase response header length (default is 512)
    config.stack_size = 8192;       // Adjust stack size if necessary

    // Increase HTTP request header size
    config.lru_purge_enable = true; // Enable purging of least recently used connections if memory is tight

    // Start the HTTP server
    if (httpd_start(&server, &config) == ESP_OK)
    {
        // Set up the route to serve the form (GET request)
        httpd_uri_t form_get_uri = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = form_get_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &form_get_uri);

        // Set up the route to handle form submission (POST request)
        httpd_uri_t form_post_uri = {
            .uri = "/submit",
            .method = HTTP_POST,
            .handler = form_post_handler,
            .user_ctx = NULL};
        httpd_register_uri_handler(server, &form_post_uri);
    }
}

void wifi_init_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = EXAMPLE_ESP_WIFI_SSID,
            .ssid_len = strlen(EXAMPLE_ESP_WIFI_SSID),
            .channel = EXAMPLE_ESP_WIFI_CHANNEL,
            .password = EXAMPLE_ESP_WIFI_PASS,
            .max_connection = EXAMPLE_MAX_STA_CONN,
#ifdef CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT
            .authmode = WIFI_AUTH_WPA3_PSK,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
#else /* CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT */
            .authmode = WIFI_AUTH_WPA2_PSK,
#endif
            .pmf_cfg = {
                .required = true,
            },
        },
    };
    if (strlen(EXAMPLE_ESP_WIFI_PASS) == 0)
    {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_softap finished. SSID:%s password:%s channel:%d",
             EXAMPLE_ESP_WIFI_SSID, EXAMPLE_ESP_WIFI_PASS, EXAMPLE_ESP_WIFI_CHANNEL);
}

// Function to check if this is the first boot after a flash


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


void start_mdns_service(void) {
    // Initialize mDNS
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set("esp32"));
    ESP_ERROR_CHECK(mdns_instance_name_set("ESP32 Web Server"));

    // Add an HTTP service
    ESP_ERROR_CHECK(mdns_service_add("ESP32 Web Server", "_http", "_tcp", 80, NULL, 0));

    ESP_LOGI("mDNS", "mDNS started with hostname: esp32.local");
}

void nvs_task(void *arg) {
    // Wait for notification
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    // Erase NVS flash
    ESP_LOGI("NVS Task", "Erasing NVS flash...");
    esp_err_t erase_ret = nvs_flash_erase();
    if (erase_ret == ESP_OK) {
        ESP_LOGI("NVS Task", "NVS flash erased successfully.");
    } else {
        ESP_LOGE("NVS Task", "Failed to erase NVS flash: %s", esp_err_to_name(erase_ret));
        vTaskDelete(NULL); // Delete the task if erase fails
        return;
    }

    // Initialize NVS flash
    ESP_LOGI("NVS Task", "Initializing NVS flash...");
    esp_err_t init_ret = nvs_flash_init();
    if (init_ret == ESP_OK) {
        ESP_LOGI("NVS Task", "NVS flash initialized successfully.");
    } else {
        ESP_LOGE("NVS Task", "Failed to initialize NVS flash: %s", esp_err_to_name(init_ret));
    }

    // Task is complete; delete it
    vTaskDelete(NULL);
}


// Function to initialize NVS and Wi-Fi
void wifi_init()
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_LOGI(TAG_F, "New flash detected, erasing and restarting...");
        nvs_flash_init();
    }else if (ret == ESP_OK)
    {
        ESP_LOGI(TAG_F, "Not a new flash, Wi-Fi credentials are intact.");
    }
    ESP_ERROR_CHECK(ret);
    check_heap_integrity(); // Initial check
    // Configure GPIO pin
    // gpio_reset_pin(INTERRUPT_PIN);
    // gpio_set_direction(INTERRUPT_PIN, GPIO_MODE_INPUT);
    // gpio_set_pull_mode(INTERRUPT_PIN, GPIO_PULLUP_ONLY);
    // gpio_set_intr_type(INTERRUPT_PIN, GPIO_INTR_POSEDGE);

    // // Install ISR service and add the interrupt handler
    // gpio_install_isr_service(0);
    // gpio_isr_handler_add(INTERRUPT_PIN, gpio_isr_handler, NULL);

    // // Enable interrupt on the pin
    // gpio_intr_enable(INTERRUPT_PIN);

    char ssid[70] = {0};
    char password[70] = {0};
    int32_t tm_ctr = 5;
    // Load Wi-Fi credentials from NVS
    if (load_wifi_credentials(ssid, sizeof(ssid), password, sizeof(password), tm_ctr) == ESP_OK)
    {
        // If credentials exist, connect in STA mode
        wifi_init_sta_poweroff(ssid, password);
        // Start the mDNS service
        start_mdns_service();
        mqtt_app_start();
    }
    else
    {
        wifi_init_softap();
        // Start the web server to serve the HTML form
        start_webserver();
    }
}