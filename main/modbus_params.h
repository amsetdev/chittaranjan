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



#pragma pack(push, 1)
typedef struct
{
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
} coil_reg_params_t;
#pragma pack(pop)


#pragma pack(push, 1)
typedef struct {
    uint16_t holding_data0;
    uint16_t holding_data1;
    uint16_t holding_data2;
    uint16_t holding_data3;
    uint16_t holding_data4;
    uint16_t holding_data5;
    uint16_t holding_data6;
    uint16_t holding_data7;
    uint16_t holding_data8;
    uint16_t holding_data9;
    uint16_t holding_data10;
    uint16_t holding_data11;
    uint16_t holding_data12;
    uint16_t holding_data13;
    uint16_t holding_data14;
    uint16_t holding_data15;
    uint16_t holding_data16;
    uint16_t holding_data17;
    uint16_t holding_data18;
    uint16_t holding_data19;
    uint16_t holding_data20;
    uint16_t holding_data21;
    uint16_t holding_data22;
    uint16_t holding_data23;
    uint16_t holding_data24;
    uint16_t holding_data25;
    uint16_t holding_data26;
    uint16_t holding_data27;
    uint16_t holding_data28;
    uint16_t holding_data29;
    uint16_t holding_data30;
    uint16_t holding_data31;
    uint16_t holding_data32;
    uint16_t holding_data33;
    uint16_t holding_data34;
    uint16_t holding_data35;
    uint16_t holding_data36;
    uint16_t holding_data37;
    uint16_t holding_data38;
    uint16_t holding_data39;
    uint16_t holding_data40;
    uint16_t holding_data41;
    uint16_t holding_data42;
    uint16_t holding_data43;
    uint16_t holding_data44;
    uint16_t holding_data45;
    uint16_t holding_data46;
    uint16_t holding_data47;
    uint16_t holding_data48;
    uint16_t holding_data49;
    uint16_t holding_data50;
    uint16_t holding_data51;
    uint16_t holding_data52;
    uint16_t holding_data53;
    uint16_t holding_data54;
    uint16_t holding_data55;
    uint16_t holding_data56;
    uint16_t holding_data57;
    uint16_t holding_data58;
    uint16_t holding_data59;
    uint16_t holding_data60;
    uint16_t holding_data61;
    uint16_t holding_data62;
    uint16_t holding_data63;
    uint16_t holding_data64;
    uint16_t holding_data65;
    uint16_t holding_data66;
    uint16_t holding_data67;
    uint16_t holding_data68;
    uint16_t holding_data69;
    uint16_t holding_data70;
    uint16_t holding_data71;
    uint16_t holding_data72;
    uint16_t holding_data73;
    uint16_t holding_data74;
    uint16_t holding_data75;
    uint16_t holding_data76;
    uint16_t holding_data77;
    uint16_t holding_data78;
    uint16_t holding_data79;
    uint16_t holding_data80;
    uint16_t holding_data81;
    uint16_t holding_data82;
    uint16_t holding_data83;
    uint16_t holding_data84;   
    uint16_t holding_data85;
    uint16_t holding_data86;
    uint16_t holding_data87;
    uint16_t holding_data88;
    uint16_t holding_data89;
    uint16_t holding_data90;
    uint16_t holding_data91;
    uint16_t holding_data92;
    uint16_t holding_data93;
    uint16_t holding_data94;
    uint16_t holding_data95;
    uint16_t holding_data96;
} holding_reg_params_t1;
#pragma pack(pop)

// This file defines structure of modbus parameters which reflect correspond modbus address space
// for each modbus register type (coils, discreet inputs, holding registers, input registers)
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
typedef struct
{
    uint16_t input_data0; // 0
    uint16_t input_data1; // 2
    uint16_t input_data2; // 4
    uint16_t input_data3; // 6
    uint16_t data[150]; // 8 + 150 = 158
    uint16_t input_data4; // 158
    uint16_t input_data5;
    uint16_t input_data6;
    uint16_t input_data7;
    uint16_t data_block1[150];
} input_reg_params_t;
#pragma pack(pop)

extern holding_reg_params_t1 holding_reg_params;
extern input_reg_params_t input_reg_params;
extern coil_reg_params_t coil_reg_params;
extern discrete_reg_params_t discrete_reg_params;

#endif // !defined(_DEVICE_PARAMS)