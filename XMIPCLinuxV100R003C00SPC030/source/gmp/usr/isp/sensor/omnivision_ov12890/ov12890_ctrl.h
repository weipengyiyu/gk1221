#ifndef __OV12890_CTRL_H__
#define __OV12890_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OV12890_I2C_ADDR  0x6C
#define OV12890_ADDR_BYTE 2
#define OV12890_DATA_BYTE 1

// ov12890 specs list
#define OV12890_8M_10BIT_LINEAR_MODE   1
#define OV12890_12M_10BIT_LINEAR_MODE  2

xmedia_s32 ov12890_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 ov12890_i2c_exit(xmedia_u32 dev);
xmedia_s32 ov12890_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 ov12890_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 ov12890_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 ov12890_init_image(xmedia_u32 dev, xmedia_u8 img_mode);
xmedia_s32 ov12890_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);

#ifdef __cplusplus
}
#endif

#endif //__OV12890_CTRL_H__
