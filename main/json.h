#ifndef JSON_H
#define JSON_H

#include "cJSON.h"
#include <stdbool.h>

#define DEVICE_AE_ID "SIR68aed"
#define DEVICE_ID "0422500008"
#define VENDOR_ID "68"
#define MQTT_PORT 8883
#define ASSET_ID "0421300004"
#define PASSET_ID "0420700006"
#define ASSET_TYPE "13"
#define APP_TYPE "01"

#define DEVTMCNT     "R58463"   // DEVTMCNT
#define MNTCNT       "R58467"   // MNTCNT
#define ALTCNT       "R58466"   // ALTCNT
#define ACKCNT       "R58472"   // ACKCNT
#define MNTBUFCNT    "R58477"   // MNTBUFCNT
#define ALTBUFCNT    "R58473"   // ALTBUFCNT
#define ACKBUFCNT    "R58474"   // ACKBUFCNT

extern bool alert_flag;

char* create_cnt(char *cnt_type,int i);
// char* create_devcnt_sub();
char* create_cnt_sub(char* sub_type,char* nu, char* id,int i);
char* connect_timesync_payload(char* dev_ID);
char* connect_timesync_ack_response(char* dev_ID, char* acVal);
// char* monitoring(char* dev_ID, char* ast_ID, char* pst_ID);
char* monitoring(char* appID, char* msgTy, uint8_t mon_offset, char* resId);
char* sensor_values(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type);
char* alert(char* ast_type, char* atl_type, char* atl_val, char* resId);
char* schedule_done(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_id, char* sch_type, char* status);
char* control_ack(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val,char* msg_type);
char* schedule_resp(char* vnd_ID, char* ctl_type, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val);
char* sch_reset_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val);
char* sch_list_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_no, char* sch_id);
char* rule_executed_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* rule_id, char* ast_IDA, int acVal, char* ruOut, char* act);
void split_date_time(const char *input);
void wkdy_parse(char *week);
char* dgt_stamp(void);
char* ot_stamp(void);
void schedule_write(uint64_t tms, uint64_t tme, uint64_t timestamp);
void schedule_write_1(uint64_t tms, uint64_t tme, uint64_t timestamp);
void control_panel_alert();

extern bool restricted; // Flag to indicate restricted action
extern volatile char alert_1[];
#endif // JSON_H

