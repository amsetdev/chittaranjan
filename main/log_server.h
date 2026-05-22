#ifndef LOG_WEB_FILE_H
#define LOG_WEB_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

// Initialize log system that uploads logs as logs.json
// void log_web_file_init(void);
void init_webhook(void);

#ifdef __cplusplus
}
#endif

#endif // LOG_WEB_FILE_H