#ifndef __MEDIA_COMM_H__
#define __MEDIA_COMM_H__

#include <stdio.h>
#include "xmedia_type.h"
#include "compile.h"

#define MEDIA_ERROR 1
#define MEDIA_PRINTF 1

#define MEDIA_ERR(fmt...)   \
    do {\
       if(MEDIA_ERROR == 1)\
       {\
           puts(fmt);\
       }\
    }while(0)

#define MEDIA_PRT(fmt...)   \
    do {\
        if(MEDIA_PRINTF == 1)\
        {\
            puts(fmt);\
        }\
    }while(0)

typedef enum LIGHT_STATUS {
    LIGHT_STATUS_DAY = 0,
    LIGHT_STATUS_NIGHT,
    LIGHT_STATUS_BUTT,
} LIGHT_STATUS;

STAGE1_FUNC xmedia_void media_comm_write_reg(xmedia_u32 addr, xmedia_u32 value);
STAGE1_FUNC xmedia_u32 media_comm_read_reg(xmedia_u32 addr);
xmedia_bool media_comm_get_mcu_end_signal();
xmedia_void media_comm_set_mcu_exit_signal();

#ifdef CONFIG_MEDIA_SAMPLE_QUICKSTART
xmedia_s32 media_comm_infrared_init();
xmedia_s32 media_comm_set_infrared(LIGHT_STATUS state);
xmedia_s32 media_comm_set_ir_cut_state(xmedia_s32 vi_dev, LIGHT_STATUS state);
#endif

#endif /*__MEDIA_COMM_H__*/
