#include "media_comm.h"
#include <pwm.h>

#define MCU_CPU_SYNC_REG      0x1202014c
#define MCU_END_VALUE         0xbeef0002
#define MCU_EXIT_VALUE        0xbeef0003

#define PWM_R_LED_NUM   13
#define PWM_R_LED_REG   0x11980060
#define PWM_R_LED_VALUE 0x1403
#define PWM_ENABLE_REG  0x1198004C

STAGE1_FUNC xmedia_void media_comm_write_reg(xmedia_u32 addr, xmedia_u32 value)
{
    *((xmedia_u32 *)addr) = value;
}

STAGE1_FUNC xmedia_u32 media_comm_read_reg(xmedia_u32 addr)
{
    return *((xmedia_u32 *)addr);
}

xmedia_bool media_comm_get_mcu_end_signal()
{
    if (MCU_END_VALUE == media_comm_read_reg(MCU_CPU_SYNC_REG))
    {
        return XMEDIA_TRUE;
    }

    return XMEDIA_FALSE;
}

xmedia_void media_comm_set_mcu_exit_signal()
{
    media_comm_write_reg(MCU_CPU_SYNC_REG, MCU_EXIT_VALUE);
}

#ifdef CONFIG_MEDIA_SAMPLE_QUICKSTART
xmedia_s32 media_comm_infrared_init()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    //set pinmux
    media_comm_write_reg(PWM_R_LED_REG, PWM_R_LED_VALUE);

    //duty_cycle_us > 0, is smaller the light brighter 
    s32Ret = pwm_config(PWM_R_LED_NUM, 1, 100);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("dudu debug pwm config fail \n");
        return s32Ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 media_comm_set_infrared(LIGHT_STATUS state)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;

    if (state == LIGHT_STATUS_NIGHT) {
        media_comm_write_reg(PWM_ENABLE_REG, 1 << 8);
        return pwm_enable(PWM_R_LED_NUM);
    } else if (state == LIGHT_STATUS_DAY) {
        return pwm_disable(PWM_R_LED_NUM);
    }

    return s32Ret;
}

xmedia_s32 media_comm_set_ir_cut_state(xmedia_s32 vi_dev, LIGHT_STATUS state)
{
    if (vi_dev == 0 || vi_dev == 1) {
        media_comm_write_reg(0x112C00BC,0x1400);
        media_comm_write_reg(0x112C00C0,0x1400);

        if (state == LIGHT_STATUS_DAY) {
            media_comm_write_reg(0x120B2400,0x03);
            media_comm_write_reg(0x120B200C,0x02);
        } else if (state == LIGHT_STATUS_NIGHT){
            media_comm_write_reg(0x120B2400,0x03);
            media_comm_write_reg(0x120B200C,0x01);
        } else {
            return XMEDIA_FAILURE;
        }
    } else if (vi_dev == 2 || vi_dev == 3) {
        media_comm_write_reg(0x112C00C8,0x1400);
        media_comm_write_reg(0x112C00CC,0x1400);

        if (state == LIGHT_STATUS_DAY) {
            media_comm_write_reg(0x120B5400,0x03);
            media_comm_write_reg(0x120B500C,0x02);
        } else if (state == LIGHT_STATUS_NIGHT){
            media_comm_write_reg(0x120B5400,0x03);
            media_comm_write_reg(0x120B500C,0x01);
        } else {
            return XMEDIA_FAILURE;
        }
    }

    if (vi_dev == 0 || vi_dev == 1) {
        media_comm_write_reg(0x120B2400,0x00);
        media_comm_write_reg(0x120B200C,0x00);
    } else if (vi_dev == 2 || vi_dev == 3) {
        media_comm_write_reg(0x120B5400,0x00);
        media_comm_write_reg(0x120B500C,0x00);
    }

    return XMEDIA_SUCCESS;
}
#endif
