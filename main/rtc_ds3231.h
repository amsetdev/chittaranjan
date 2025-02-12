#ifndef RTC_DS3231_H
#define RTC_DS3231_H
#include <i2cdev.h>
#include <time.h>
#include <driver/i2c.h> // Include the header file for i2c_dev_t


// void time_sync_notification_cb(struct timeval *tv);
// static void initialize_sntp(void);
// static bool obtain_time(void);
// void setClock(void *pvParameters);
// struct tm getClock(i2c_dev_t *dev);
// void setClock();
struct tm getClock();
// void diffClock(void *pvParameters);
// void get_time_from_ds3231();
// struct tm get_time();

#endif // RTC_DS3231_H
