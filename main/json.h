#ifndef JSON_H
#define JSON_H
#include <stdbool.h>  // Include this header to use bool, true, and false
#include <time.h>
// Declaration of tb_json function
extern volatile bool is_fault;

void write_response_int(int cid); 
void write_response_float(int cid);
void write_response_coil(uint8_t cid);
bool fault_check();  // Function to check for faults
void write_response_int16(int cid);
void init_fault_buffers(uint8_t alert_count);
#endif // JSON_H






