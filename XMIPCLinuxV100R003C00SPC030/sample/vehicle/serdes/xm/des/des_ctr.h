/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __DES_CTR_H__
#define __DES_CTR_H__


#include "des_reg.h"
#include "serdes_i2c.h"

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
}des_pixel_ctr;

typedef struct{
    int width;
    int height;
    des_pixel_ctr pixel_sel;
}des_image_ctr;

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
}des_datarate_ctr;



typedef struct{
    int vc_num;
    int vc_remap_num;
    bool vc_remap_enable;
}des_vc_ctr;

typedef struct{
    bool mipi_sel[MAX_NUM_SERIALIZER];
    bool mipi_enable[MAX_NUM_MIPI];
    bool mipi_replicate_enable[MAX_NUM_AGGT];
    int data_lane[MAX_NUM_MIPI];
    des_datarate_ctr datarate[MAX_NUM_MIPI];
    des_image_ctr image_ctr[MAX_NUM_SERIALIZER];
    des_vc_ctr vc_ctr[MAX_NUM_SERIALIZER];
}des_mipi_ctr;

typedef struct{
    int gpio_status;
    int gpio_src;
    int gpio_value;
}des_gpio_ctr;

typedef struct{
    int read_sel;
    bool i2c_pt;
    bool link_enable[MAX_NUM_SERIALIZER];
    bool i2c_id_enable[MAX_DES_I2C_NUM];
    unsigned int i2c_id[MAX_DES_I2C_NUM];
    unsigned int i2c_addr;
    unsigned int link_i2c_sel[MAX_NUM_SERIALIZER];
    unsigned int sensor_i2c_addr[MAX_NUM_SERIALIZER];
    unsigned int sensor_alias_addr[MAX_NUM_SERIALIZER];
    unsigned int alias_addr[MAX_NUM_SERIALIZER];
    unsigned int ser_addr[MAX_NUM_SERIALIZER];
}des_i2c_ctr;


typedef struct{
    des_i2c_ctr i2c_cfg;
    des_gpio_ctr gpio_cfg[16];
    des_mipi_ctr mipi_cfg;
} des_container;

int des_i2c_cfg_set(des_i2c_ctr *i2c_param);
int des_mipi_cfg_set(des_i2c_ctr *i2c_param, des_mipi_ctr *mipi_param);
int des_soft_reset(des_i2c_ctr *i2c_param);
int des_hard_reset(des_i2c_ctr *i2c_param);
int serdes_auto_link(des_i2c_ctr *i2c_param);
int des_init(des_i2c_ctr *i2c_param);
void des_deinit(void);
int des_video_check(void);
int des_link_status_check(void);

#endif
