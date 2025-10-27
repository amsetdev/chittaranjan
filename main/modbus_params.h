/*
 * SPDX-FileCopyrightText: 2016-2021 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*=====================================================================================
 * Description:
 *   The Modbus parameter structures used to define Modbus instances that
 *   can be addressed by Modbus protocol. Define these structures per your needs in
 *   your application. Below is just an example of possible parameters.
 *====================================================================================*/
#ifndef _DEVICE_PARAMS
#define _DEVICE_PARAMS

#include <stdint.h>
// #include "uart.h"
// This file defines structure of modbus parameters which reflect correspond modbus address space
// for each modbus register type (coils, discreet inputs, holding registers, input registers)
// typedef struct {
//     int year;   // e.g., 4095
//     int month;  // e.g., 12
//     int day;    // e.g., 31
// } Date;
// extern Date date;

// typedef struct {
//     int hours;   // e.g., 23
//     int minutes; // e.g., 59
//     int seconds; // e.g., 59
// } TimeOfDay;
// extern TimeOfDay time;

#pragma pack(push, 1)
typedef struct
{
    uint8_t discrete_input0:1;
    uint8_t discrete_input1:1;
    uint8_t discrete_input2:1;
    uint8_t discrete_input3:1;
    uint8_t discrete_input4:1;
    uint8_t discrete_input5:1;
    uint8_t discrete_input6:1;
    uint8_t discrete_input7:1;
    uint8_t discrete_input_port1;
    uint8_t discrete_input_port2;
} discrete_reg_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
    uint8_t coils_port0;
    uint8_t coils_port1;
    uint8_t coils_port2;
    uint8_t coils_port3;
    uint8_t coils_port4;
    uint8_t coils_port5;
    uint8_t coils_port6;
    uint8_t coils_port7;
    uint8_t coils_port8;
    uint8_t coils_port9;
    uint8_t coils_port10;
    uint8_t coils_port11;
    uint8_t coils_port12;
    uint8_t coils_port13;
    uint8_t coils_port14;
    uint8_t coils_port15;
    uint8_t coils_port16;
    uint8_t coils_port17;
    uint8_t coils_port18;
    uint8_t coils_port19;
    uint8_t coils_port20;
    uint8_t coils_port21;
    uint8_t coils_port22;
    uint8_t coils_port23;
    uint8_t coils_port24;
    uint8_t coils_port25;
    uint8_t coils_port26;
    uint8_t coils_port27;
    uint8_t coils_port28;
    uint8_t coils_port29;
    uint8_t coils_port30;
    uint8_t coils_port31;
    uint8_t coils_port32;
    uint8_t coils_port33;
    uint8_t coils_port34;
    uint8_t coils_port35;
    uint8_t coils_port36;
    uint8_t coils_port37;
    uint8_t coils_port38;
    uint8_t coils_port39;
    uint8_t coils_port40;
    uint8_t coils_port41;
    uint8_t coils_port42;
    uint8_t coils_port43;
    uint8_t coils_port44;
    uint8_t coils_port45;
    uint8_t coils_port46;
    uint8_t coils_port47;
    uint8_t coils_port48;
    uint8_t coils_port49;
    uint8_t coils_port50;
    uint8_t coils_port51;
    uint8_t coils_port52;
    uint8_t coils_port53;
    uint8_t coils_port54;
    uint8_t coils_port55;
    uint8_t coils_port56;
    uint8_t coils_port57;
    uint8_t coils_port58;
    uint8_t coils_port59;
    uint8_t coils_port60;
    uint8_t coils_port61;
    uint8_t coils_port62;
    uint8_t coils_port63;
    uint8_t coils_port64;
    uint8_t coils_port65;
    uint8_t coils_port66;
    uint8_t coils_port67;
    uint8_t coils_port68;
    uint8_t coils_port69;
    uint8_t coils_port70;
    uint8_t coils_port71;
    uint8_t coils_port72;
    uint8_t coils_port73;
    uint8_t coils_port74;
    uint8_t coils_port75;
    uint8_t coils_port76;
    uint8_t coils_port77;
    uint8_t coils_port78;
    uint8_t coils_port79;
    uint8_t coils_port80;
    uint8_t coils_port81;
    uint8_t coils_port82;
    uint8_t coils_port83;
    uint8_t coils_port84;
    uint8_t coils_port85;
    uint8_t coils_port86;
    uint8_t coils_port87;
    uint8_t coils_port88;
    uint8_t coils_port89;
    uint8_t coils_port90;
    uint8_t coils_port91;
    uint8_t coils_port92;
    uint8_t coils_port93;
    uint8_t coils_port94;
    uint8_t coils_port95;
    uint8_t coils_port96;
    uint8_t coils_port97;
    uint8_t coils_port98;
    uint8_t coils_port99;
} coil_reg_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct
{
    float input_data0;
    float input_data1;
    float input_data2;
    float input_data3;
    float input_data4;
    float input_data5;
    float input_data6;
    float input_data7;
    float input_data8;
    float input_data9;
    float input_data10;
    float input_data11;
    float input_data12;
    float input_data13;
    float input_data14;
    float input_data15;
    float input_data16;
    float input_data17;
    float input_data18;
    float input_data19;
    float input_data20;
    float input_data21;
    float input_data22;
    float input_data23;
    float input_data24;
    float input_data25;
    float input_data26;
    float input_data27;
    float input_data28;
    float input_data29;
    float input_data30;
    float input_data31;
    float input_data32;
    float input_data33;
    float input_data34;
    float input_data35;
    float input_data36;
    float input_data37;
    float input_data38;
    float input_data39;
    float input_data40;
    float input_data41;
    float input_data42;
    float input_data43;
    float input_data44;
    float input_data45;
    float input_data46;
    float input_data47;
    float input_data48;
    float input_data49;
    float input_data50;
    float input_data51;
    float input_data52;
    float input_data53;
    float input_data54;
    float input_data55;
    float input_data56;
    float input_data57;
    float input_data58;
    float input_data59;
    float input_data60;
    float input_data61;
    float input_data62;
    float input_data63;
    float input_data64;
    float input_data65;
    float input_data66;
    float input_data67;
    float input_data68;
    float input_data69;
    float input_data70;
    float input_data71;
    float input_data72;
    float input_data73;
    float input_data74;
    float input_data75;
    float input_data76;
    float input_data77;
    float input_data78;
    float input_data79;
    float input_data80;
    float input_data81;
    float input_data82;
    float input_data83;
    float input_data84;
    float input_data85;
    float input_data86;
    float input_data87;
    float input_data88;
    float input_data89;
    float input_data90;
    float input_data91;
    float input_data92;
    float input_data93;
    float input_data94;
    float input_data95;
    float input_data96;
    float input_data97;
    float input_data98;
    float input_data99;
    float input_data100;
} input_reg_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
    float holding_data0;
    float holding_data1;
    float holding_data2;
    float holding_data3;
    float holding_data4;
    float holding_data5;
    float holding_data6;
    float holding_data7;
    float holding_data8;
    float holding_data9;
    float holding_data10;
    float holding_data11;
    float holding_data12;
    float holding_data13;
    float holding_data14;
    float holding_data15;
    float holding_data16;
    float holding_data17;
    float holding_data18;
    float holding_data19;
    float holding_data20;
    float holding_data21;
    float holding_data22;
    float holding_data23;
    float holding_data24;
    float holding_data25;
    float holding_data26;
    float holding_data27;
    float holding_data28;
    float holding_data29;
    float holding_data30;
    float holding_data31;
    float holding_data32;
    float holding_data33;
    float holding_data34;
    float holding_data35;
    float holding_data36;
    float holding_data37;
    float holding_data38;
    float holding_data39;
    float holding_data40;
    float holding_data41;
    float holding_data42;
    float holding_data43;
    float holding_data44;
    float holding_data45;
    float holding_data46;
    float holding_data47;
    float holding_data48;
    float holding_data49;
    float holding_data50;
    float holding_data51;
    float holding_data52;
    float holding_data53;
    float holding_data54;
    float holding_data55;
    float holding_data56;
    float holding_data57;
    float holding_data58;
    float holding_data59;
    float holding_data60;
    float holding_data61;
    float holding_data62;
    float holding_data63;
    float holding_data64;
    float holding_data65;
    float holding_data66;
    float holding_data67;
    float holding_data68;
    float holding_data69;
    float holding_data70;
    float holding_data71;
    float holding_data72;
    float holding_data73;
    float holding_data74;
    float holding_data75;
    float holding_data76;
    float holding_data77;
    float holding_data78;
    float holding_data79;
    float holding_data80;
    float holding_data81;
    float holding_data82;
    float holding_data83;
    float holding_data84;
    float holding_data85;
    float holding_data86;
    float holding_data87;
    float holding_data88;
    float holding_data89;
    float holding_data90;
    float holding_data91;
    float holding_data92;
    float holding_data93;
    float holding_data94;
    float holding_data95;
    float holding_data96;
    float holding_data97;
    float holding_data98;
    float holding_data99;
    float holding_data100;
} holding_reg_params_t1;
#pragma pack(pop)


extern holding_reg_params_t1 holding_reg_params;
extern input_reg_params_t input_reg_params;
extern coil_reg_params_t coil_reg_params;
extern discrete_reg_params_t discrete_reg_params;

#endif // !defined(_DEVICE_PARAMS)