#ifndef __SC202CS_H__
#define __SC202CS_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// sensor fps mode
#define SC202CS_FULL_LINES_MAX      0x7FFF
#define SC202CS_VMAX_2M_1200_LINEAR 1442
#define SC202CS_EXP_OFFSET_LINEAR   6

#define SC202CS_REG_ADDR_EXP_H    0x3e00
#define SC202CS_REG_ADDR_EXP_M    0x3e01
#define SC202CS_REG_ADDR_EXP_L    0x3e02
#define SC202CS_REG_ADDR_AGAIN_H  0x3e08
#define SC202CS_REG_ADDR_AGAIN_L  0x3e09
#define SC202CS_REG_ADDR_DGAIN_H  0x3e06
#define SC202CS_REG_ADDR_DGAIN_L  0x3e07
#define SC202CS_REG_ADDR_VMAX_H   0x320e
#define SC202CS_REG_ADDR_VMAX_L   0x320f

typedef enum {
    SC202CS_REG_EXP_H = 0,
    SC202CS_REG_EXP_M,
    SC202CS_REG_EXP_L,
    SC202CS_REG_AGAIN_H,
    SC202CS_REG_AGAIN_L,
    SC202CS_REG_DGAIN_H,
    SC202CS_REG_DGAIN_L,
    SC202CS_REG_VMAX_H,
    SC202CS_REG_VMAX_L,
    SC202CS_REG_MAX_NUM
} sc202cs_reg_info;

#ifdef __cplusplus
}
#endif

#endif // __SC202CS_H__