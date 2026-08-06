/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <errno.h>

#include "ser_ctr.h"
#include "des_ctr.h"

#define SENSOR_OS08A20_ADDR 0x6c
#define SENSOR_OX03F10_ADDR 0x6c
#define SENSOR_ALIAS_ADDR0 0x62
#define SENSOR_ALIAS_ADDR1 0x64
#define SENSOR_ALIAS_ADDR2 0x66
#define SENSOR_ALIAS_ADDR3 0x68
#define S100_ALIAS_ADDR 0x44

static des_container g_des_ctr = {0};
static ser_container g_ser_ctr = {0};

#define SENSOR_OX03F10 1
//#define SENSOR_OS08A20 1

STAGE1_FUNC xmedia_s32 s100_d100_link_sensor_init(xmedia_void)
{
    int ret = XMEDIA_SUCCESS;

#ifdef SENSOR_OS08A20
    g_des_ctr.i2c_cfg.sensor_alias_addr[0] = SENSOR_OS08A20_ADDR;
    g_des_ctr.mipi_cfg.image_ctr->height = 2160;
    g_des_ctr.mipi_cfg.image_ctr->width = 3840;
    g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW10;
    g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1000;
    g_ser_ctr.clk_cfg = CLK_24M;
    g_ser_ctr.datarate = SER_DATA_RATE_1000;
#elif SENSOR_OX03F10
    g_des_ctr.i2c_cfg.sensor_i2c_addr[0] = SENSOR_OX03F10_ADDR;
    g_des_ctr.mipi_cfg.image_ctr->height = 1542;
    g_des_ctr.mipi_cfg.image_ctr->width = 1920;
    g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW14;
    g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1800;
    g_ser_ctr.clk_cfg = CLK_24M;
    g_ser_ctr.datarate = SER_DATA_RATE_1000;
#endif

    return ret;
}

STAGE1_FUNC static xmedia_s32 s100_d100_1link_init(xmedia_u32 dev)
{
    int ret = XMEDIA_SUCCESS;
    i2c_ctr i2c_param = {0};
    i2c_param.i2c_dev = dev;
    i2c_param.read_sel = 0;
    i2c_param.i2c_addr =DES_I2C_ADDR;
    i2c_param.link_enable[0] = true;
    i2c_param.i2c_pt = true;
    i2c_param.sensor_i2c_addr[0] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    i2c_param.sensor_alias_addr[0]= g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    i2c_param.alias_addr[0]= SER_I2C_ADDR;

    i2c_param.link_i2c_sel[0]=true;
    i2c_param.link_i2c_sel[1]=true;
    i2c_param.link_i2c_sel[2]=true;
    i2c_param.link_i2c_sel[3]=true;
    video_aggt_ctr aggt_param = {0};
    aggt_param.aggt_sel[0]=true;
    aggt_param.aggt_replicate[0] = false;
    aggt_param.vc_ctr[0].vc_num = 0x0;
    mipi_ctr mipi_param ={0};
    mipi_param.mipi_sel[1]=true;
    mipi_param.datarate[1] = g_des_ctr.mipi_cfg.datarate[0];
    mipi_param.image_ctr[1].height = g_des_ctr.mipi_cfg.image_ctr->height;
    mipi_param.image_ctr[1].width = g_des_ctr.mipi_cfg.image_ctr->width;
    mipi_param.image_ctr[1].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    ser_container ser_param = {0};
    ser_param.i2c_dev = dev;
    ser_param.i2c_addr = i2c_param.alias_addr[0];
    ser_param.clk_cfg = g_ser_ctr.clk_cfg;
    ser_param.datarate = g_ser_ctr.datarate;

    if(des_init(&i2c_param)!=XMEDIA_SUCCESS)
    {
        puts(STAGE1_STR("des_init error \n"));
        return XMEDIA_FAILURE;
    }

    if(serdes_auto_link(&i2c_param)!=XMEDIA_SUCCESS)
    {
        puts(STAGE1_STR("serdes_auto_link error \n"));
        return XMEDIA_FAILURE;
    }

    ret |= des_i2c_link_set(&i2c_param);
    ret |= des_i2c_mode_set(&i2c_param);
    ret |= des_aggt_param_set(&i2c_param,&aggt_param);
    ret |= des_mipi_param_set(&i2c_param,&mipi_param);


    if(ser_init(&ser_param)!=XMEDIA_SUCCESS)
    {
        puts(STAGE1_STR("ser_init error \n"));
        return XMEDIA_FAILURE;
    }

    ret |= ser_param_set(&ser_param);

    return ret;
}

STAGE1_FUNC xmedia_s32 s100_d100_init(xmedia_u32 dev)
{
    xmedia_u32 ret = XMEDIA_SUCCESS;

    putdec(timer_get_val()/24);
    puts(STAGE1_STR(" serdes start\n"));

    ret |= s100_d100_link_sensor_init();
    if(ret!=XMEDIA_SUCCESS)
    {
        puts("s100_d100_link_sensor_init error \n");
    }
    ret |= s100_d100_1link_init(dev);
    if(ret!=XMEDIA_SUCCESS)
    {
        puts("s100_d100_1link_init error \n");
    }

    putdec(timer_get_val()/24);
    puts(STAGE1_STR(" sedes end\n"));

    return ret;
}

STAGE1_FUNC xmedia_void s100_d100_deinit(xmedia_u32 dev)
{

    i2c_ctr i2c_param[2] = {0};
    i2c_param[0].i2c_dev = dev;
    des_hard_reset(&i2c_param[0]);
    des_deinit(&i2c_param[0]);
    return;
}
