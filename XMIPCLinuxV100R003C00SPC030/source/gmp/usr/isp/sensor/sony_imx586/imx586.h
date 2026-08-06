#ifndef __IMX586_COMM_H__
#define __IMX586_COMM_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* IMX586 Register Address */
#define IMX586_REG_ADDR_GROUP_HOLD 0x0104 // grouped param hold
#define IMX586_REG_ADDR_EXP_H      0x0202 // [7:0]
#define IMX586_REG_ADDR_EXP_L      0x0203 // [7:0]
#define IMX586_REG_ADDR_AGAIN_H    0x0204 // [1:0]
#define IMX586_REG_ADDR_AGAIN_L    0x0205 // [7:0]
#define IMX586_REG_ADDR_DGAIN_H    0x020e // [7:0]
#define IMX586_REG_ADDR_DGAIN_L    0x020f // [7:0]
#define IMX586_REG_ADDR_VMAX_H     0x0340 // [7:0]
#define IMX586_REG_ADDR_VMAX_L     0x0341 // [7:0]

typedef enum {
    IMX586_REG_GROUP_HOLD_START = 0,
    IMX586_REG_EXP_H,
    IMX586_REG_EXP_L,
    IMX586_REG_AGAIN_H,
    IMX586_REG_AGAIN_L,
    IMX586_REG_DGAIN_H,
    IMX586_REG_DGAIN_L,
    IMX586_REG_VMAX_H,
    IMX586_REG_VMAX_L,
    IMX586_REG_GROUP_HOLD_END,
    IMX586_REG_MAX_NUM
} imx586_reg_info;

#ifdef __cplusplus
}
#endif

#endif
