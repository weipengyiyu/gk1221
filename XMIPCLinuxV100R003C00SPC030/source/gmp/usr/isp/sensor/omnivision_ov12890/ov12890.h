#ifndef __OV12890_H__
#define __OV12890_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// sensor fps mode
#define OV12890_FULL_LINES_MAX      0xFFFF
#define OV12890_VMAX_8M_LINEAR      0x092C
#define OV12890_VMAX_12M_LINEAR     0x0D06
#define OV12890_EXP_OFFSET_LINEAR   36

#define OV12890_REG_ADDR_EXP_H    0x3501
#define OV12890_REG_ADDR_EXP_L    0x3502
#define OV12890_REG_ADDR_AGAIN_H  0x3508
#define OV12890_REG_ADDR_AGAIN_L  0x3509
//#define OV12890_REG_ADDR_DGAIN_H  0x350A
//#define OV12890_REG_ADDR_DGAIN_L  0x350B
#define OV12890_REG_ADDR_VMAX_H   0x380E
#define OV12890_REG_ADDR_VMAX_L   0x380F

typedef enum {
    OV12890_REG_EXP_H = 0,
    OV12890_REG_EXP_L,
    OV12890_REG_AGAIN_H,
    OV12890_REG_AGAIN_L,
//    OV12890_REG_DGAIN_H,
//    OV12890_REG_DGAIN_L,
    OV12890_REG_VMAX_H,
    OV12890_REG_VMAX_L,
    OV12890_REG_MAX_NUM
} ov12890_reg_info;

#ifdef __cplusplus
}
#endif

#endif // __OV12890_H__
