/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __DES_CTR_H__
#define __DES_CTR_H__


#include "des_reg.h"

typedef enum{
    PIXEL_FORMAT_UNKNOW,
    PIXEL_FORMAT_YUV422_8B,
    PIXEL_FORMAT_YUV422_10B,
    PIXEL_FORMAT_YUV420_8B,
    PIXEL_FORMAT_YUV420_10B,
    PIXEL_FORMAT_LEGACY_YUV_8B,
    PIXEL_FORMAT_RGB888,
    PIXEL_FORMAT_RGB565,
    PIXEL_FORMAT_RGB444,
    PIXEL_FORMAT_RGB555,
    PIXEL_FORMAT_RGB666,
    PIXEL_FORMAT_RAW8,
    PIXEL_FORMAT_RAW10,
    PIXEL_FORMAT_RAW12,
    PIXEL_FORMAT_RAW14,
    PIXEL_FORMAT_RAW16,
    PIXEL_FORMAT_RAW20,
    PIXEL_FORMAT_RAW24,
}pixel_mode;

typedef enum{
    DATA_RATE_2500,
    DATA_RATE_1800,
    DATA_RATE_1500,
    DATA_RATE_1000,
    DATA_RATE_600,
    DATA_RATE_400,
    DATA_RATE_200,
    DATA_RATE_100,
    DATA_RATE_80,
}desdatarate_cfg;

typedef struct{
    int width;
    int height;
    pixel_mode pixel_sel;
}image_mode;

typedef struct{
    bool mipi_sel[MAX_NUM_MIPI];
    int data_lane[MAX_NUM_MIPI];
    desdatarate_cfg datarate[MAX_NUM_MIPI];
    image_mode image_ctr[MAX_NUM_MIPI];
}mipi_ctr;

typedef struct{
    int vc_num;
    int vc_remap_num;
    bool vc_remap_enable;
}vc;

typedef struct{
    bool aggt_sel[MAX_NUM_SERIALIZER];
    bool aggt_replicate[MAX_NUM_AGGT];
    vc vc_ctr[MAX_NUM_SERIALIZER];
}video_aggt_ctr;

typedef struct{
    int gpio_status;
    int gpio_src;
    int gpio_value;
}gpio_ctr;

typedef struct{
    unsigned int i2c_dev;
    unsigned int i2c_addr;
    int read_sel;
    bool i2c_pt;
    bool link_enable[MAX_NUM_SERIALIZER];
    bool link_i2c_sel[MAX_NUM_SERIALIZER];
    unsigned int sensor_i2c_addr[MAX_NUM_SERIALIZER];
    unsigned int sensor_alias_addr[MAX_NUM_SERIALIZER];
    unsigned int alias_addr[MAX_NUM_SERIALIZER];
}i2c_ctr;


typedef struct{
    int fd;
    i2c_ctr i2c_cfg;
    gpio_ctr gpio_cfg[16];
    video_aggt_ctr aggt_cfg;
    mipi_ctr mipi_cfg;
} des_container;

int des_i2c_link_set(i2c_ctr *i2c_param);
int des_i2c_mode_set(i2c_ctr *i2c_param);
int des_aggt_param_set(i2c_ctr *i2c_param,video_aggt_ctr *aggt_set);
int des_mipi_param_set(i2c_ctr *i2c_param, mipi_ctr *mipi_param);
int des_soft_reset(i2c_ctr *i2c_param);
int des_hard_reset(i2c_ctr *i2c_param);
int serdes_auto_link(i2c_ctr *i2c_param);
int des_init(i2c_ctr *i2c_param);
void des_deinit(i2c_ctr *i2c_param);

#endif
