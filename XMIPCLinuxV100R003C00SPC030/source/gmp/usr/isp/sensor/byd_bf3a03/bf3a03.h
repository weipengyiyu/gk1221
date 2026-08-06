#ifndef __BF3A03_H__
#define __BF3A03_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// sensor fps mode
#define BF3A03_FULL_LINES_MAX      0x7FFF // 未找到vmax对应的寄存器
#define BF3A03_VMAX_640X480_LINEAR 0x465 // 未找到vmax对应的寄存器
#define BF3A03_EXP_OFFSET_LINEAR   6

// #define BF3A03_REG_ADDR_EXP_H    0x3e00
// #define BF3A03_REG_ADDR_EXP_M    0x3e01
// #define BF3A03_REG_ADDR_EXP_L    0x3e02
// #define BF3A03_REG_ADDR_AGAIN    0x3e09
// #define BF3A03_REG_ADDR_DGAIN_H  0x3e06
// #define BF3A03_REG_ADDR_DGAIN_L  0x3e07
// #define BF3A03_REG_ADDR_VMAX_H   0x320e
// #define BF3A03_REG_ADDR_VMAX_L   0x320f

typedef enum {
    // BF3A03_REG_EXP_H = 0,
    // BF3A03_REG_EXP_M,
    // BF3A03_REG_EXP_L,
    // BF3A03_REG_AGAIN,
    // BF3A03_REG_DGAIN_H,
    // BF3A03_REG_DGAIN_L,
    // BF3A03_REG_VMAX_H,
    // BF3A03_REG_VMAX_L,
    BF3A03_REG_MAX_NUM
} bf3a03_reg_info;

#ifdef __cplusplus
}
#endif

#endif // __BF3A03_H__
