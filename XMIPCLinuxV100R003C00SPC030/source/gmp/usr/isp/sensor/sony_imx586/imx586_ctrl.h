#ifndef __IMX586_CTRL_H__
#define __IMX586_CTRL_H__

#include "sns_comm.h"
#include "xmedia_type.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IMX586_I2C_ADDR  0x34 // I2C Address of IMX586
#define IMX586_ADDR_BYTE 2
#define IMX586_DATA_BYTE 1

enum {
    IMX586_4LANE_3840X2160_30FPS_LINEAR_MODE = 0,
    IMX586_4LANE_3000P_30FPS_LINEAR_MODE,
    IMX586_4LANE_8000X6000_6FPS_LINEAR_MODE,
    IMX586_4LANE_1080P_120FPS_LINEAR_MODE,
    IMX586_4LANE_2160P_60FPS_LINEAR_MODE,
    IMX586_4LANE_2160P_30FPS_BUILTIN_MODE,
    IMX586_MAX_MODE,
};

#define SENSOR_HIGHER_16BITS(x) (((x) & 0x30000) >> 16)

xmedia_s32  imx586_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32  imx586_i2c_exit(xmedia_u32 dev);
xmedia_s32  imx586_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32  imx586_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32  imx586_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32  imx586_init_image(xmedia_u32 dev, xmedia_u8 img_mode);
xmedia_s32  imx586_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);
xmedia_void imx586_delay_ms(xmedia_s32 ms);

#ifdef __cplusplus
}
#endif

#endif //__SC8238_CTRL_H__
