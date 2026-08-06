#ifndef _IMX378_COMM_H_
#define _IMX378_COMM_H_

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Imx415 Register Address */
#define IMX378_REG_ADDR_EXP_H     (0x0202)
#define IMX378_REG_ADDR_EXP_L     (0x0203)
#define IMX378_REG_ADDR_AGAIN_H   (0x0204)
#define IMX378_REG_ADDR_AGAIN_L   (0x0205)
#define IMX378_REG_ADDR_DGAIN_H   (0x020E)
#define IMX378_REG_ADDR_DGAIN_L   (0x020F)
#define IMX378_REG_ADDR_VMAX_H    (0x0340)
#define IMX378_REG_ADDR_VMAX_L    (0x0341)

#define IMX378_REG_ADDR_GROUP_HOLD  (0x0104)
#define IMX378_REG_ADDR_CIT_LSHIFT  (0x3100)

typedef enum {
    IMX378_REG_GRH_SET = 0,
    IMX378_REG_EXP_H,
    IMX378_REG_EXP_L,
    IMX378_REG_AGAIN_H,
    IMX378_REG_AGAIN_L,
    IMX378_REG_DGAIN_H,
    IMX378_REG_DGAIN_L,
    IMX378_REG_VMAX_H,
    IMX378_REG_VMAX_L,
    IMX378_REG_GRH_CLEAR,
    IMX378_REG_MAX_NUM
}imx378_reg_info;

#define IMX378_LINEAR_REG_INFO_MAX_NUM   IMX378_REG_MAX_NUM

/****************************************************************************
 * local variables                                                            *
 ****************************************************************************/
#define IMX378_FULL_LINES_MAX           0xFFFF
#define IMX378_FULL_LINES_MAX_2TO1_WDR  4086

#define IMX378_VMAX_12M_LINEAR  3500
#define IMX378_VMAX_8M_LINEAR   3500 // 原序列中hmax=6400;vmax=4375;因为全在线有问题，所以修改
#define IMX378_VMAX_2M_LINEAR   2000
#define IMX378_EXP_OFFSET       20

#ifdef __cplusplus
}
#endif

#endif
