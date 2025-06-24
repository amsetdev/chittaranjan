#ifndef JSON_H
#define JSON_H

#include "cJSON.h"
#include <stdbool.h>

char* create_cnt(char *cnt_type,int i);
char* create_cnt_sub(char* sub_type,char* nu, char* id,int i);
char* connect_timesync_payload(char* dev_ID);
char* connect_timesync_ack_response(char* dev_ID, char* acVal);
char* monitoring(char* dev_ID, char* ast_ID, char* pst_ID);
char* ext_monitoring(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type, uint8_t count, char* ty_values[], char* val_values[]);
char* sensor_values(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type);
char* alert(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* atl_type, char* atl_val);
char* schedule_done(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_id, char* sch_type, char* status);
// char* control_ack(char* ot_tmp,char* cmd_ID, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val);
char* control_ack(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val,char* msg_type);
char* schedule_resp(char* vnd_ID, char* ctl_type, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val);
char* sch_reset_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val);
char* sch_list_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_no, char* sch_id);
char* rule_executed_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* rule_id, char* ast_IDA, int acVal, char* ruOut, char* act);
void process_json(char *rec_data);
void split_date_time(const char *input);
void wkdy_parse(char *week);
char* dgt_stamp(void);
char* ot_stamp(void);

void telemetry_json(uint64_t timestamp);
void write_response_int(int cid); 
void write_response_float(int cid);
bool fault_check();  // Function to check for faults

extern volatile bool is_fault;

#endif // JSON_H