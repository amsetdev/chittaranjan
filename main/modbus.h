#ifndef MODBUS_H
#define MODBUS_H

bool master_read_coil(uint16_t cid);
float master_read_holding_register(uint16_t cid);
float master_read_input_register(uint16_t cid);
void master_write_holding_register(uint16_t cid, uint32_t value);
void master_write_coil(uint16_t cid, uint8_t value);
esp_err_t master_init(void);

#endif // MODBUS_H
