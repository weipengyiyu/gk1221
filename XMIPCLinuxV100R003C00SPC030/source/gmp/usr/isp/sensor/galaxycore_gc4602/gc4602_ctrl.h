#ifndef __GC4602_CTRL_H__
#define __GC4602_CTRL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GC4602_I2C_ADDR  0x62
#define GC4602_ADDR_BYTE 2
#define GC4602_DATA_BYTE 1

// gc4602 specs list
#define GC4602_4M_10BIT_LINEAR_MODE 1

xmedia_s32 gc4602_i2c_init(xmedia_u32 dev, xmedia_s8 i2c_dev, xmedia_u32 i2c_addr);
xmedia_s32 gc4602_i2c_exit(xmedia_u32 dev);
xmedia_s32 gc4602_read_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 *data);
xmedia_s32 gc4602_write_reg(xmedia_u32 dev, xmedia_u32 addr, xmedia_u32 data);
xmedia_s32 gc4602_set_mirror_flip(xmedia_u32 dev, xmedia_bool mirror_en, xmedia_bool flip_en);
xmedia_s32 gc4602_init_image(xmedia_u32 dev, xmedia_u8 img_mode, xmedia_sensor_work_mode work_mode);
xmedia_s32 gc4602_set_slave_addr(xmedia_u32 dev, xmedia_u32 slave_addr);
xmedia_void gc4602_delay_ms(xmedia_s32 ms);

#ifdef __cplusplus
}
#endif

#endif
