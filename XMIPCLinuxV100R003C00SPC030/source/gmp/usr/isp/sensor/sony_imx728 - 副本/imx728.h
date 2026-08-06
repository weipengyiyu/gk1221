#ifndef _IMX728_COMM_H_
#define _IMX728_COMM_H_

#include "sns_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// Imx728 Register Address
// #define IMX728_REG_ADDR_SHR0_H   0x3050
// #define IMX728_REG_ADDR_SHR0_M   0x3051
// #define IMX728_REG_ADDR_SHR0_L   0x3052
// #define IMX728_REG_ADDR_GAIN     0x3070 //增益调节
// #define IMX728_REG_ADDR_HCG      0x3030 //LCG与HCG的设置
// #define IMX728_REG_ADDR_VMAX_H   0x3028
// #define IMX728_REG_ADDR_VMAX_M   0x3029
// #define IMX728_REG_ADDR_VMAX_L   0x302A
// #define IMX728_REG_ADDR_SHR1_H   0x3054
// #define IMX728_REG_ADDR_SHR1_M   0x3055
// #define IMX728_REG_ADDR_SHR1_L   0x3056
// #define IMX728_REG_ADDR_RHS1_H   0x3060
// #define IMX728_REG_ADDR_RHS1_M   0x3061
// #define IMX728_REG_ADDR_RHS1_L   0x3062
// #define IMX728_REG_ADDR_HCG_SEL1 0x3031
// #define IMX728_REG_ADDR_HCG_SEL2 0x3032
// #define IMX728_HMAX_ADDR         0x302c
// #define IMX728_8M_WDR_BRL        2200


/* IMX728 Register Address */
#define IMX728_EXPO_SP1_L_ADDR          0x98DC   
#define IMX728_EXPO_SP1_H_ADDR          0x98DD

#define IMX728_EXPO_SP2_L_ADDR          0x98E4
#define IMX728_EXPO_SP2_H_ADDR          0x98E5 ////////98E0,98E8 0x1: In lines0x3: In ??sec0x4: In frames

//#define IMX728_EXPO_SP1VS_L_ADDR        0x98EC
//#define IMX728_EXPO_SP1VS_H_ADDR        0x98ED


#define IMX728_AGAIN_SP1HCG_L_ADDR      0x98F8
#define IMX728_AGAIN_SP1HCG_H_ADDR      0x98F9

//#define IMX728_AGAIN_SP1LCG_L_ADDR      0x98FC
//#define IMX728_AGAIN_SP1LCG_H_ADDR      0x98FD

//#define IMX728_AGAIN_SP1EC_L_ADDR      0x9900
//#define IMX728_AGAIN_SP1EC_H_ADDR      0x9901

//#define IMX728_AGAIN_SP2_L_ADDR        0x9904
//#define IMX728_AGAIN_SP2_H_ADDR        0x9905

//#define IMX728_AGAIN_SP1VS_L_ADDR      0x9908
//#define IMX728_AGAIN_SP1VS_H_ADDR      0x9909
//#define IMX728_AGAIN_UNIT_ADDR         0X991F   //0x0: 0.1 [dB]
//#define IMX728_ISPGAIN_UNIT_ADDR       0X9920  //0x0: 0.1 [dB]
#define IMX728_DGAIN_L_ADDR               0x9918
#define IMX728_DGAIN_H_ADDR               0x9919

#define IMX728_VMAX_L_ADDR                0x6140
#define IMX728_VMAX_H_ADDR                0x6141

#define IMX728_PAGE_ADDR                  0XFFFF





typedef enum {
    // IMX728_REG_SHR0_H = 0,
    // IMX728_REG_SHR0_M,
    // IMX728_REG_SHR0_L,
    // IMX728_REG_GAIN,
    // IMX728_REG_HCG,
    // IMX728_REG_VMAX_H,
    // IMX728_REG_VMAX_M,
    // IMX728_REG_VMAX_L,
    // IMX728_REG_L_MAX_NUM,

    // // short frame reg info from here
    // IMX728_REG_SHR1_H = IMX728_REG_L_MAX_NUM,
    // IMX728_REG_SHR1_M,
    // IMX728_REG_SHR1_L,
    // IMX728_REG_RHS1_H,
    // IMX728_REG_RHS1_M,
    // IMX728_REG_RHS1_L,
    // IMX728_REG__HCG_SEL1,
    // IMX728_REG__HCG_SEL2,
    // IMX728_REG_MAX_NUM

    IMX728_EXPO_SP1_L_IDX=0,
    IMX728_EXPO_SP1_H_IDX,	
    IMX728_EXPO_SP2_L_IDX,
    IMX728_EXPO_SP2_H_IDX,
    IMX728_AGAIN_SP1HCG_L_IDX,
    IMX728_AGAIN_SP1HCG_H_IDX,
    IMX728_DGAIN_L_IDX,
    IMX728_DGAIN_H_IDX,
    IMX728_VMAX_L_IDX,
    IMX728_VMAX_H_IDX,
    IMX728_PAGE_IDX,
    IMX728_REG_MAX_NUM


}imx728_reg_info;

typedef struct {
    xmedia_u8  hcg;
    xmedia_u32 brl;
    xmedia_u32 rhs1_max;
    xmedia_u32 rhs2_max;
} imx728_state_s;

// #define IMX728_LINEAR_REG_INFO_MAX_NUM   IMX728_REG_L_MAX_NUM
#define IMX728_2TO1_WDR_REG_INFO_MAX_NUM IMX728_REG_MAX_NUM

// local variables
#define IMX728_FULL_LINES_MAX          0xFFFFF
#define IMX728_FULL_LINES_MAX_BUILT_IN_WDR 0xffff

#define IMX728_INCREASE_LINES 0  /* make real fps less than stand fps because NVR require */
#define IMX728_VMAX_8M30_LINEAR    (2400 + IMX728_INCREASE_LINES)//
#define IMX728_VMAX_8M30_WDR       (2400 + IMX728_INCREASE_LINES)//


extern  sensor_context *g_imx728_ctx[XMEDIA_SENSOR_DEV_MAX_NUM];
#define IMX728_GET_CTX(dev, ctx) ctx = g_imx728_ctx[dev]




#ifdef __cplusplus
}
#endif

#endif
