/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>

#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include "sample_vehicle_serdes.h"
#include "ser_ctr.h"
#include "des_ctr.h"
#include "max96714_max9295.h"

#ifdef XM_SERDES
#define SENSOR_OS08A20_ADDR 0x6c
#define SENSOR_OX03F10_ADDR 0x6c
#define SENSOR_ALIAS_ADDR0 0x62
#define SENSOR_ALIAS_ADDR1 0x64
#define SENSOR_ALIAS_ADDR2 0x66
#define SENSOR_ALIAS_ADDR3 0x68
#define S100_ALIAS_ADDR 0x44
#define DES_I2C_ADDR 0x40
#define SER_I2C_ADDR 0x20

static des_container g_des_ctr = {0};
static ser_container g_ser_ctr = {0};

xmedia_s32 s100_d100_link_sensor_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    int ret = XMEDIA_SUCCESS;
    switch(serdes_cfg->sensor_type)
    {
        case OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT:
            g_des_ctr.i2c_cfg.sensor_alias_addr[0] = SENSOR_OS08A20_ADDR;
            g_des_ctr.mipi_cfg.image_ctr->height = 2160;
            g_des_ctr.mipi_cfg.image_ctr->width = 3840;
            g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW10;
            g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1000;
            g_ser_ctr.clk_cfg = CLK_24M;
            g_ser_ctr.datarate = SER_DATA_RATE_1000;
            break;
        case OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT:
            g_des_ctr.i2c_cfg.sensor_i2c_addr[0] = SENSOR_OS08A20_ADDR;
            g_des_ctr.mipi_cfg.image_ctr->height = 1080;
            g_des_ctr.mipi_cfg.image_ctr->width = 1920;
            g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW10;
            g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1000;
            g_ser_ctr.clk_cfg = CLK_24M;
            g_ser_ctr.datarate = SER_DATA_RATE_1000;
            break;
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN:
            g_des_ctr.i2c_cfg.sensor_i2c_addr[0] = SENSOR_OX03F10_ADDR;
            g_des_ctr.mipi_cfg.image_ctr->height = 1542;
            g_des_ctr.mipi_cfg.image_ctr->width = 1920;
            g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW14;
            g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1800;
            g_ser_ctr.clk_cfg = CLK_24M;
            g_ser_ctr.datarate = SER_DATA_RATE_1000;
            break;
        case OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT:
            g_des_ctr.i2c_cfg.sensor_i2c_addr[0] = SENSOR_OX03F10_ADDR;
            g_des_ctr.mipi_cfg.image_ctr->height = 1542;
            g_des_ctr.mipi_cfg.image_ctr->width = 1920;
            g_des_ctr.mipi_cfg.image_ctr->pixel_sel = PIXEL_FORMAT_RAW10;
            g_des_ctr.mipi_cfg.datarate[0] = DATA_RATE_1800;
            g_ser_ctr.clk_cfg = CLK_24M;
            g_ser_ctr.datarate = SER_DATA_RATE_1000;
            break;
        default:
            printf("don't support the sensor type");
            return XMEDIA_FAILURE;
    }
    return ret;
}


static xmedia_s32 s100_d100_1link_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    int ret = XMEDIA_SUCCESS;
    des_container des_param = {0};
    des_param.i2c_cfg.i2c_id_enable[I2C1] = true;
    des_param.i2c_cfg.i2c_id[I2C0] = serdes_cfg->i2c1;
    des_param.i2c_cfg.i2c_id[I2C1] = serdes_cfg->i2c0;
    des_param.i2c_cfg.read_sel = 0;
    des_param.i2c_cfg.i2c_addr =DES_I2C_ADDR;
    des_param.i2c_cfg.link_enable[LINK0_SEL] = true;
    des_param.i2c_cfg.i2c_pt = true;
    des_param.i2c_cfg.sensor_i2c_addr[0] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[0]= g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.alias_addr[LINK0_SEL]= SER_I2C_ADDR;
    des_param.i2c_cfg.ser_addr[LINK0_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=I2C1;
    des_param.mipi_cfg.mipi_sel[LINK0_SEL]= MIPI_TX1;
    des_param.mipi_cfg.mipi_enable[MIPI_TX1]= I2C1;
    des_param.mipi_cfg.datarate[MIPI_TX1] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK0_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.vc_ctr[LINK0_SEL].vc_num = 0x0;
    ser_container ser_param = {0};
    ser_param.i2c_dev = serdes_cfg->i2c0;
    ser_param.i2c_addr = des_param.i2c_cfg.alias_addr[0];
    ser_param.clk_cfg = g_ser_ctr.clk_cfg;
    ser_param.datarate = g_ser_ctr.datarate;

    if(des_init(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }

    if(serdes_auto_link(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("link error\n");
        return XMEDIA_FAILURE;
    }

    ret |= des_i2c_cfg_set (&des_param.i2c_cfg);
    ret |= des_mipi_cfg_set(&des_param.i2c_cfg,&des_param.mipi_cfg);

    if(ser_init(&ser_param)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    ret |= ser_param_set(&ser_param);

    return ret;
}

static xmedia_s32 s100_d100_2link_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    int ret = XMEDIA_SUCCESS;
    des_container des_param = {0};
    des_param.i2c_cfg.read_sel = 0;
    des_param.i2c_cfg.i2c_addr =DES_I2C_ADDR;
    des_param.i2c_cfg.i2c_id_enable[I2C1] = true;
    des_param.i2c_cfg.i2c_id[I2C0] = serdes_cfg->i2c1;
    des_param.i2c_cfg.i2c_id[I2C1] = serdes_cfg->i2c0;
    des_param.i2c_cfg.link_enable[LINK0_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK1_SEL] = true;
    des_param.i2c_cfg.i2c_pt = false;
    des_param.i2c_cfg.sensor_i2c_addr[LINK0_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK0_SEL]=SENSOR_ALIAS_ADDR0;
    des_param.i2c_cfg.alias_addr[LINK0_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK0_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.sensor_i2c_addr[LINK1_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK1_SEL]=SENSOR_ALIAS_ADDR1;
    des_param.i2c_cfg.alias_addr[LINK1_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK1_SEL] = SER_I2C_ADDR;

    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK1_SEL]=I2C1;

    des_param.mipi_cfg.mipi_sel[LINK0_SEL]=MIPI_TX1;
    des_param.mipi_cfg.mipi_sel[LINK1_SEL]=MIPI_TX1;
    des_param.mipi_cfg.vc_ctr[LINK0_SEL].vc_num = 0x0;
    des_param.mipi_cfg.vc_ctr[LINK1_SEL].vc_remap_num = 0x1;
    des_param.mipi_cfg.vc_ctr[LINK1_SEL].vc_remap_enable = true;

    des_param.mipi_cfg.mipi_enable[MIPI_TX1]=true;
    des_param.mipi_cfg.datarate[MIPI_TX1] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK0_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    ser_container ser_param = {0};
    ser_param.i2c_dev =  serdes_cfg->i2c0;
    ser_param.i2c_addr = des_param.i2c_cfg.alias_addr[0];
    ser_param.clk_cfg = g_ser_ctr.clk_cfg;
    ser_param.datarate = g_ser_ctr.datarate;

    if(des_init(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    if(serdes_auto_link(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("link error\n");
        return XMEDIA_FAILURE;
    }

    ret |= des_i2c_cfg_set(&des_param.i2c_cfg);
    ret |= des_mipi_cfg_set(&des_param.i2c_cfg,&des_param.mipi_cfg);

    if(ser_init(&ser_param)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    ret |= ser_param_set(&ser_param);
    return ret;
}

static xmedia_s32 s100_d100_2link_2mipi_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    int ret = XMEDIA_SUCCESS;
    des_container des_param = {0};
    des_param.i2c_cfg.read_sel = 0;
    des_param.i2c_cfg.i2c_id_enable[I2C0] = true;
    des_param.i2c_cfg.i2c_id_enable[I2C1] = true;
    des_param.i2c_cfg.i2c_id[I2C0] = serdes_cfg->i2c1;
    des_param.i2c_cfg.i2c_id[I2C1] = serdes_cfg->i2c0;
    des_param.i2c_cfg.i2c_addr =DES_I2C_ADDR;
    des_param.i2c_cfg.link_enable[LINK0_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK1_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK2_SEL] = false;
    des_param.i2c_cfg.link_enable[LINK3_SEL] = false;
    des_param.i2c_cfg.i2c_pt = false;
    des_param.i2c_cfg.sensor_i2c_addr[LINK0_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK0_SEL]=SENSOR_ALIAS_ADDR0;
    des_param.i2c_cfg.alias_addr[LINK0_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK0_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.sensor_i2c_addr[LINK1_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK1_SEL]=SENSOR_ALIAS_ADDR1;
    des_param.i2c_cfg.alias_addr[LINK1_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK1_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK1_SEL]=I2C1;

    des_param.mipi_cfg.mipi_sel[LINK0_SEL]=MIPI_TX1;
    des_param.mipi_cfg.mipi_sel[LINK1_SEL]=MIPI_TX0;
    des_param.mipi_cfg.vc_ctr[LINK0_SEL].vc_num = 0x0;
    des_param.mipi_cfg.vc_ctr[LINK1_SEL].vc_num = 0x0;

    des_param.mipi_cfg.mipi_enable[MIPI_TX0]=true;
    des_param.mipi_cfg.datarate[MIPI_TX0] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK0_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.mipi_enable[MIPI_TX1]=true;
    des_param.mipi_cfg.datarate[MIPI_TX1] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK1_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;

    ser_container ser_param = {0};
    ser_param.i2c_dev = serdes_cfg->i2c0;
    ser_param.i2c_addr = S100_ALIAS_ADDR;
    ser_param.clk_cfg = g_ser_ctr.clk_cfg;
    ser_param.datarate = g_ser_ctr.datarate;

    if(des_init(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    if(serdes_auto_link(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("link error\n");
        return XMEDIA_FAILURE;
    }

    ret |= des_i2c_cfg_set(&des_param.i2c_cfg);
    ret |= des_mipi_cfg_set(&des_param.i2c_cfg,&des_param.mipi_cfg);

    if(ser_init(&ser_param)!=XMEDIA_SUCCESS) {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }

    ret |= ser_param_set(&ser_param);
    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=true;
    des_param.i2c_cfg.link_i2c_sel[LINK1_SEL]=false;
    ret |= des_i2c_cfg_set(&des_param.i2c_cfg);

    return ret;
}

xmedia_s32 s100_d100_4link_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    int ret = XMEDIA_SUCCESS;
    des_container des_param = {0};
    des_param.i2c_cfg.i2c_addr =DES_I2C_ADDR;
    des_param.i2c_cfg.read_sel = 0;
    des_param.i2c_cfg.i2c_id_enable[I2C0] = true;
    des_param.i2c_cfg.i2c_id_enable[I2C1] = true;
    des_param.i2c_cfg.i2c_id[I2C0] = serdes_cfg->i2c1;
    des_param.i2c_cfg.i2c_id[I2C1] = serdes_cfg->i2c0;
    des_param.i2c_cfg.link_enable[LINK0_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK1_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK2_SEL] = true;
    des_param.i2c_cfg.link_enable[LINK3_SEL] = true;
    des_param.i2c_cfg.i2c_pt = false;
    des_param.i2c_cfg.sensor_i2c_addr[LINK0_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK0_SEL]=SENSOR_ALIAS_ADDR0;
    des_param.i2c_cfg.alias_addr[LINK0_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK0_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.sensor_i2c_addr[LINK1_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK1_SEL]=SENSOR_ALIAS_ADDR1;
    des_param.i2c_cfg.alias_addr[LINK1_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK1_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.sensor_i2c_addr[LINK2_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK2_SEL]=SENSOR_ALIAS_ADDR2;
    des_param.i2c_cfg.alias_addr[LINK2_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK2_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.sensor_i2c_addr[LINK3_SEL] = g_des_ctr.i2c_cfg.sensor_i2c_addr[0];
    des_param.i2c_cfg.sensor_alias_addr[LINK3_SEL]=SENSOR_ALIAS_ADDR3;
    des_param.i2c_cfg.alias_addr[LINK3_SEL]=S100_ALIAS_ADDR;
    des_param.i2c_cfg.ser_addr[LINK3_SEL] = SER_I2C_ADDR;
    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK1_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK2_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK3_SEL]=I2C1;

    des_param.mipi_cfg.mipi_sel[LINK0_SEL]=true;
    des_param.mipi_cfg.mipi_sel[LINK1_SEL]=true;
    des_param.mipi_cfg.mipi_sel[LINK2_SEL]=false;
    des_param.mipi_cfg.mipi_sel[LINK3_SEL]=false;
    des_param.mipi_cfg.vc_ctr[LINK0_SEL].vc_num = 0x0;
    des_param.mipi_cfg.vc_ctr[LINK1_SEL].vc_remap_num = 0x1;
    des_param.mipi_cfg.vc_ctr[LINK1_SEL].vc_remap_enable = true;
    des_param.mipi_cfg.vc_ctr[LINK2_SEL].vc_num = 0x0;
    des_param.mipi_cfg.vc_ctr[LINK3_SEL].vc_remap_num = 0x1;
    des_param.mipi_cfg.vc_ctr[LINK3_SEL].vc_remap_enable = true;
    des_param.mipi_cfg.mipi_enable[MIPI_TX0]=true;
    des_param.mipi_cfg.datarate[MIPI_TX0] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK0_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK0_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK1_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.mipi_enable[MIPI_TX1]=true;
    des_param.mipi_cfg.datarate[MIPI_TX1] = g_des_ctr.mipi_cfg.datarate[0];
    des_param.mipi_cfg.image_ctr[LINK2_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK2_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK2_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;
    des_param.mipi_cfg.image_ctr[LINK3_SEL].height = g_des_ctr.mipi_cfg.image_ctr->height;
    des_param.mipi_cfg.image_ctr[LINK3_SEL].width = g_des_ctr.mipi_cfg.image_ctr->width;
    des_param.mipi_cfg.image_ctr[LINK3_SEL].pixel_sel = g_des_ctr.mipi_cfg.image_ctr->pixel_sel;

    ser_container ser_param = {0};
    ser_param.i2c_dev = serdes_cfg->i2c0;
    ser_param.i2c_addr = S100_ALIAS_ADDR;
    ser_param.clk_cfg = g_ser_ctr.clk_cfg;
    ser_param.datarate = g_ser_ctr.datarate;

    if(des_init(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    if(serdes_auto_link(&des_param.i2c_cfg)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("link error\n");
        return XMEDIA_FAILURE;
    }

    ret |= des_i2c_cfg_set(&des_param.i2c_cfg);
    ret |= des_mipi_cfg_set(&des_param.i2c_cfg,&des_param.mipi_cfg);

    if(ser_init(&ser_param)!=XMEDIA_SUCCESS)
    {
        SAMPLE_PRT("init error: %s\n", strerror(errno));
        return XMEDIA_FAILURE;
    }
    ret |= ser_param_set(&ser_param);
    des_param.i2c_cfg.link_i2c_sel[LINK0_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK1_SEL]=I2C1;
    des_param.i2c_cfg.link_i2c_sel[LINK2_SEL]=I2C0;
    des_param.i2c_cfg.link_i2c_sel[LINK3_SEL]=I2C0;
    ret |= des_i2c_cfg_set(&des_param.i2c_cfg);
    return ret;
}
xmedia_s32 s100_d100_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    xmedia_u32 ret = XMEDIA_SUCCESS;
    xmedia_s32 work_mode = serdes_cfg->work_mode;

    switch (work_mode) {
        case 0:
            ret |= s100_d100_link_sensor_init(serdes_cfg);
            ret |= s100_d100_1link_init(serdes_cfg);
            break;

        case 1:
            ret |= s100_d100_link_sensor_init(serdes_cfg);
            ret |= s100_d100_2link_init(serdes_cfg);
            break;

        case 2:
            ret |= s100_d100_link_sensor_init(serdes_cfg);
            ret |= s100_d100_2link_2mipi_init(serdes_cfg);
            break;

        case 3:
            ret |= s100_d100_link_sensor_init(serdes_cfg);
            ret |= s100_d100_4link_init(serdes_cfg);
            break;

        default:
            return XMEDIA_FAILURE;
    }
    return ret;
}

xmedia_void s100_d100_deinit(xmedia_void)
{
    des_deinit();
    return;
}
#else
xmedia_s32 s100_d100_init(sample_vcl_serdes_cfg *serdes_cfg)
{
    return max96714_9295_init(serdes_cfg->i2c0);
}

xmedia_void s100_d100_deinit(xmedia_void)
{
    max96714_9295_deinit();
    return;
}
#endif