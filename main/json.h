#ifndef JSON_H
#define JSON_H
#include <stdbool.h>  // Include this header to use bool, true, and false
#include <time.h>
// Declaration of tb_json function
extern volatile bool is_fault;
extern volatile int isP1On;
extern volatile int isP2On;
extern volatile int isP3On;
// void telemetry_json(struct tm rtcinfo);
// void attribute_json(struct tm rtcinfo);   
// void write_response(int cid, struct tm rtcinfo, char* name); 
// void fault_check(struct tm rtcinfo);  // Function to check for faults


void telemetry_json(uint64_t timestamp);
void attribute_json(uint64_t timestamp);   
void write_response_int(int cid); 
void write_response_float(int cid);
void write_response_coil(uint8_t cid);
bool fault_check();  // Function to check for faults
void write_response_int16(int cid);
#endif // JSON_H






