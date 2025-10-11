#ifndef JSON_H
#define JSON_H

#include "cJSON.h"
#include <stdbool.h>
#include "mqtt.h"

// Device indices (based on your devices array)
#define PUMP1_CONTROL_IDX    0  // "08", "0420800003", "0420100003"
#define PUMP2_CONTROL_IDX    1  // "08", "0420800002", "0420100002"  
#define OH_SENSOR_IDX        2  // "05", "0420500004", "0420200002" - oh_lvl
#define UG_SENSOR_IDX        3  // "05", "0420500003", "0420300002" - ug_lvl

#define PUMP1_METER_IDX   1  // "04", "0420400003", "0420000003" - p1_meter

typedef struct {
    const char *assetType;
    const char *assetId;
    const char *passetId;
} DeviceConfig;

extern DeviceConfig devices[];

#define DEVICE_AE_ID "SIR68326"
#define DEVICE_ID "0422500004"
#define VENDOR_ID "68"
#define MQTT_PORT 8883
#define APP_TYPE "03"

#define DEVTMCNT     "R63535"   // DEVTMCNT
#define MNTCNT       "R63539"   // MNTCNT
#define ALTCNT       "R63544"   // ALTCNT
#define ACKCNT       "R63549"   // ACKCNT
#define MNTBUFCNT    "R63553"   // MNTBUFCNT
#define ALTBUFCNT    "R63556"   // ALTBUFCNT
#define ACKBUFCNT    "R63558"   // ACKBUFCNT

extern bool alert_flag;

char* create_cnt(char *cnt_type,int i);
// char* create_devcnt_sub();
char* create_cnt_sub(char* sub_type,char* nu, char* id,int i);
char* connect_timesync_payload(char* dev_ID);
char* connect_timesync_ack_response(char* dev_ID, char* acVal);
// char* monitoring(char* dev_ID, char* ast_ID, char* pst_ID);
char* monitoring(char* msgTy, uint8_t *mon_offset, char* resId, char* astId, char* pstId, char* astTy);
char* sensor_values(char* ast_ID, char* pst_ID, uint8_t i);
char* alert(char* atl_type, char* atl_val, char* resId);
char* schedule_done(char* sch_id, char* sch_type, char* status, uint8_t sensorIdx);
char* control_ack(char* ctl_type, char* ack_val ,char* msg_type, uint8_t pumpNo);
char* schedule_resp(char* ctl_type, char* ack_val, uint8_t pumpIdx);
char* sch_reset_resp( char* ack_val , uint8_t sensorIdx);
char* sch_list_resp( char* sch_no, char* sch_id, uint8_t pumpIdx);
char* rule_executed_resp(RuleExecutionResponse *rule, uint8_t sensorIdx);
void split_date_time(const char *input);
void wkdy_parse(char *week);
char* dgt_stamp(void);
char* ot_stamp(void);
void no_action(Schedule* sch, uint8_t paramNo);
void timebase_running(Schedule* sch, uint8_t paramNo);
void restricted_sch(Schedule* sch);
void control_panel_alert();
esp_err_t instant_control_pump1(bool turn_on, char* ctl_val, char* msg_type);
esp_err_t instant_control_pump2(bool turn_on, char* ctl_val, char* msg_type);
void load_rule_schedule_once(void);
extern bool restricted; // Flag to indicate restricted action
extern volatile char alert_1[];
#endif // JSON_H

