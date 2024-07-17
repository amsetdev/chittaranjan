#ifndef JSON_H
#define JSON_H

char* create_json();
char* create_cnt(char *cnt_type);
char* create_devcnt_sub();
char* create_cnt_sub(char* sub_type);
char* connect_timesync_payload();
char* connect_timesync_ack_response();
char* monitoring();
char* ext_monitoring();
char* sensor_values();
char* control_ack();
char* schedule_resp();
char* schedule_done();
char* sch_reset_resp();
char* sch_list_resp();
char* reset_resp();
void process_json(char *rec_data);

#endif // JSON_H
