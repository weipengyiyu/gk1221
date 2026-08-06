#ifndef _IMX766_COMM_H_
#define _IMX766_COMM_H_

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Imx415 Register Address */
#define IMX766_REG_ADDR_EXP_H     (0x0202)
#define IMX766_REG_ADDR_EXP_L     (0x0203)
#define IMX766_REG_ADDR_AGAIN_H   (0x0204)
#define IMX766_REG_ADDR_AGAIN_L   (0x0205)
#define IMX766_REG_ADDR_DGAIN_H   (0x020E)
#define IMX766_REG_ADDR_DGAIN_L   (0x020F)
#define IMX766_REG_ADDR_VMAX_H    (0x0340)
#define IMX766_REG_ADDR_VMAX_L    (0x0341)

#define IMX766_REG_ADDR_GROUP_HOLD  (0x0104)
#define IMX766_REG_ADDR_CIT_LSHIFT  (0x3100)

typedef enum {
    IMX766_REG_GRH_SET = 0,
    IMX766_REG_EXP_H,
    IMX766_REG_EXP_L,
    IMX766_REG_AGAIN_H,
    IMX766_REG_AGAIN_L,
    IMX766_REG_DGAIN_H,
    IMX766_REG_DGAIN_L,
    IMX766_REG_VMAX_H,
    IMX766_REG_VMAX_L,
    IMX766_REG_GRH_CLEAR,
    IMX766_REG_MAX_NUM
}imx766_reg_info;

#define IMX766_LINEAR_REG_INFO_MAX_NUM   IMX766_REG_MAX_NUM

/****************************************************************************
 * local variables                                                            *
 ****************************************************************************/
#define IMX766_FULL_LINES_MAX           0xFFFF
#define IMX766_FULL_LINES_MAX_2TO1_WDR  4086

#define IMX766_VMAX_12M_LINEAR  3164
#define IMX766_EXP_OFFSET       48
#define IMX766_EXP_SHIFT        1


#ifdef __cplusplus
}
#endif

#endif
