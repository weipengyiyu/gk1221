#ifndef _IMX664_COMM_H_
#define _IMX664_COMM_H_

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Imx415 Register Address */
#define IMX664_REG_ADDR_EXP_H     (0x3052)
#define IMX664_REG_ADDR_EXP_M     (0x3051)
#define IMX664_REG_ADDR_EXP_L     (0x3050)
#define IMX664_REG_ADDR_PGC_H     (0x3071)
#define IMX664_REG_ADDR_PGC_L     (0x3070)
#define IMX664_REG_ADDR_HCG       (0x3030)
#define IMX664_REG_ADDR_VMAX_H    (0x302A)
#define IMX664_REG_ADDR_VMAX_M    (0x3029)
#define IMX664_REG_ADDR_VMAX_L    (0x3028)


typedef enum {
    IMX664_REG_EXP_L,
    IMX664_REG_EXP_M,
    IMX664_REG_EXP_H,
    IMX664_REG_PGC_L,
    IMX664_REG_PGC_H,
//    IMX664_REG_HCG,
    IMX664_REG_VMAX_L,
    IMX664_REG_VMAX_M,
    IMX664_REG_VMAX_H,
    IMX664_REG_MAX_NUM
}imx664_reg_info;

#define IMX664_LINEAR_REG_INFO_MAX_NUM   IMX664_REG_MAX_NUM

/****************************************************************************
 * local variables                                                            *
 ****************************************************************************/
#define IMX664_FULL_LINES_MAX           0xFFFFF
#define IMX664_FULL_LINES_MAX_2TO1_WDR  0x8AA  /* considering the YOUT_SIZE and bad frame */

#define IMX664_VMAX_1M_LINEAR   825
#define IMX664_VMAX_4M_LINEAR   1650
#define IMX664_EXP_OFFSET       2


#ifdef __cplusplus
}
#endif

#endif
