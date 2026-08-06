/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SER_CTR_H__
#define __SER_CTR_H__


#include "ser_reg.h"
#include "serdes_i2c.h"

#define SERDES_SUCCESS (0)
#define SERDES_FAILED (-1)
#define SERDES_NULL (0L)
#define MAX_NUM_SERIALIZER (4)
#define MAX_NUM_AGGT (2)
#define SERDES_CTR_MAX_NUM  (6)

typedef enum{
    CLK_12M,
    CLK_18M,
    CLK_20M,
    CLK_24M,
    CLK_25M,
    CLK_27M,
    CLK_36M,
    CLK_37M,
    CLK_50M,
    CLK_54M,
    CLK_72M,
    CLK_74M,
}clk_out_sel;
typedef enum{
    SER_DATA_RATE_2500,
    SER_DATA_RATE_1800,
    SER_DATA_RATE_1500,
    SER_DATA_RATE_1000,
    SER_DATA_RATE_600,
    SER_DATA_RATE_400,
    SER_DATA_RATE_200,
    SER_DATA_RATE_100,
    SER_DATA_RATE_80,
}serdatarate_cfg;
typedef struct{
    int fd;
    int data_num;
    clk_out_sel clk_cfg;
    serdatarate_cfg datarate;
    unsigned int i2c_dev;
    unsigned int i2c_addr;
} ser_container;


int ser_param_set(ser_container *ser_param);
int ser_init(ser_container *ser_param);
void ser_deinit(ser_container *ser_param);
#endif