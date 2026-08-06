#ifndef __GC4602_H__
#define __GC4602_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GC4602_REG_EXP_ADDR_H      0x0202 // Shutter-time[13:8]
#define GC4602_REG_EXP_ADDR_L      0x0203 // Shutter-time[7:0]
#define GC4602_REG_DGAIN_ADDR_H    0x0064 // digital-gain[13:8]
#define GC4602_REG_DGAIN_ADDR_L    0x0065 // digital-gain[7:0]
#define GC4602_REG_AGAIN_ADDR_H    0x02aa // Analog-gain[12:8]
#define GC4602_REG_AGAIN_ADDR_L    0x02ab // Analog-gain[7:0]
#define GC4602_REG_AGAIN_COL_ADDR  0x02a9
#define GC4602_REG_AGAIN_EXT0_ADDR 0x14ac
#define GC4602_REG_AGAIN_EXT1_ADDR 0x1467
#define GC4602_REG_AGAIN_EXT2_ADDR 0x1468
#define GC4602_REG_AGAIN_EXT3_ADDR 0x00a8
#define GC4602_REG_AGAIN_EXT4_ADDR 0x00a9
#define GC4602_REG_AGAIN_EXT5_ADDR 0x02cd
#define GC4602_REG_VMAX_ADDR_H     0x0340 // Vmax[13:8]
#define GC4602_REG_VMAX_ADDR_L     0x0341 // Vmax[7:0]

#define GC4602_4M_VMAX_LINEAR 0x640

typedef enum {
    GC4602_REG_EXP_L = 0,
    GC4602_REG_EXP_H,
    GC4602_REG_AGC_L,
    GC4602_REG_AGC_H,
    GC4602_REG_DGC_H,  // 必须得先配置 dgain 高位寄存器，然后再配置低位寄存器
    GC4602_REG_DGC_L,
    GC4602_REG_AGC_COL,
    GC4602_REG_AGC_EXT0,
    GC4602_REG_AGC_EXT1,
    GC4602_REG_AGC_EXT2,
    GC4602_REG_AGC_EXT3,
    GC4602_REG_AGC_EXT4,
    GC4602_REG_AGC_EXT5,
    GC4602_REG_VMAX_H, // 必须得先配置 vmax 高位寄存器，然后再配置低位寄存器
    GC4602_REG_VMAX_L,
    GC4602_REG_MAX_NUM
} gc4602_reg_info;

#define GC4602_FULL_LINES_MAX 0x3FFF

#ifdef __cplusplus
}
#endif

#endif //__GC4602_H__
