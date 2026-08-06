#ifndef __SC2331_H__
#define __SC2331_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// sensor fps mode
#define SC2331_FULL_LINES_MAX      0x7FFF
#define SC2331_VMAX_2M_1080_LINEAR 0x4cb

#define SC2331_EXP_OFFSET_LINEAR 13

// the value of the sc2331 exposure register is in half line units, (<< 1) for AE calculation, (>> 1) for EXP reg
#define SC2331_EXP_SHIFT 1

#define SC2331_REG_ADDR_EXP_H    0x3e00
#define SC2331_REG_ADDR_EXP_M    0x3e01
#define SC2331_REG_ADDR_EXP_L    0x3e02
#define SC2331_REG_ADDR_DGAIN_H  0x3e06
#define SC2331_REG_ADDR_DGAIN_L  0x3e07
#define SC2331_REG_ADDR_AGAIN    0x3e08
#define SC2331_REG_ADDR_VMAX_H   0x320e
#define SC2331_REG_ADDR_VMAX_L   0x320f

typedef enum {
    SC2331_REG_EXP_H = 0,
    SC2331_REG_EXP_M,
    SC2331_REG_EXP_L,
    SC2331_REG_AGAIN,
    SC2331_REG_DGAIN_H,
    SC2331_REG_DGAIN_L,
    SC2331_REG_VMAX_H,
    SC2331_REG_VMAX_L,
    SC2331_REG_MAX_NUM
} sc2331_reg_info;

#ifdef __cplusplus
}
#endif

#endif // __SC2331_H__
