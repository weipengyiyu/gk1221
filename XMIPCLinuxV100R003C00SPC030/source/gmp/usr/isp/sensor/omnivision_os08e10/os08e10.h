#ifndef __OS08E10_H__
#define __OS08E10_H__

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif
#define OS08E10_FULL_LINES_MAX 0x1FFFF
#define OS08E10_VMAX_8M_LINEAR 2380
#define OS08E10_EXP_OFFSET     (8 * 4) // add_delay_num p1:0x7 Bit[3:0]

// exp/again/dgain delay frame number N+2
#define OS08E10_REG_ADDR_EXP_H   0x02
#define OS08E10_REG_ADDR_EXP_M   0x03
#define OS08E10_REG_ADDR_EXP_L   0x04
#define OS08E10_REG_ADDR_AGAIN   0x24 // 1x~15.5x: 1/16
#define OS08E10_REG_ADDR_DGAIN_H 0x21 // 1x ~ 64x: 1/64
#define OS08E10_REG_ADDR_DGAIN_L 0x22

// read only
#define OS08E10_REG_ADDR_VMAX_H 0x34
#define OS08E10_REG_ADDR_VMAX_M 0x35
#define OS08E10_REG_ADDR_VMAX_L 0x36

#define OS08E10_REG_ADDR_VBLANK_H    0x05
#define OS08E10_REG_ADDR_VBLANK_L    0x06
#define OS08E10_REG_ADDR_TRIGGER     0x01
#define OS08E10_REG_ADDR_PAGE_SELECT 0xfd

typedef enum {
    OS08E10_REG_PAGE_SELECT = 0,
    OS08E10_REG_EXP_H,
    OS08E10_REG_EXP_M,
    OS08E10_REG_EXP_L,
    OS08E10_REG_AGAIN,
    OS08E10_REG_DGAIN_H,
    OS08E10_REG_DGAIN_L,
    OS08E10_REG_VBLANK_H,
    OS08E10_REG_VBLANK_L,
    OS08E10_REG_TRIGGER,
    OS08E10_REG_MAX_NUM
} os08e10_reg_index;

xmedia_void os08e10_delay_ms(xmedia_u32 ms);

#ifdef __cplusplus
}
#endif

#endif // __OS08E10_H__