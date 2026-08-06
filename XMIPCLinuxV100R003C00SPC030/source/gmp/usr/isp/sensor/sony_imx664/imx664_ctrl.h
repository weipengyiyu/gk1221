#ifndef __IMX664_CTRL_H__
#define __IMX664_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IMX664_I2C_ADDR   0x34
#define IMX664_ADDR_BYTE  2
#define IMX664_DATA_BYTE  1

// imx664 specs list
#define IMX664_1M_10BIT_LINEAR_MODE  1
#define IMX664_4M_10BIT_LINEAR_MODE  2
#define IMX664_MAX_MODE              2

xmedia_s32 imx664_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 imx664_i2c_exit(xmedia_u32 dev);
xmedia_s32 imx664_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 imx664_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 imx664_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 imx664_init_image(xmedia_u32 dev, xmedia_u8 img_mode);
xmedia_s32 imx664_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);
xmedia_void imx664_delay_ms(xmedia_s32 ms);

#ifdef __cplusplus
}
#endif

#endif
