#ifndef __SC485SL_H__
#define __SC485SL_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC485SL_REG_ADDR_EXP_HIGHER      0x3E20
#define SC485SL_REG_ADDR_EXP_H           0x3E00
#define SC485SL_REG_ADDR_EXP_M           0x3E01
#define SC485SL_REG_ADDR_EXP_L           0x3E02
#define SC485SL_REG_ADDR_DGAIN_H         0x3E06
#define SC485SL_REG_ADDR_DGAIN_L         0x3E07
#define SC485SL_REG_ADDR_AGAIN_H         0x3E08
#define SC485SL_REG_ADDR_AGAIN_L         0x3E09
#define SC485SL_REG_ADDR_VMAX_HIGHER     0x326D
#define SC485SL_REG_ADDR_VMAX_H          0x320E
#define SC485SL_REG_ADDR_VMAX_L          0x320F

#define SC485SL_FRAME_RATE_MIN      0x3DB8 //Min:3fps
#define EXP_OFFSET_LINEAR           8
#define SC485SL_EXP_MAX_DEFAULT    0x180

typedef enum {
    SC485SL_REG_EXP_HIGHER = 0,
    SC485SL_REG_EXP_H,
    SC485SL_REG_EXP_M,
    SC485SL_REG_EXP_L,
    SC485SL_REG_DGC_H,
    SC485SL_REG_DGC_L,
    SC485SL_REG_AGC_H,
    SC485SL_REG_AGC_L,
    SC485SL_REG_VMAX_HIGHER,
    SC485SL_REG_VMAX_H,
    SC485SL_REG_VMAX_L,
    SC485SL_REG_L_MAX_NUM
} sc485sl_reg_info;

#define SC485SL_VMAX_4M_4LANE_LINEAR 0x62c
#define SC485SL_VMAX_4M_2LANE_LINEAR 0x708
#define SC485SL_FULL_LINES_MAX       0xFFFFF

#ifdef __cplusplus
}
#endif

#endif // __SC485SL_H__
