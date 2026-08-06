#ifndef __IMX766_CTRL_H__
#define __IMX766_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IMX766_I2C_ADDR   0x20
#define IMX766_ADDR_BYTE  2
#define IMX766_DATA_BYTE  1

// imx766 specs list
#define IMX766_12M_10BIT_LINEAR_MODE  1
#define IMX766_MAX_MODE               1

xmedia_s32 imx766_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 imx766_i2c_exit(xmedia_u32 dev);
xmedia_s32 imx766_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 imx766_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 imx766_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 imx766_init_image(xmedia_u32 dev, xmedia_u8 img_mode);
xmedia_s32 imx766_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);
xmedia_void imx766_delay_ms(xmedia_s32 ms);

#ifdef __cplusplus
}
#endif

#endif
