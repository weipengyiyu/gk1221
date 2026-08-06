/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_COMM_VDEC_H__
#define __SAMPLE_COMM_VDEC_H__

#include <pthread.h>

#include "common.h"
#include "defines.h"
#include "math_fun.h"
#include "xmedia_mmz.h"
#include "xmedia_sys.h"
#include "xmedia_type.h"
#include "xmedia_vb.h"
#include "xmedia_vdec.h"
#include "xmedia_vo.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define CHECK_CHN_RET(express, chn, name)                                                                                       \
    do {                                                                                                                        \
        xmedia_s32 ret;                                                                                                         \
        ret = express;                                                                                                          \
        if (XMEDIA_SUCCESS != ret) {                                                                                            \
            printf("\033[0;31m%s chn %d failed at %s: LINE: %d with %#x!\033[0;39m\n", name, chn, __FUNCTION__, __LINE__, ret); \
            fflush(stdout);                                                                                                     \
            return ret;                                                                                                         \
        }                                                                                                                       \
    } while (0)

/*******************************************************
    enum define
*******************************************************/
typedef enum {
    THREAD_CTRL_START,
    THREAD_CTRL_PAUSE,
    THREAD_CTRL_STOP,
} thread_contrl;

typedef struct {
    FILE *es_file;
    xmedia_s32 chn_id;
    xmedia_payload_type type;
    xmedia_vdec_send_mode send_mode;
    xmedia_s32 milli_sec;
    xmedia_s32 interval_time;
    thread_contrl thread_ctrl;
    xmedia_u64 pts_init;
    xmedia_u64 pts_increase;
    xmedia_bool circle_send;
    xmedia_u8 *tmp_buf_vir;
    xmedia_u32 tmp_buf_size;
    xmedia_bool eos_flag;
    xmedia_bool shear_read_stm_flag;

} vdec_thread_param;

typedef struct {
    xmedia_vdec_chn_attr chn_attr;
} sample_vdec_attr;

typedef enum
{
    SAMPLE_VDEC_DISP_MODE_NULL = 0,
    SAMPLE_VDEC_DISP_MODE_VPSS_VO_DRV,
    SAMPLE_VDEC_DISP_MODE_VPSS_VO_USER,
    SAMPLE_VDEC_DISP_MODE_MAX,
} sample_vdec_disp_mode;

/*******************************************************
    function announce
*******************************************************/
xmedia_s32 sample_comm_vdec_init(xmedia_void);
xmedia_s32 sample_comm_vdec_exit(xmedia_void);
xmedia_void sample_comm_vdec_exit_vb_pool(xmedia_void);
xmedia_void sample_comm_vdec_cmd_ctrl(xmedia_s32 chn_num, vdec_thread_param *thread_param);
xmedia_void sample_comm_vdec_start_send_stream(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *stm_thread);
xmedia_void sample_comm_vdec_stop_send_stream(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *stm_thread);
xmedia_void *sample_comm_vdec_send_stream(xmedia_void *param);
xmedia_void sample_comm_vdec_start_get_pic(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *frm_thread);
xmedia_void sample_comm_vdec_stop_get_pic(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *frm_thread);
xmedia_void sample_comm_vdec_start_get_usd(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *usd_thread);
xmedia_void sample_comm_vdec_stop_get_usd(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *usd_thread);
xmedia_s32 sample_comm_vdec_init_vb_pool(xmedia_u32 chn_num, sample_vdec_attr *vdec_attr);
xmedia_s32 sample_comm_vdec_start(xmedia_s32 chn_num, sample_vdec_attr *vdec_attr);
xmedia_s32 sample_comm_vdec_stop(xmedia_s32 chn_num);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __SAMPLE_COMM_VDEC_H__ */
