#ifndef _IMX258_COMM_H_
#define _IMX258_COMM_H_

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Imx415 Register Address */
#define IMX258_REG_ADDR_EXP_H    0x0202
#define IMX258_REG_ADDR_EXP_L    0x0203
#define IMX258_REG_ADDR_AGAIN_H  0x0204
#define IMX258_REG_ADDR_AGAIN_L  0x0205
#define IMX258_REG_ADDR_DGAIN_H  0x020E
#define IMX258_REG_ADDR_DGAIN_L  0x020F
#define IMX258_REG_ADDR_VMAX_H   0x0340
#define IMX258_REG_ADDR_VMAX_L   0x0341
#define IMX258_REG_ADDR_HMAX_H   0x0342
#define IMX258_REG_ADDR_HMAX_L   0x0343

#define IMX258_REG_ADDR_GROUP_HOLD  0x0104

typedef enum {
    IMX258_REG_GRH_SET = 0,
    IMX258_REG_EXP_H,
    IMX258_REG_EXP_L,
    IMX258_REG_AGAIN_H,
    IMX258_REG_AGAIN_L,
    IMX258_REG_DGAIN_H,
    IMX258_REG_DGAIN_L,
    IMX258_REG_DGAIN_EX1_H,
    IMX258_REG_DGAIN_EX1_L,
    IMX258_REG_DGAIN_EX2_H,
    IMX258_REG_DGAIN_EX2_L,
    IMX258_REG_DGAIN_EX3_H,
    IMX258_REG_DGAIN_EX3_L,
    IMX258_REG_VMAX_H,
    IMX258_REG_VMAX_L,
    IMX258_REG_GRH_CLEAR,
    IMX258_REG_MAX_NUM
}imx258_reg_info;

#define IMX258_LINEAR_REG_INFO_MAX_NUM   IMX258_REG_MAX_NUM

/****************************************************************************
 * local variables                                                            *
 ****************************************************************************/
#define IMX258_FULL_LINES_MAX          0xFFFF
#define IMX258_FULL_LINES_MAX_2TO1_WDR 0xFF6

#define IMX258_VMAX_13M_LINEAR 0xc50
#define IMX258_VMAX_2M_LINEAR  0x5f9
#define IMX258_EXP_OFFSET      20

#ifdef __cplusplus
}
#endif

#endif
