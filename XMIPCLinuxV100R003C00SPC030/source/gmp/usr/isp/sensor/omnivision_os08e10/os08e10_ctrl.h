#ifndef __OS08E10_CTRL_H__
#define __OS08E10_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OS08E10_I2C_ADDR  0x78
#define OS08E10_ADDR_BYTE 1
#define OS08E10_DATA_BYTE 1

// os08e10 specs list
#define OS08E10_8M_30FPS_10BIT_LINEAR_MODE 1 // 3840x2160x30fps

xmedia_s32 os08e10_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 os08e10_i2c_exit(xmedia_u32 dev);
xmedia_s32 os08e10_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 os08e10_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 os08e10_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 os08e10_init_image(xmedia_u32 dev, xmedia_u8 img_mode);

#ifdef __cplusplus
}
#endif

#endif //__OS08E10_CTRL_H__
