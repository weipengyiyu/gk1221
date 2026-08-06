/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include "max96714_max9295.h"
static int g_fd = -1;

static int max_open_i2c(unsigned int dev)
{
    if(g_fd < 0) {
       g_fd = OpenI2C(dev);
       if(g_fd<0) {
           return SERDES_FAILED;
       }
    }
    return SERDES_SUCCESS;
}

static int max_close_i2c()
{
    return  CloseI2C(g_fd);
}

static int max_write_i2c(unsigned int addr,unsigned int reg_addr,unsigned int value)
{
    return WriteI2C(g_fd,addr,reg_addr,value,0);
}

int max96714_9295_init(int i2c_dev)
{
    int ret = 0;
    if(max_open_i2c(i2c_dev)!=SERDES_SUCCESS) {
            return SERDES_FAILED;
    }

    ret |= max_write_i2c(MAX_9295_ADDR,0x0010,0x15);
    ret |= max_write_i2c(MAX_9295_ADDR,0x0012,0x10);
    ret |= max_write_i2c(MAX_9295_ADDR,0x0040,0x06);
    ret |= max_write_i2c(MAX_9295_ADDR,0x0041,0x76);
    ret |= max_write_i2c(MAX_9295_ADDR,0x0318,0x6d);//RAW14
    ret |= max_write_i2c(MAX_9295_ADDR,0x0383,0x00);
    ret |= max_write_i2c(MAX_9295_ADDR,0x03f0,0x59);
    ret |= max_write_i2c(MAX_9295_ADDR,0x0570,0x1c);
    ret |= max_write_i2c(MAX_9295_ADDR,0x03f1,0x09);
    ret |= max_write_i2c(MAX_9295_ADDR,0x02be,0x00);
    ret |= max_write_i2c(MAX_9295_ADDR,0x02be,0x10);
    ret |= max_close_i2c();

    usleep(20*1000);
    return ret;
}

void max96714_9295_deinit(void)
{
    return;
}
