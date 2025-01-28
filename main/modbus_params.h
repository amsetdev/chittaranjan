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
} coil_reg_params_t;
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
} holding_reg_params_t1;
#pragma pack(pop)

extern holding_reg_params_t1 holding_reg_params;
// extern input_reg_params_t input_reg_params;
extern coil_reg_params_t coil_reg_params;
// extern discrete_reg_params_t discrete_reg_params;

#endif // !defined(_DEVICE_PARAMS)