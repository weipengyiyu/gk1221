#ifndef __IMX378_CTRL_H__
#define __IMX378_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IMX378_I2C_ADDR   0x20
#define IMX378_ADDR_BYTE  2
#define IMX378_DATA_BYTE  1

// imx378 specs list
#define IMX378_2M_10BIT_LINEAR_MODE   1
#define IMX378_8M_10BIT_LINEAR_MODE   2
#define IMX378_12M_12BIT_LINEAR_MODE  3
#define IMX378_MAX_MODE               3

xmedia_s32 imx378_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 imx378_i2c_exit(xmedia_u32 dev);
xmedia_s32 imx378_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 imx378_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 imx378_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 imx378_init_image(xmedia_u32 dev, xmedia_u8 img_mode);
xmedia_s32 imx378_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);
xmedia_void imx378_delay_ms(xmedia_s32 ms);

#ifdef __cplusplus
}
#endif

#endif
