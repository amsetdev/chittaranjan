#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_wifi.h"
#include "esp_crt_bundle.h"
#include "esp_tls.h"
#include "rtc_ds3231.h"
#include "mqtt.h"
#include "log_server.h"
#include "wifi.h"

int ets_printf(const char *fmt, ...);

static const char *TAG = "Drive_Logger";
#define DEVICE_ID "SIR68b29"

#define GOOGLE_SCRIPT_URL "https://script.google.com/macros/s/AKfycbxvcQLH6a9cNV5TXhL155ofyY7jTOq6lZiFGjB_ZykO2B2XG8WpTWjhHrqc8fJQt2pUCw/exec"

#define LOG_QUEUE_SIZE 50           // Increased for both errors and warnings
#define LOG_LINE_MAX   256
#define TARGET_LOG_COUNT 10         // Collect exactly 10 logs then upload
#define MAX_BUFFER_SIZE 16384       // Increased for more logs
#define INACTIVITY_TIMEOUT_MS 5000  // 5 seconds timeout

typedef struct {
    char line[LOG_LINE_MAX];
    bool is_error;                 // true for error, false for warning
} log_item_t;

// Simple dynamic buffer for logs
typedef struct {
    char *buffer;   
    int log_count;    
    size_t buffer_size; 
    size_t position; 
    bool is_collecting;   
    bool upload_in_progress;
    bool upload_successful;
    TickType_t last_log_time; // Track time of last log received
} log_buffer_t;

// Global variables
static QueueHandle_t log_queue = NULL;
static SemaphoreHandle_t buffer_mutex = NULL;
static vprintf_like_t original_vprintf = NULL;
static volatile bool logger_active = false;
static volatile bool task_running = false;
static TaskHandle_t log_task_handle = NULL;
static char log_buffer[LOG_LINE_MAX];
static log_buffer_t current_buffer;

// Statistics
static uint32_t total_logs_captured = 0;
static uint32_t total_errors_captured = 0;
static uint32_t total_warnings_captured = 0;
static uint32_t total_logs_uploaded = 0;
static uint32_t upload_failures = 0;

static bool upload_success_detected = false;
static char http_response[256] = {0};

esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch(evt->event_id) {
        case HTTP_EVENT_ERROR:
            ESP_LOGD(TAG, "HTTP_EVENT_ERROR");
            upload_success_detected = false;
            break;
            
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGD(TAG, "Connected to server");
            upload_success_detected = false;
            break;
            
        case HTTP_EVENT_HEADER_SENT:
            ESP_LOGD(TAG, "Headers sent");
            break;
            
        case HTTP_EVENT_ON_HEADER:
            ESP_LOGD(TAG, "Header: %s: %s", evt->header_key, evt->header_value);
            break;
            
        case HTTP_EVENT_ON_DATA:
            ESP_LOGD(TAG, "Received %d bytes", evt->data_len);
            
            // Capture response for debugging
            if (evt->data_len > 0 && evt->data_len < sizeof(http_response) - 1) {
                memset(http_response, 0, sizeof(http_response));
                memcpy(http_response, evt->data, evt->data_len);
                http_response[evt->data_len] = '\0';
                ESP_LOGI(TAG, "Response: %s", http_response);
                
                // Check for success indicators in response
                if (strstr(http_response, "success") != NULL || 
                    strstr(http_response, "Success") != NULL ||
                    strstr(http_response, "File created") != NULL ||
                    strstr(http_response, "200") != NULL) {
                    upload_success_detected = true;
                    ESP_LOGI(TAG, " Success detected in response!");
                }
            }
            break;
            
        case HTTP_EVENT_ON_FINISH:
            ESP_LOGD(TAG, "HTTP_EVENT_ON_FINISH");
            break;
            
        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGD(TAG, "Disconnected");
            break;
            
        default:
            break;
    }
    return ESP_OK;
}

static void remove_ansi_codes(const char *input, char *output, size_t output_size)
{
    size_t out_idx = 0;
    size_t in_idx = 0;
    
    while (input[in_idx] && out_idx < output_size - 1) {
        if (input[in_idx] == '\033') {
            while (input[in_idx] && input[in_idx] != 'm') {
                in_idx++;
            }
            if (input[in_idx] == 'm') {
                in_idx++;
            }
        } else {
            output[out_idx++] = input[in_idx++];
        }
    }
    output[out_idx] = '\0';
}

// Check if log is error (E) or warning (W)
static int get_log_type(const char *line)
{
    if (!line || strlen(line) < 5) {
        return 0; // Neither error nor warning
    }
    
    // Check for plain text logs (no ANSI)
    if ((line[0] == 'E' && line[1] == ' ') ||
        (line[0] == 'e' && line[1] == ' ')) {
        return 1; // Error
    }
    
    if ((line[0] == 'W' && line[1] == ' ') ||
        (line[0] == 'w' && line[1] == ' ')) {
        return 2; // Warning
    }
    
    // Check for ANSI colored logs
    if (strstr(line, "\033[0;31mE") != NULL || 
        strstr(line, "\033[0;31me") != NULL ||
        strstr(line, "\033[0;91mE") != NULL ||
        strstr(line, "\033[0;91me") != NULL) {
        return 1; // Error (red)
    }
    
    if (strstr(line, "\033[0;33mW") != NULL || 
        strstr(line, "\033[0;33mw") != NULL ||
        strstr(line, "\033[0;93mW") != NULL ||
        strstr(line, "\033[0;93mw") != NULL) {
        return 2; // Warning (yellow/orange)
    }
    
    return 0; // Neither
}

static void extract_log_message(const char *line, char *tag_out, 
                                size_t tag_size, const char **msg_out, bool *is_error_out)
{
    static char clean_line[512];
    remove_ansi_codes(line, clean_line, sizeof(clean_line));
    
    strcpy(tag_out, "UNKNOWN");
    *msg_out = clean_line;
    *is_error_out = (get_log_type(line) == 1);
    
    // Find the closing parenthesis
    const char *paren_end = strchr(clean_line, ')');
    if (!paren_end) {
        return;
    }
    
    // Extract tag (after ") ")
    const char *tag_start = paren_end + 2;
    if (!tag_start) {
        return;
    }
    
    // Find the colon separating tag from message
    const char *colon = strchr(tag_start, ':');
    if (!colon) {
        return;
    }
    
    // Copy tag
    size_t tag_len = colon - tag_start;
    if (tag_len > 0 && tag_len < tag_size) {
        strncpy(tag_out, tag_start, tag_len);
        tag_out[tag_len] = '\0';
    }
    
    // Set message pointer (after ": ")
    *msg_out = colon + 2;
}

static char* url_encode(const char *str)
{
    if (!str) return NULL;
    
    size_t len = strlen(str);
    char *encoded = (char *)malloc(len * 3 + 1);
    if (!encoded) {
        ESP_LOGE(TAG, "Failed to allocate memory for URL encoding");
        return NULL;
    }
    
    int pos = 0;
    for (size_t i = 0; i < len; i++) {
        char c = str[i];
        
        if ((c >= 'A' && c <= 'Z') || 
            (c >= 'a' && c <= 'z') || 
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            encoded[pos++] = c;
        } 
        else if (c == ' ') {
            encoded[pos++] = '+';
        } 
        else {
            sprintf(&encoded[pos], "%%%02X", (unsigned char)c);
            pos += 3;
        }
    }
    encoded[pos] = '\0';
    
    return encoded;
}

static bool buffer_init(void)
{
    if (buffer_mutex == NULL) {
        buffer_mutex = xSemaphoreCreateMutex();
        if (!buffer_mutex) {
            ESP_LOGE(TAG, "Failed to create buffer mutex");
            return false;
        }
    }
    
    xSemaphoreTake(buffer_mutex, portMAX_DELAY);
    
    // Allocate initial buffer
    current_buffer.buffer_size = 4096;
    current_buffer.buffer = (char *)malloc(current_buffer.buffer_size);
    if (!current_buffer.buffer) {
        ESP_LOGE(TAG, "Failed to allocate buffer");
        xSemaphoreGive(buffer_mutex);
        return false;
    }
    
    // Initialize buffer state
    memset(current_buffer.buffer, 0, current_buffer.buffer_size);
    current_buffer.log_count = 0;
    current_buffer.position = 0;
    current_buffer.is_collecting = true;
    current_buffer.upload_in_progress = false;
    current_buffer.upload_successful = false;
    current_buffer.last_log_time = 0;
    
    // Add session header
    struct tm t = getClock();
    current_buffer.position = snprintf(current_buffer.buffer, 
                                     current_buffer.buffer_size,
                                     "============================================\n"
                                     "ESP32 LOGS (ERRORS & WARNINGS)\n"
                                     "Device ID: %s\n"
                                     "Start Time: %04d-%02d-%02d %02d:%02d:%02d\n"
                                     "============================================\n\n",
                                     DEVICE_ID,
                                     t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                                     t.tm_hour, t.tm_min, t.tm_sec);
    
    ESP_LOGI(TAG, "Buffer initialized. Ready to collect %d logs (errors & warnings).", 
             TARGET_LOG_COUNT);
    
    xSemaphoreGive(buffer_mutex);
    return true;
}

static bool buffer_add_log(const char *tag, const char *message, bool is_error)
{
    if (xSemaphoreTake(buffer_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return false;
    }
    
    // Don't add if we're not collecting
    if (!current_buffer.is_collecting || current_buffer.upload_in_progress) {
        xSemaphoreGive(buffer_mutex);
        return false;
    }
    
    // Check if we already have enough logs
    if (current_buffer.log_count >= TARGET_LOG_COUNT) {
        xSemaphoreGive(buffer_mutex);
        return false;
    }
    
    // Calculate needed space
    const char *type_str = is_error ? "[ERROR]" : "[WARNING]";
    int needed = snprintf(NULL, 0, "%s %s: %s\n", type_str, tag, message);
    
    // Resize buffer if needed
    if (current_buffer.position + needed + 1 >= current_buffer.buffer_size) {
        size_t new_size = current_buffer.buffer_size * 2;
        if (new_size > MAX_BUFFER_SIZE) {
            ESP_LOGE(TAG, "Buffer max size reached");
            xSemaphoreGive(buffer_mutex);
            return false;
        }
        
        char *new_buffer = (char *)realloc(current_buffer.buffer, new_size);
        if (!new_buffer) {
            ESP_LOGE(TAG, "Failed to resize buffer");
            xSemaphoreGive(buffer_mutex);
            return false;
        }
        
        current_buffer.buffer = new_buffer;
        current_buffer.buffer_size = new_size;
    }
    
    // Add log to buffer
    int written = snprintf(current_buffer.buffer + current_buffer.position,
                          current_buffer.buffer_size - current_buffer.position,
                          "%s %s: %s\n",
                          type_str, tag, message);
    
    if (written > 0) {
        current_buffer.position += written;
        current_buffer.log_count++;
        current_buffer.last_log_time = xTaskGetTickCount();
        
        // Update statistics
        if (is_error) {
            total_errors_captured++;
        } else {
            total_warnings_captured++;
        }
        
        ESP_LOGI(TAG, "Added %s log #%d to buffer (%s)", 
                is_error ? "ERROR" : "WARNING", 
                current_buffer.log_count, tag);
        
        // Check if we reached target count
        if (current_buffer.log_count >= TARGET_LOG_COUNT) {
            ESP_LOGI(TAG, " REACHED TARGET: %d logs collected!", current_buffer.log_count);
            current_buffer.is_collecting = false;
        }
    }
    
    xSemaphoreGive(buffer_mutex);
    return (written > 0);
}

static bool buffer_ready_for_upload(void)
{
    if (xSemaphoreTake(buffer_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return false;
    }
    
    bool ready = false;
    
    // Check if we have enough logs and not uploading
    if (current_buffer.log_count >= TARGET_LOG_COUNT && 
        !current_buffer.upload_in_progress &&
        !current_buffer.upload_successful) {
        ready = true;
    }
    // Check if we have at least 1 log and 5 seconds have passed since last log
    else if (current_buffer.log_count > 0 && 
             current_buffer.last_log_time > 0 &&
             !current_buffer.upload_in_progress &&
             !current_buffer.upload_successful) {
        TickType_t current_time = xTaskGetTickCount();
        TickType_t elapsed_ms = (current_time - current_buffer.last_log_time) * portTICK_PERIOD_MS;
        
        if (elapsed_ms >= INACTIVITY_TIMEOUT_MS) {
            ESP_LOGI(TAG, " 5 second timeout reached with %d logs, triggering upload", 
                    current_buffer.log_count);
            ready = true;
        }
    }
    
    xSemaphoreGive(buffer_mutex);
    return ready;
}

static bool buffer_start_upload(char **content_out, int *count_out)
{
    if (xSemaphoreTake(buffer_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }
    
    // Allow upload if we have at least 1 log
    if (current_buffer.log_count < 1 || 
        current_buffer.upload_in_progress ||
        current_buffer.upload_successful) {
        xSemaphoreGive(buffer_mutex);
        return false;
    }
    
    // Mark upload in progress
    current_buffer.upload_in_progress = true;
    
    // Create a copy of the buffer content
    *content_out = (char *)malloc(current_buffer.position + 1);
    if (!*content_out) {
        ESP_LOGE(TAG, "Failed to allocate content copy");
        current_buffer.upload_in_progress = false;
        xSemaphoreGive(buffer_mutex);
        return false;
    }
    
    memcpy(*content_out, current_buffer.buffer, current_buffer.position + 1);
    *count_out = current_buffer.log_count;
    
    ESP_LOGI(TAG, "Prepared %d logs for upload (%zu bytes)", 
            *count_out, current_buffer.position);
    
    xSemaphoreGive(buffer_mutex);
    return true;
}

// Mark upload as successful
static void buffer_mark_upload_successful(void)
{
    if (xSemaphoreTake(buffer_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }
    
    ESP_LOGI(TAG, " Marking upload as SUCCESSFUL");
    
    current_buffer.upload_in_progress = false;
    current_buffer.upload_successful = true;
    
    xSemaphoreGive(buffer_mutex);
}

// Complete reset after successful upload
static void buffer_complete_reset(void)
{
    if (xSemaphoreTake(buffer_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }
    
    ESP_LOGI(TAG, " PERFORMING COMPLETE BUFFER RESET");
    ESP_LOGI(TAG, "Before reset: count=%d", current_buffer.log_count);
    
    // COMPLETE CLEANUP
    memset(current_buffer.buffer, 0, current_buffer.buffer_size);
    current_buffer.log_count = 0;
    current_buffer.position = 0;
    current_buffer.upload_in_progress = false;
    current_buffer.upload_successful = false;
    current_buffer.is_collecting = true;
    current_buffer.last_log_time = 0;
    
    // Add fresh header for next batch
    struct tm t = getClock();
    current_buffer.position = snprintf(current_buffer.buffer, 
                                     current_buffer.buffer_size,
                                     "============================================\n"
                                     "ESP32 LOGS - NEW BATCH (ERRORS & WARNINGS)\n"
                                     "Device ID: %s\n"
                                     "Batch Start: %04d-%02d-%02d %02d:%02d:%02d\n"
                                     "============================================\n\n",
                                     DEVICE_ID,
                                     t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                                     t.tm_hour, t.tm_min, t.tm_sec);
    
    ESP_LOGI(TAG, " RESET COMPLETE: count=%d", current_buffer.log_count);
    
    xSemaphoreGive(buffer_mutex);
}

// Mark upload as failed
static void buffer_mark_upload_failed(void)
{
    if (xSemaphoreTake(buffer_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return;
    }
    
    current_buffer.upload_in_progress = false;
    current_buffer.upload_successful = false;
    
    ESP_LOGW(TAG, "Marking upload as FAILED");
    
    xSemaphoreGive(buffer_mutex);
}

static void buffer_destroy(void)
{
    if (xSemaphoreTake(buffer_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }
    
    if (current_buffer.buffer) {
        free(current_buffer.buffer);
        current_buffer.buffer = NULL;
    }
    
    current_buffer.buffer_size = 0;
    current_buffer.position = 0;
    current_buffer.log_count = 0;
    current_buffer.is_collecting = false;
    current_buffer.upload_in_progress = false;
    current_buffer.upload_successful = false;
    current_buffer.last_log_time = 0;
    
    xSemaphoreGive(buffer_mutex);
    
    if (buffer_mutex) {
        vSemaphoreDelete(buffer_mutex);
        buffer_mutex = NULL;
    }
}

static bool upload_logs_to_google_drive(const char *log_content, int log_count)
{
    EventBits_t bits = xEventGroupGetBits(s_wifi_event_group);
    if (!(bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGW(TAG, "WiFi not connected, skipping upload");
        return false;
    }
    
    if (!log_content || log_count == 0) {
        ESP_LOGW(TAG, "No logs to upload");
        return false;
    }
    
    bool success = false;
    char *encoded_filename = NULL;
    char *encoded_content = NULL;
    char *post_data = NULL;
    esp_http_client_handle_t client = NULL;
    
    // Reset success detection
    upload_success_detected = false;
    memset(http_response, 0, sizeof(http_response));
    
    // Generate filename with timestamp
    struct tm t = getClock();
    char filename[80];
    snprintf(filename, sizeof(filename), 
             "LOGS_%s_%04d%02d%02d_%02d%02d%02d.txt",
             DEVICE_ID,
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min, t.tm_sec);
    
    ESP_LOGI(TAG, " Uploading %d logs (Errors & Warnings) to: %s", log_count, filename);
    ESP_LOGI(TAG, "Content length: %zu bytes", strlen(log_content));
    
    // URL encode
    encoded_filename = url_encode(filename);
    encoded_content = url_encode(log_content);
    
    if (!encoded_filename || !encoded_content) {
        ESP_LOGE(TAG, "URL encoding failed");
        goto cleanup;
    }
    
    // Build POST data
    size_t post_len = strlen(encoded_filename) + strlen(encoded_content) + 50;
    post_data = (char *)malloc(post_len);
    if (!post_data) {
        ESP_LOGE(TAG, "Failed to allocate POST data");
        goto cleanup;
    }
    
   snprintf(post_data, post_len, "fileName=%s&fileContent=%s&device=%s&logCount=%d", 
         encoded_filename, encoded_content, DEVICE_ID, log_count);

    // Configure HTTP client
    esp_http_client_config_t config = {
        .url = GOOGLE_SCRIPT_URL,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 45000,
        .event_handler = http_event_handler,
        .buffer_size = 4096,
        .buffer_size_tx = 4096,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .keep_alive_enable = false,
        .is_async = false,
        .disable_auto_redirect = false,
    };
    
    client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        goto cleanup;
    }
    
    // Set headers
    esp_http_client_set_header(client, "Content-Type", "application/x-www-form-urlencoded");
    esp_http_client_set_header(client, "User-Agent", "ESP32-HTTP-Client");
    esp_http_client_set_post_field(client, post_data, strlen(post_data));
    
    // Perform upload with retry logic
    ESP_LOGI(TAG, "Sending to Google Drive...");
    
    int retry_count = 0;
    const int max_retries = 2;
    
    while (retry_count <= max_retries && !success) {
        esp_err_t err = esp_http_client_perform(client);

        if (err == ESP_OK) {
            int status = esp_http_client_get_status_code(client);
            ESP_LOGI(TAG, "Upload HTTP status: %d", status);
            if (status == 200 || status == 302) {
                ESP_LOGI(TAG, "Upload SUCCESS - Status: %d", status);
                success = true;
                total_logs_uploaded += log_count;
            } else {
                ESP_LOGW(TAG, "Upload failed - unexpected HTTP status: %d", status);
                upload_failures++;
            }
        } else {
            ESP_LOGE(TAG, "HTTP perform failed: %s (retry %d/%d)",
                     esp_err_to_name(err), retry_count + 1, max_retries + 1);
            upload_failures++;
            if (retry_count < max_retries) {
                vTaskDelay(pdMS_TO_TICKS(2000));
            }
        }

        retry_count++;
    }

cleanup:
    // Cleanup
    if (client) {
        esp_http_client_cleanup(client);
    }
    if (post_data) {
        free(post_data);
    }
    if (encoded_filename) {
        free(encoded_filename);
    }
    if (encoded_content) {
        free(encoded_content);
    }
    
    return success;
}

static int custom_vprintf(const char *fmt, va_list args)
{
    int len = original_vprintf ? original_vprintf(fmt, args) : 0;
    
    if (!logger_active || !log_queue) {
        return len;
    }
    
    int formatted_len = vsnprintf(log_buffer, sizeof(log_buffer), fmt, args);
    
    if (formatted_len > 0 && formatted_len < LOG_LINE_MAX) {
        int log_type = get_log_type(log_buffer);
        
        if (log_type == 1 || log_type == 2) {  // Error or Warning
            log_item_t item;
            strncpy(item.line, log_buffer, LOG_LINE_MAX - 1);
            item.line[LOG_LINE_MAX - 1] = '\0';
            item.is_error = (log_type == 1);  // true for error, false for warning
            
            if (xQueueSend(log_queue, &item, 0) == pdTRUE) {
                total_logs_captured++;
                ESP_LOGD(TAG, "Captured %s log", item.is_error ? "ERROR" : "WARNING");
            }
        }
    }
    
    return len;
}

static void log_upload_task(void *pvParameters)
{
    ESP_LOGI(TAG, " LOG upload task started (Errors & Warnings)");
    ESP_LOGI(TAG, "Strategy: Collect %d logs → Upload → Clean → Repeat", TARGET_LOG_COUNT);
    ESP_LOGI(TAG, "OR upload if no new logs for 5 seconds");
    
    task_running = true;
    
    // Initialize buffer
    if (!buffer_init()) {
        ESP_LOGE(TAG, "Failed to initialize buffer, stopping task");
        task_running = false;
        vTaskDelete(NULL);
        return;
    }
    
    log_item_t item;
    char tag[32];
    const char *msg;
    bool is_error;
    
    while (task_running) {
        // Collect logs
        if (xQueueReceive(log_queue, &item, pdMS_TO_TICKS(100)) == pdTRUE) {
            extract_log_message(item.line, tag, sizeof(tag), &msg, &is_error);
            
            // Skip our own logs to avoid recursion
            if (strcmp(tag, TAG) == 0) {
                continue;
            }
            
            buffer_add_log(tag, msg, is_error);
        }
        
        // Check if ready to upload
        if (buffer_ready_for_upload()) {
            ESP_LOGI(TAG, " READY FOR UPLOAD: %d logs collected", TARGET_LOG_COUNT);
            
            char *upload_content = NULL;
            int upload_count = 0;
            
            // Get buffer content for uploading
            if (buffer_start_upload(&upload_content, &upload_count)) {
                ESP_LOGI(TAG, " Starting upload of %d logs...", upload_count);
                
                // Perform upload
                bool upload_success = upload_logs_to_google_drive(upload_content, upload_count);
                
                if (upload_success) {
                    ESP_LOGI(TAG, " UPLOAD VERIFIED SUCCESSFUL!");
                    
                    // Mark as successful in buffer
                    buffer_mark_upload_successful();
                    
                    // Wait a moment to ensure everything is settled
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    
                    // COMPLETE CLEANUP
                    buffer_complete_reset();
                    
                    ESP_LOGI(TAG, " Ready for next %d logs", TARGET_LOG_COUNT);
                    ESP_LOGI(TAG, "Stats: Total=%" PRIu32 ", Errors=%" PRIu32 ", Warnings=%" PRIu32 ", Uploaded=%" PRIu32 ", Failed=%" PRIu32,
                            total_logs_captured, total_errors_captured, total_warnings_captured, 
                            total_logs_uploaded, upload_failures);
                } else {
                    ESP_LOGW(TAG, " Upload failed or not verified");
                    buffer_mark_upload_failed();
                    
                    // Wait longer before retry
                    vTaskDelay(pdMS_TO_TICKS(5000));
                }
                
                // ALWAYS free the upload content
                if (upload_content) {
                    free(upload_content);
                }
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    
    ESP_LOGI(TAG, "Log upload task exiting");
    
    // Cleanup
    buffer_destroy();
    
    log_task_handle = NULL;
    vTaskDelete(NULL);
}

void init_webhook(void)
{
    ESP_LOGI(TAG, " Initializing LOG uploader (Errors & Warnings)...");
    
    if (logger_active) {
        ESP_LOGW(TAG, "Already initialized");
        return;
    }
    
    // Check heap
    size_t free_heap = esp_get_free_heap_size();
    ESP_LOGI(TAG, "Free heap: %zu bytes", free_heap);
    
    if (free_heap < 50000) {  // Increased for larger buffer
        ESP_LOGE(TAG, "Insufficient heap memory");
        return;
    }
    
    // Create queue
    log_queue = xQueueCreate(LOG_QUEUE_SIZE, sizeof(log_item_t));
    if (!log_queue) {
        ESP_LOGE(TAG, "Failed to create queue");
        return;
    }
    
    // Create task
    BaseType_t result = xTaskCreatePinnedToCore(
        log_upload_task,
        "log_upload",
        8192,  // Increased stack size
        NULL,
        3,
        &log_task_handle,
        1
    );
    
    if (result != pdPASS) {
        ESP_LOGE(TAG, "Failed to create task");
        vQueueDelete(log_queue);
        return;
    }
    
    // Wait for task to start
    vTaskDelay(pdMS_TO_TICKS(500));
    
    // Override vprintf
    logger_active = true;
    original_vprintf = esp_log_set_vprintf(custom_vprintf);
    
    ESP_LOGI(TAG, " LOG uploader initialized (Errors & Warnings)");
    ESP_LOGI(TAG, "  - Collect %d logs → Upload → Clean → Repeat", TARGET_LOG_COUNT);
    ESP_LOGI(TAG, "  - OR upload after 5 seconds of no new logs");
    ESP_LOGI(TAG, "  - Capturing both ERRORS (E) and WARNINGS (W)");
    ESP_LOGI(TAG, "  - Improved upload verification");
}