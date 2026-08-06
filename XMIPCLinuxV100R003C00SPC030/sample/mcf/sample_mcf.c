/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>

#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vi.h"
#include "sample_comm_vpss.h"
#include "sample_comm_mcf.h"
#include "sample_comm_vo.h"
#include "sample_comm_isp.h"
#include "sample_comm_vgs.h"
#include "sample_comm_venc.h"
#include "sample_comm_ircut.h"
#include "sample_comm_livestream.h"

static sample_comm_screen_type sample_vo_screen_type[MAX_SCREEN_NUM] = { SCREEN0_TYPE, SCREEN0_TYPE};
static xmedia_bool g_force_exit = XMEDIA_FALSE;

static xmedia_bool g_venc_use = XMEDIA_TRUE;

static xmedia_bool g_mcf_auto_change_mode = XMEDIA_FALSE;
static xmedia_bool g_mcf_exit = XMEDIA_FALSE;
static xmedia_mcf_calibration_mode g_mcf_calibrate_mode = XMEDIA_MCF_CALIBRATION_MODE_AFFINE;

xmedia_void sample_mcf_usage(xmedia_char *args)
{
    printf("\n"
           "***************************************************************\n"
           "Usage: %s [work_mode] [stream_mode]\n"
           "work_mode: \n"
           "    0:  mcf(two os04c10)\n"
           "    1:  mcf calibrate(two os04c10)\n"
           "    2:  mcf calibrate(read yuv)\n"
           "stream_mode: (default 1)\n"
           "    0: VO output\n"
           "    1: VENC output\n"
           "e.g: ./sample_vio 0 || ./sample_vio 0 0\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

xmedia_s32 sample_mcf_sys_init(sample_sys_config *sys_config)
{
    xmedia_s32 ret = 0;

    ret = sample_comm_sys_init(sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_sys_init failed!\n");
        return ret;
    }

    ret = sample_comm_vgs_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vgs_init failed!\n");
        return ret;
    }

    // in online-online mode,vi and vpss must be reset at the same time
    ret = sample_comm_vi_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vi_init failed!\n");
        return ret;
    }

    ret = sample_comm_vpss_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vpss_init failed!\n");
        return ret;
    }

    ret = sample_comm_mcf_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_mcf_init failed!\n");
        return ret;
    }

    ret = sample_comm_vo_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vo_init failed!\n");
        return ret;
    }

    ret = sample_comm_venc_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_init failed!\n");
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_void sample_mcf_sys_exit(void)
{
    sample_comm_venc_stop_get_stream();
    sample_comm_venc_exit();
    sample_comm_vo_exit();
    sample_comm_mcf_exit();
    sample_comm_vpss_exit();
    sample_comm_vi_exit();
    sample_comm_vgs_exit();
    sample_comm_sys_exit();
}

xmedia_void sample_mcf_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_force_exit = XMEDIA_TRUE;
    }
}

xmedia_void* sample_mcf_change_work_mode_thread(xmedia_void* args)
{
    xmedia_s32 ret;

    xmedia_s32 mcf_pipe = 0;
    xmedia_mcf_work_mode mcf_work_mode;

    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    xmedia_video_frame_info frame_info;
    xmedia_s32 milli_sec = 50000;
    xmedia_u64 isp_info_phy_addr;
    xmedia_void *isp_info_vir_addr;
    xmedia_video_isp_frame_info *isp_frame_info;
    xmedia_u32 iso;

    while (g_mcf_exit == XMEDIA_FALSE) {
        ret = xmedia_vi_acquire_chn_frame(vi_pipe, vi_chn, &frame_info, milli_sec);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vi chn frame failed !\n");
            break;
        }

        isp_info_phy_addr = frame_info.frame.priv_info.isp_info_phy_addr;
        isp_info_vir_addr = xmedia_mmz_map(isp_info_phy_addr, sizeof(xmedia_video_isp_frame_info), XMEDIA_FALSE);
        if (isp_info_vir_addr == XMEDIA_NULL) {
            xmedia_vi_release_chn_frame(vi_pipe, vi_chn, &frame_info);
            SAMPLE_PRT("map failed !\n");
            break;
        }

        isp_frame_info = (xmedia_video_isp_frame_info *)isp_info_vir_addr;
        iso = isp_frame_info->iso;

        ret = xmedia_mmz_unmap(isp_info_vir_addr);
        if (ret != XMEDIA_SUCCESS) {
            xmedia_vi_release_chn_frame(vi_pipe, vi_chn, &frame_info);
            SAMPLE_PRT("unmap failed !\n");
            break;
        }

        ret = xmedia_vi_release_chn_frame(vi_pipe, vi_chn, &frame_info);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("release vi chn frame failed !\n");
            break;
        }

        if (iso >= 5000) {
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_FUSION;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
                break;
            }
        } else {
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_COLOR;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
                break;
            }
        }
    }

    return (xmedia_void*)XMEDIA_SUCCESS;
}

static xmedia_s32 sample_mcf_transform_format(xmedia_s32 pipe, xmedia_s32 chn, xmedia_handle vb_handle,
    xmedia_video_frame_info *frame_in, xmedia_video_frame_info *frame_out)
{
    xmedia_s32 ret;
    xmedia_vb_base_info base_info = {0};
    xmedia_vb_cal_cfg cal_cfg;
    xmedia_u32 pool_id;
    xmedia_u64 phy_addr;
    xmedia_vgs_frame_info task_info;
    xmedia_video_rotation rot = XMEDIA_VIDEO_ROTATION_0;
    xmedia_s32 handle;

    base_info.align = 0;
    base_info.bit_width = frame_in->frame.bit_width;
    base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    base_info.width = frame_in->frame.width;
    base_info.height = frame_in->frame.height;
    base_info.pixel_fmt = frame_in->frame.pixel_fmt;
    base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;

    ret = xmedia_vb_get_buffer_config(&base_info, &cal_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d get buffer config failed with 0x%x\n", pipe, chn, ret);
        return ret;
    }

    phy_addr = xmedia_vb_handle_to_phy_addr(vb_handle);
    pool_id = xmedia_vb_handle_to_pool_id(vb_handle);

    memset(frame_out, 0, sizeof(xmedia_video_frame_info));
    frame_out->pool_id = pool_id;
    frame_out->mod_id = frame_in->mod_id;
    frame_out->frame.addr.y_phy_addr = phy_addr;
    frame_out->frame.addr.y_head_phy_addr = phy_addr;
    frame_out->frame.addr.c_phy_addr = phy_addr + cal_cfg.main_y_size;
    frame_out->frame.width = frame_in->frame.width;
    frame_out->frame.height = frame_in->frame.height;
    frame_out->frame.stride.y_stride = cal_cfg.main_stride;
    frame_out->frame.stride.c_stride = cal_cfg.main_stride;
    frame_out->frame.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    frame_out->frame.pixel_fmt = frame_in->frame.pixel_fmt;
    frame_out->frame.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    frame_out->frame.dynamic_range = frame_in->frame.dynamic_range;
    frame_out->frame.pts = frame_in->frame.pts;
    frame_out->frame.index = frame_in->frame.index;

    ret = xmedia_vgs_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d init failed\n", pipe, chn);
        return ret;
    }

    ret = xmedia_vgs_create_job(&handle);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d create vgs job failed\n", pipe, chn);
        xmedia_vgs_exit();
        return ret;
    }

    memcpy(&task_info.img_in, frame_in, sizeof(xmedia_video_frame_info));
    memcpy(&task_info.img_out, frame_out, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_add_task_rotation(handle, &task_info, rot);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d add vgs task failed\n", pipe, chn);
        xmedia_vgs_cancel_job(handle);
        xmedia_vgs_exit();
        return ret;
    }

    ret = xmedia_vgs_submit_job(handle);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d submit vgs job failed\n", pipe, chn);
        xmedia_vgs_cancel_job(handle);
        xmedia_vgs_exit();
        return ret;
    }

    ret = xmedia_vgs_wait_job(handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("pipe %d chn %d wait vgs job failed\n", pipe, chn);
        xmedia_vgs_exit();
        return ret;
    }

    xmedia_vgs_exit();

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_mcf_calibrate(xmedia_s32 vi_pipe0, xmedia_s32 vi_pipe1,
    xmedia_mcf_calibration_result *result)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 vi_chn = 0;
    xmedia_mcf_calibration_frame_info frame_info;
    xmedia_mcf_calibration_config config = {0};
    xmedia_s32 milli_sec = 1000;
    xmedia_video_frame_info frame0;
    xmedia_video_frame_info frame1;
    xmedia_vb_base_info base_info = {0};
    xmedia_vb_cal_cfg cal_cfg;
    xmedia_handle vb_handle0 = VB_INVALID_HANDLE;
    xmedia_handle vb_handle1 = VB_INVALID_HANDLE;

    ret = xmedia_vi_set_chn_depth(vi_pipe0, vi_chn, 1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe0);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vi_set_chn_depth(vi_pipe1, vi_chn, 1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe1);
        return XMEDIA_FAILURE;
    }

    usleep(1000000);

    ret = xmedia_vi_acquire_chn_frame(vi_pipe0, vi_chn, &frame0, milli_sec);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vi pipe%d frame failed!\n", vi_pipe0);
        goto exit1;
    }

    ret = xmedia_vi_acquire_chn_frame(vi_pipe1, vi_chn, &frame1, milli_sec);
    if (ret != XMEDIA_SUCCESS) {
        xmedia_vi_release_chn_frame(vi_pipe0, vi_chn, &frame0);
        SAMPLE_PRT("get vi pipe%d frame failed!\n", vi_pipe1);
        goto exit1;
    }

    if (frame0.frame.video_fmt != XMEDIA_VIDEO_FMT_LINEAR) {
        base_info.align = 0;
        base_info.bit_width = frame0.frame.bit_width;
        base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
        base_info.width = frame0.frame.width;
        base_info.height = frame0.frame.height;
        base_info.pixel_fmt = frame0.frame.pixel_fmt;
        base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;

        ret = xmedia_vb_get_buffer_config(&base_info, &cal_cfg);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("pipe %d chn %d get buffer config failed with 0x%x\n", vi_pipe0, vi_chn, ret);
            goto exit2;
        }

        vb_handle0 = xmedia_vb_get_block(-1, cal_cfg.vb_size, XMEDIA_NULL);
        if (vb_handle0 == VB_INVALID_HANDLE) {
            SAMPLE_PRT("pipe %d chn %d get block failed\n", vi_pipe0, vi_chn);
            goto exit2;
        }

        ret = sample_mcf_transform_format(vi_pipe0, vi_chn, vb_handle0, &frame0, &frame_info.reference_pic);
        if (ret != XMEDIA_SUCCESS) {
            goto exit3;
        }
    } else {
        memcpy(&frame_info.reference_pic, &frame0, sizeof(xmedia_video_frame_info));
    }

    if (frame1.frame.video_fmt != XMEDIA_VIDEO_FMT_LINEAR) {
        base_info.align = 0;
        base_info.bit_width = frame1.frame.bit_width;
        base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
        base_info.width = frame1.frame.width;
        base_info.height = frame1.frame.height;
        base_info.pixel_fmt = frame1.frame.pixel_fmt;
        base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;

        ret = xmedia_vb_get_buffer_config(&base_info, &cal_cfg);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("pipe %d chn %d get buffer config failed with 0x%x\n", vi_pipe1, vi_chn, ret);
            goto exit3;
        }

        vb_handle1 = xmedia_vb_get_block(-1, cal_cfg.vb_size, XMEDIA_NULL);
        if (vb_handle1 == VB_INVALID_HANDLE) {
            SAMPLE_PRT("pipe %d chn %d get block failed\n", vi_pipe1, vi_chn);
            goto exit3;
        }

        ret = sample_mcf_transform_format(vi_pipe1, vi_chn, vb_handle1, &frame1, &frame_info.correction_pic);
        if (ret != XMEDIA_SUCCESS) {
            goto exit4;
        }
    } else {
        memcpy(&frame_info.correction_pic, &frame1, sizeof(xmedia_video_frame_info));
    }

    config.mode = g_mcf_calibrate_mode;

    config.reference_rect.x = 0;
    config.reference_rect.y = 0;
    config.reference_rect.width = frame0.frame.width;
    config.reference_rect.height = frame0.frame.height;

    config.correction_rect.x = 0;
    config.correction_rect.y = 0;
    config.correction_rect.width = frame1.frame.width;
    config.correction_rect.height = frame1.frame.height;

    ret = xmedia_vi_get_chn_ldc_attr(vi_pipe1, vi_chn, &config.reference_ldc_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vi pipe%d chn ldc attr failed!\n", vi_pipe0);
        goto exit4;
    }

    ret = xmedia_vi_get_chn_ldc_attr(vi_pipe0, vi_chn, &config.correction_ldc_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vi pipe%d chn ldc attr failed!\n", vi_pipe1);
        goto exit4;
    }

    SAMPLE_PRT("start mcf calibrate with mode:%d\n", config.mode);

    ret = xmedia_mcf_calibration(&frame_info, &config, result);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("mcf calibrate failed!\n");
        goto exit4;
    }

    SAMPLE_PRT("pmf_coef: %lld %lld %lld %lld %lld %lld %lld %lld %lld\n",
        result->pmf_coef[0], result->pmf_coef[1], result->pmf_coef[2],
        result->pmf_coef[3], result->pmf_coef[4], result->pmf_coef[5],
        result->pmf_coef[6], result->pmf_coef[7], result->pmf_coef[8]);

    SAMPLE_PRT("effective rect: x:%d, y:%d, width:%u, height:%u\n",
        result->effective_rect.x, result->effective_rect.y,
        result->effective_rect.width, result->effective_rect.height);

    SAMPLE_PRT("reference_feature_num:%d, correction_feature_num:%u, match_feature_num:%u\n",
        result->feature_info.reference_feature_num, result->feature_info.correction_feature_num,
        result->feature_info.match_feature_num);

exit4:
    if (frame1.frame.video_fmt != XMEDIA_VIDEO_FMT_LINEAR) {
        xmedia_vb_release_block(vb_handle1);
    }

exit3:
    if (frame0.frame.video_fmt != XMEDIA_VIDEO_FMT_LINEAR) {
        xmedia_vb_release_block(vb_handle0);
    }

exit2:
    if (xmedia_vi_release_chn_frame(vi_pipe0, vi_chn, &frame0) != XMEDIA_SUCCESS) {
        SAMPLE_PRT("release vi pipe%d frame failed!\n", vi_pipe0);
    }

    if (xmedia_vi_release_chn_frame(vi_pipe1, vi_chn, &frame1) != XMEDIA_SUCCESS) {
        SAMPLE_PRT("release vi pipe%d frame failed!\n", vi_pipe1);
    }

exit1:
    if (xmedia_vi_set_chn_depth(vi_pipe0, vi_chn, 0) != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe0);
    }

    if (xmedia_vi_set_chn_depth(vi_pipe1, vi_chn, 0) != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe1);
    }

    return ret;
}

xmedia_s32 sample_mcf(xmedia_bool calibrate_en)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size[2] = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };
    xmedia_u32 i;
    pthread_t mcf_thread;

    xmedia_s32 vi_dev = 0;
    xmedia_s32 vi_dev1 = 2;

    xmedia_s32 vi_pipe0 = 0;
    xmedia_s32 vi_pipe1 = 1;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };
    xmedia_vi_fov_correction_attr fov_correction_attr;
    xmedia_video_ldc_attr vi_ldc_attr;

    sample_comm_sensor_type sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                            SENSOR3_TYPE, SENSOR4_TYPE };
    xmedia_u32 framerate[MAX_SENSOR_NUM] = { 0 };
    vi_sensor_info sensor_info[MAX_SENSOR_NUM] = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_isp_config isp_config1 = { 0 };
    xmedia_isp_demosaic_attr demosaic_attr;
    xmedia_awb_attr awb_attr;
    xmedia_bool mirror = XMEDIA_TRUE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 mcf_pipe = 0;
    xmedia_s32 mcf_ichn[2] = { 0, 1 };
    xmedia_s32 mcf_ochn = 0;
    sample_mcf_config mcf_config = { 0 };
    xmedia_isp_stnr_attr stnr_attr;
    xmedia_mcf_work_mode mcf_work_mode;
    xmedia_mcf_calibration_result mcf_calibration_result;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn[2] = { 0, 1 };
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };
    xmedia_video_crop_attr vpss_crop_attr;

    xmedia_s32 venc_chnl = 0;
    xmedia_s32 venc_chn[2] = { 0, 1 };
    xmedia_s32 venc_chn_cnt = 2;
    sample_venc_config venc_config = { 0 };
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR};

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    xmedia_s32 vo_chn_num = 1;
    sample_vo_config_input vo_input = { 0 };
    sample_vo_config vo_config = { 0 };

    xmedia_char sys_cmd[100];
    xmedia_char calibrate_mode;

    if (calibrate_en == XMEDIA_TRUE) {
        SAMPLE_PRT("input number to select mcf calibrate mode and press enter to confirm!\n");
        SAMPLE_PRT("calibrate mode: 0-AFFINE, 1-PROJECTIVE\n");
        calibrate_mode = getchar();
        if (calibrate_mode == '0') {
            g_mcf_calibrate_mode = XMEDIA_MCF_CALIBRATION_MODE_AFFINE;
        } else {
            g_mcf_calibrate_mode = XMEDIA_MCF_CALIBRATION_MODE_PROJECTIVE;
        }
        getchar();
    }

    sprintf(sys_cmd, "echo 475000 > /sys/devices/vpss/devfreq/vpss/userspace/set_freq");
    system(sys_cmd);

    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type[vi_dev], &sensor_info[vi_dev]);
    sample_comm_vi_get_framerate_by_sensor(sensor_type[vi_dev], &framerate[vi_dev]);
    sample_comm_vi_get_sensor_info(sensor_type[vi_dev1], &sensor_info[vi_dev1]);
    sample_comm_vi_get_framerate_by_sensor(sensor_type[vi_dev1], &framerate[vi_dev1]);

    // sys init
    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    }

    sys_config.vb_conf.max_pool_cnt = 25;

    // vi pipe0 raw
    pic_size[0].width = sensor_info[vi_dev].width;
    pic_size[0].height = sensor_info[vi_dev].height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size[0], video_param.video_fmt, sensor_info[vi_dev].pixel_format,
                                               sensor_info[vi_dev].bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    // vi pipe1 raw
    pic_size[1].width = sensor_info[vi_dev1].width;
    pic_size[1].height = sensor_info[vi_dev1].height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, sensor_info[vi_dev1].pixel_format,
                                               sensor_info[vi_dev1].bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 2;

    // vi pipe0 yuv
    blk_size = sample_comm_sys_get_buffer_size(pic_size[0], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 4;

    // vi pipe1 yuv
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[3].block_size = blk_size;
    sys_config.vb_conf.common_pool[3].block_cnt = 4;

    // mcf chn
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[4].block_size = blk_size;
    sys_config.vb_conf.common_pool[4].block_cnt = 2;

    // vpss chn0
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[5].block_size = blk_size;
    sys_config.vb_conf.common_pool[5].block_cnt = 2;

    // vpss chn1
    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[6].block_size = blk_size;
    sys_config.vb_conf.common_pool[6].block_cnt = 2;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_mcf_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        goto exit;
    }

    ret = sample_comm_ircut_set_status_normal(vi_dev);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vi_dev ircut fail!\n");
        goto exit;
    }

    ret = sample_comm_ircut_set_status_ir(vi_dev1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vi_dev1 ircut fail!\n");
        goto exit;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type[vi_dev];
    vi_config.pipe_info[vi_pipe0].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe0].pipe_no = vi_pipe0;
    vi_config.pipe_info[vi_pipe0].pipe_config.gdc_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe0].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe0].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe0;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;
    vi_config.dev_info[vi_dev].dev_i2c_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_i2c_addr = 0x20;

    vi_config.dev_info[vi_dev1].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev1].dev_no = vi_dev1;
    vi_config.dev_info[vi_dev1].sensor_type = sensor_type[vi_dev1];
    vi_config.pipe_info[vi_pipe1].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe1].pipe_no = vi_pipe1;
    vi_config.pipe_info[vi_pipe1].pipe_config.gdc_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe1].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe1].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev1].pipe[0] = vi_pipe1;
    vi_config.dev_bind_pipe[vi_dev1].pipe[1] = -1;
    vi_config.dev_info[vi_dev1].dev_i2c_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev1].dev_i2c_addr = 0x6c;

    isp_config.fps = framerate[vi_dev];
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_TRUE;
    isp_config.mode_config.master_mode.blend_luma_enable = XMEDIA_TRUE;
    isp_config.mode_config.master_mode.slave_num = 1;
    isp_config.mode_config.master_mode.slave_pipe[0] = vi_pipe1;
    isp_config.pixel_fmt = sensor_info[vi_dev].pixel_format;
    isp_config.size.height = sensor_info[vi_dev].height;
    isp_config.size.width = sensor_info[vi_dev].width;
    isp_config.wdr_mode = sensor_info[vi_dev].wdr_mode;

    isp_config1.fps = framerate[vi_dev1];
    isp_config1.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_SLAVE;
    isp_config1.mode_config.slave_mode.master_pipe = vi_pipe0;
    isp_config1.mode_config.slave_mode.follow_info = 0;
    isp_config1.pixel_fmt = sensor_info[vi_dev1].pixel_format;
    isp_config1.size.height = sensor_info[vi_dev1].height;
    isp_config1.size.width = sensor_info[vi_dev1].width;
    isp_config1.wdr_mode = sensor_info[vi_dev1].wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe0] = vi_pipe0;
    isp_param.isp_info[vi_pipe0].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].sensor_type = sensor_type[vi_dev];
    isp_param.isp_info[vi_pipe0].mirror = mirror;
    isp_param.isp_info[vi_pipe0].flip = flip;
    isp_param.isp_info[vi_pipe0].sns_work_mode = XMEDIA_SENSOR_WORK_MODE_NORMAL;   //MASTER;

    isp_param.pipe[vi_pipe1] = vi_pipe1;
    isp_param.isp_info[vi_pipe1].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe1].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe1].sensor_type = sensor_type[vi_dev1];
    isp_param.isp_info[vi_pipe1].mirror = mirror;
    isp_param.isp_info[vi_pipe1].flip = flip;
    isp_param.isp_info[vi_pipe1].sns_work_mode = XMEDIA_SENSOR_WORK_MODE_NORMAL;   //MASTER_SLAVE;

    memcpy(&(isp_param.isp_info[vi_pipe0].isp_config), &isp_config, sizeof(xmedia_isp_config));
    memcpy(&(isp_param.isp_info[vi_pipe1].isp_config), &isp_config1, sizeof(xmedia_isp_config));

    sample_comm_isp_set_multi_pipe_mode(XMEDIA_TRUE, vi_pipe0, vi_pipe1);

    // isp init
    ret = sample_comm_isp_init(&isp_param, &vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp init failed!\n");
        goto exit0;
    }

    // vi start
    ret = sample_comm_vi_start(&vi_config, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        goto exit1;
    }

    vi_ldc_attr.enable = XMEDIA_TRUE;
    vi_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    vi_ldc_attr.ldcv2_attr.coor_shift_x = 42862;
    vi_ldc_attr.ldcv2_attr.coor_shift_y = 25331;
    vi_ldc_attr.ldcv2_attr.focal_len_x = 67152;
    vi_ldc_attr.ldcv2_attr.focal_len_y = 67417;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -52853;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 32040;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -13133;

    ret = xmedia_vi_set_chn_ldc_attr(vi_pipe0, vi_chn, &vi_ldc_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn ldc attr failed!\n");
        goto exit1;
    }

    ret = xmedia_vi_set_chn_ldc_attr(vi_pipe1, vi_chn, &vi_ldc_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn ldc attr failed!\n");
        goto exit1;
    }

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    ret = xmedia_isp_get_demosaic_attr(vi_pipe1, &demosaic_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get isp demosaic attr failed!\n");
        goto exit2;
    }

    demosaic_attr.enable = XMEDIA_FALSE;

    ret = xmedia_isp_set_demosaic_attr(vi_pipe1, &demosaic_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set isp demosaic attr failed!\n");
        goto exit2;
    }

    ret = xmedia_awb_get_attr(vi_pipe1, &awb_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get isp awb attr failed!\n");
        goto exit2;
    }

    awb_attr.bypass = XMEDIA_TRUE;

    ret = xmedia_awb_set_attr(vi_pipe1, &awb_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set isp awb attr failed!\n");
        goto exit2;
    }

    fov_correction_attr.enable = XMEDIA_TRUE;
    fov_correction_attr.out_size.width = sensor_info[vi_dev1].width;
    fov_correction_attr.out_size.height = sensor_info[vi_dev1].height;

    if (calibrate_en == XMEDIA_FALSE) {
        fov_correction_attr.pmf_coef[0] = 1087002;
        fov_correction_attr.pmf_coef[1] = -14590;
        fov_correction_attr.pmf_coef[2] = -1293340;
        fov_correction_attr.pmf_coef[3] = 15691;
        fov_correction_attr.pmf_coef[4] = 1058004;
        fov_correction_attr.pmf_coef[5] = 13377353;
        fov_correction_attr.pmf_coef[6] = 429;
        fov_correction_attr.pmf_coef[7] = -272;
        fov_correction_attr.pmf_coef[8] = 1048576;
    } else {
        ret = sample_mcf_calibrate(vi_pipe0, vi_pipe1, &mcf_calibration_result);
        if (ret != XMEDIA_SUCCESS) {
            goto exit2;
        }

        for (i = 0; i < XMEDIA_VIDEO_PMF_COEF_NUM; i++) {
            fov_correction_attr.pmf_coef[i] = mcf_calibration_result.pmf_coef[i];
        }
    }

    ret = xmedia_vi_set_chn_fov_correction_attr(vi_pipe1, vi_chn, &fov_correction_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vi fov failed!\n");
        goto exit2;
    }

    // mcf config
    sample_comm_mcf_get_default_cfg(&mcf_config, pic_size, &video_param);

    // mcf start
    ret = sample_comm_mcf_start(&mcf_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start mcf failed!\n");
        goto exit3;
    }

    ret = xmedia_mcf_get_ichn_stnr_attr(mcf_pipe, mcf_ichn[0], &stnr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get mcf stnr attr failed !\n");
        goto exit3;
    }

    stnr_attr.ynr_enable = XMEDIA_FALSE;

    ret = xmedia_mcf_set_ichn_stnr_attr(mcf_pipe, mcf_ichn[0], &stnr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set mcf stnr attr failed !\n");
        goto exit3;
    }

    ret = xmedia_mcf_set_ichn_stnr_attr(mcf_pipe, mcf_ichn[1], &stnr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set mcf stnr attr failed !\n");
        goto exit3;
    }

    ret = sample_comm_sys_vi_bind_mcf(vi_pipe0, vi_chn, mcf_pipe, mcf_ichn[0]);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind mcf failed !\n");
        goto exit4;
    }

    ret = sample_comm_sys_vi_bind_mcf(vi_pipe1, vi_chn, mcf_pipe, mcf_ichn[1]);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind mcf failed !\n");
        goto exit5;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config,
        pic_size[1], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed!\n");
        goto exit5;
    }

    vpss_ochn_size[0].width = sensor_info[vi_dev].width;
    vpss_ochn_size[0].height = sensor_info[vi_dev].height;
    vpss_ochn_size[1].width = 640;
    vpss_ochn_size[1].height = 480;

    vpss_config.pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].pipe_no = vpss_pipe;

    vpss_chnl = vpss_ochn[0];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[0];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit5;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit5;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit6;
    }

    ret = xmedia_vpss_get_pipe_stnr_attr(vpss_pipe, &stnr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vpss stnr attr failed !\n");
        goto exit6;
    }

    stnr_attr.ynr_enable = XMEDIA_FALSE;
    stnr_attr.cnr_enable = XMEDIA_FALSE;
    stnr_attr.tnr_enable = XMEDIA_FALSE;
    stnr_attr.tnr_mc_enable = XMEDIA_FALSE;

    ret = xmedia_vpss_set_pipe_stnr_attr(vpss_pipe, &stnr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vpss stnr attr failed !\n");
        goto exit6;
    }

    vpss_crop_attr.enable = XMEDIA_TRUE;
    vpss_crop_attr.coord_mode = XMEDIA_VIDEO_COORD_MODE_ABS;

    if (calibrate_en == XMEDIA_FALSE) {
        vpss_crop_attr.rect.x = 32;
        vpss_crop_attr.rect.y = 0;
        vpss_crop_attr.rect.width = 2592;
        vpss_crop_attr.rect.height = 1312;
    } else {
        vpss_crop_attr.rect.x = mcf_calibration_result.effective_rect.x;
        vpss_crop_attr.rect.y = mcf_calibration_result.effective_rect.y;
        vpss_crop_attr.rect.width = mcf_calibration_result.effective_rect.width;
        vpss_crop_attr.rect.height = mcf_calibration_result.effective_rect.height;
    }

    ret = xmedia_vpss_set_pipe_crop(vpss_pipe, &vpss_crop_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vpss pipe crop failed !\n");
        goto exit6;
    }

    ret = sample_comm_sys_mcf_bind_vpss(mcf_pipe, mcf_ochn, vpss_pipe, vpss_ichn[0]);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("mcf bind vpss failed !\n");
        goto exit7;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate[vi_dev], payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate[vi_dev], &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate[vi_dev], &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit8;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit9;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit10;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit10;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit7;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit8;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit9;
        }
    }

    g_mcf_exit = XMEDIA_FALSE;

    if (g_mcf_auto_change_mode == XMEDIA_TRUE) {
        pthread_create(&mcf_thread, 0, sample_mcf_change_work_mode_thread, XMEDIA_NULL);
    } else {
        if (calibrate_en == XMEDIA_FALSE) {
            SAMPLE_PRT("press enter to set MCF work mode to COLOR!\n");
            getchar();
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_COLOR;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
            }

            SAMPLE_PRT("press enter to set MCF work mode to FUSION!\n");
            getchar();
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_FUSION;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
            }

            SAMPLE_PRT("press enter to set MCF work mode to MONO!\n");
            getchar();
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_MONO;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
            }

            SAMPLE_PRT("press enter to set MCF work mode to FUSION!\n");
            getchar();
            mcf_work_mode = XMEDIA_MCF_WORK_MODE_FUSION;
            ret = xmedia_mcf_set_pipe_work_mode(mcf_pipe, mcf_work_mode);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("set mcf work mode failed !\n");
            }
        }
    }

    PAUSE(g_force_exit);

    g_mcf_exit = XMEDIA_TRUE;

    if (g_mcf_auto_change_mode == XMEDIA_TRUE) {
        pthread_join(mcf_thread, 0);
    }

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit10:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit9:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit8:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit7:
    sample_comm_sys_mcf_unbind_vpss(mcf_pipe, mcf_ochn, vpss_pipe, vpss_ichn[0]);

exit6:
    sample_comm_vpss_stop(&vpss_config);

exit5:
    sample_comm_sys_vi_unbind_mcf(vi_pipe1, vi_chn, mcf_pipe, mcf_ichn[1]);

exit4:
    sample_comm_sys_vi_unbind_mcf(vi_pipe0, vi_chn, mcf_pipe, mcf_ichn[0]);

exit3:
    sample_comm_mcf_stop(&mcf_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_mcf_sys_exit();

exit:
    sprintf(sys_cmd, "echo 396000 > /sys/devices/vpss/devfreq/vpss/userspace/set_freq");
    system(sys_cmd);

    return ret;
}

static xmedia_s32 sample_mcf_prepare_mem(xmedia_video_size *correction_pic_size, xmedia_video_size *reference_pic_size,
    xmedia_u64 *correction_pic_phy_addr, xmedia_u64 *reference_pic_phy_addr,
    xmedia_void **correction_pic_virt_addr, xmedia_void **reference_pic_virt_addr)
{
    xmedia_u32 correction_pic_stride;
    xmedia_u32 reference_pic_stride;
    xmedia_u32 correction_pic_buf_size;
    xmedia_u32 reference_pic_buf_size;

    correction_pic_stride = ALIGN_UP(correction_pic_size->width, DEFAULT_ALIGN);
    correction_pic_buf_size = correction_pic_stride * correction_pic_size->height;
    *correction_pic_phy_addr = xmedia_mmz_alloc(XMEDIA_NULL, XMEDIA_NULL, correction_pic_buf_size);
    if (*correction_pic_phy_addr == 0) {
        SAMPLE_PRT("malloc correction buf failed!\n");
        return XMEDIA_FAILURE;
    }

    reference_pic_stride = ALIGN_UP(reference_pic_size->width, DEFAULT_ALIGN);
    reference_pic_buf_size = reference_pic_stride * reference_pic_size->height;
    *reference_pic_phy_addr = xmedia_mmz_alloc(XMEDIA_NULL, XMEDIA_NULL, reference_pic_buf_size);
    if (*reference_pic_phy_addr == 0) {
        SAMPLE_PRT("malloc reference buf failed!\n");
        goto free_color_mem;
    }

    *correction_pic_virt_addr = xmedia_mmz_map(*correction_pic_phy_addr, correction_pic_buf_size, XMEDIA_FALSE);
    if (*correction_pic_virt_addr == XMEDIA_NULL) {
        SAMPLE_PRT("map correction buf failed!\n");
        goto free_mono_mem;
    }

    *reference_pic_virt_addr = xmedia_mmz_map(*reference_pic_phy_addr, reference_pic_buf_size, XMEDIA_FALSE);
    if (*reference_pic_virt_addr == XMEDIA_NULL) {
        SAMPLE_PRT("map reference buf failed!\n");
        goto unmap_color_mem;
    }

    return XMEDIA_SUCCESS;

unmap_color_mem:
    xmedia_mmz_unmap(*correction_pic_virt_addr);

free_mono_mem:
    xmedia_mmz_free(*reference_pic_phy_addr);

free_color_mem:
    xmedia_mmz_free(*correction_pic_phy_addr);

    return XMEDIA_FAILURE;
}

static xmedia_void sample_mcf_release_mem(xmedia_u64 correction_pic_phy_addr, xmedia_u64 reference_pic_phy_addr,
    xmedia_void *correction_pic_virt_addr, xmedia_void *reference_pic_virt_addr)
{
    xmedia_mmz_unmap(correction_pic_virt_addr);
    xmedia_mmz_unmap(reference_pic_virt_addr);
    xmedia_mmz_free(correction_pic_phy_addr);
    xmedia_mmz_free(reference_pic_phy_addr);

    return;
}

static xmedia_s32 sample_mcf_read_file(xmedia_char *file_name, xmedia_u8 *virt_addr,
    xmedia_video_size *pic_size, xmedia_u32 stride, FILE **fp)
{
    xmedia_u8* dst_addr;
    xmedia_u32 row;

    *fp = fopen(file_name, "rb");
    if (*fp == NULL) {
        SAMPLE_PRT("open file %s failed!\n", file_name);
        return XMEDIA_FAILURE;
    }

    SAMPLE_PRT("open file:%s success!\n", file_name);

    fflush(stdout);

    if (feof(*fp) != 0) {
        fseek(*fp, 0, SEEK_SET);
    }

    dst_addr = virt_addr;

    for (row = 0; row < pic_size->height; row++) {
        fread(dst_addr, pic_size->width, 1, *fp);
        dst_addr += stride;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_mcf_fill_config(xmedia_video_size *correction_pic_size,
    xmedia_video_size *reference_pic_size, xmedia_mcf_calibration_config *config)
{
    config->mode = XMEDIA_MCF_CALIBRATION_MODE_AFFINE;

    config->reference_ldc_attr.enable = XMEDIA_TRUE;
    config->reference_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    config->reference_ldc_attr.ldcv2_attr.coor_shift_x = 42862;
    config->reference_ldc_attr.ldcv2_attr.coor_shift_y = 25331;
    config->reference_ldc_attr.ldcv2_attr.focal_len_x = 67152;
    config->reference_ldc_attr.ldcv2_attr.focal_len_y = 67417;
    config->reference_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -52853;
    config->reference_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 32040;
    config->reference_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -13133;

    config->reference_rect.x = 0;
    config->reference_rect.y = 0;
    config->reference_rect.width = reference_pic_size->width;
    config->reference_rect.height = reference_pic_size->height;

    config->correction_ldc_attr.enable = XMEDIA_TRUE;
    config->correction_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    config->correction_ldc_attr.ldcv2_attr.coor_shift_x = 42862;
    config->correction_ldc_attr.ldcv2_attr.coor_shift_y = 25331;
    config->correction_ldc_attr.ldcv2_attr.focal_len_x = 67152;
    config->correction_ldc_attr.ldcv2_attr.focal_len_y = 67417;
    config->correction_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -52853;
    config->correction_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 32040;
    config->correction_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -13133;

    config->correction_rect.x = 0;
    config->correction_rect.y = 0;
    config->correction_rect.width = correction_pic_size->width;
    config->correction_rect.height = correction_pic_size->height;

    return;
}

static xmedia_void sample_mcf_print_result(xmedia_mcf_calibration_result *result)
{
    SAMPLE_PRT("mcf calibration result:\n");

    SAMPLE_PRT("effective_rect: x:%u y:%u w:%u h:%u\n",
        result->effective_rect.x, result->effective_rect.y,
        result->effective_rect.width, result->effective_rect.height);
    SAMPLE_PRT("reference_feature_num:%u correction_feature_num:%u match_feature_num:%u\n",
        result->feature_info.reference_feature_num,
        result->feature_info.correction_feature_num,
        result->feature_info.match_feature_num);
    SAMPLE_PRT("pmf_coef: %lld %lld %lld %lld %lld %lld %lld %lld %lld\n",
        result->pmf_coef[0], result->pmf_coef[1], result->pmf_coef[2],
        result->pmf_coef[3], result->pmf_coef[4], result->pmf_coef[5],
        result->pmf_coef[6], result->pmf_coef[7], result->pmf_coef[8]);

    return;
}

static xmedia_s32 sample_mcf_yuv_calibrate(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_mcf_calibration_frame_info frame_info = {0};
    xmedia_mcf_calibration_config config = {0};
    xmedia_mcf_calibration_result result = {0};
    xmedia_u32 correction_pic_stride;
    xmedia_u32 reference_pic_stride;
    xmedia_video_size correction_pic_size;
    xmedia_video_size reference_pic_size;
    xmedia_u64 correction_pic_phy_addr;
    xmedia_u64 reference_pic_phy_addr;
    xmedia_void *correction_pic_virt_addr = XMEDIA_NULL;
    xmedia_void *reference_pic_virt_addr = XMEDIA_NULL;
    FILE *correction_pic_fp = XMEDIA_NULL;
    FILE *reference_pic_fp = XMEDIA_NULL;
    xmedia_char correction_file_name[] = "./data/mono_2688x1520_p400.yuv";
    xmedia_char reference_file_name[] = "./data/color_2688x1520_p420.yuv";

    correction_pic_size.width = 2688;
    correction_pic_size.height = 1520;
    reference_pic_size.width = 2688;
    reference_pic_size.height = 1520;

    correction_pic_stride = ALIGN_UP(correction_pic_size.width, DEFAULT_ALIGN);
    reference_pic_stride = ALIGN_UP(reference_pic_size.width, DEFAULT_ALIGN);

    ret = sample_mcf_prepare_mem(&correction_pic_size, &reference_pic_size,
        &correction_pic_phy_addr, &reference_pic_phy_addr, &correction_pic_virt_addr, &reference_pic_virt_addr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("prepare mem failed!\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_mcf_read_file(correction_file_name, correction_pic_virt_addr,
        &correction_pic_size, correction_pic_stride, &correction_pic_fp);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("read correction file failed!\n");
        goto free_mem;
    }

    ret = sample_mcf_read_file(reference_file_name, reference_pic_virt_addr,
        &reference_pic_size, reference_pic_stride, &reference_pic_fp);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("read reference file failed!\n");
        goto close_color_fp;
    }

    frame_info.reference_pic.frame.stride.y_stride = reference_pic_stride;
    frame_info.reference_pic.frame.width = reference_pic_size.width;
    frame_info.reference_pic.frame.height = reference_pic_size.height;
    frame_info.reference_pic.frame.addr.y_head_phy_addr = reference_pic_phy_addr;

    frame_info.correction_pic.frame.stride.y_stride = correction_pic_stride;
    frame_info.correction_pic.frame.width = correction_pic_size.width;
    frame_info.correction_pic.frame.height = correction_pic_size.height;
    frame_info.correction_pic.frame.addr.y_head_phy_addr = correction_pic_phy_addr;

    sample_mcf_fill_config(&correction_pic_size, &reference_pic_size, &config);

    ret = xmedia_mcf_calibration(&frame_info, &config, &result);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("mcf calibration failed!\n");
        goto close_mono_fp;
    }

    sample_mcf_print_result(&result);

close_mono_fp:
    fclose(reference_pic_fp);

close_color_fp:
    fclose(correction_pic_fp);

free_mem:
    sample_mcf_release_mem(correction_pic_phy_addr, reference_pic_phy_addr,
        correction_pic_virt_addr, reference_pic_virt_addr);

    return ret;
}

int main(int argc, char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 work_mode = 0;
    xmedia_s32 stream_mode = 0;

    signal(SIGINT, sample_mcf_handle_sig);
    signal(SIGTERM, sample_mcf_handle_sig);

    if (argc == 2) {
        if (!strncmp(argv[1], "-h", 2)) {
            sample_mcf_usage(argv[0]);
            return 0;
        }

        g_venc_use = XMEDIA_TRUE;
    } else if (argc == 3) {
        stream_mode = atoi(argv[2]);
        if (stream_mode == 1) {
            g_venc_use = XMEDIA_TRUE;
        } else if (stream_mode == 0) {
            g_venc_use = XMEDIA_FALSE;
        } else {
            sample_mcf_usage(argv[0]);
            return 0;
        }
    } else {
        sample_mcf_usage(argv[0]);
        return 0;
    }

    work_mode = atoi(argv[1]);

    switch (work_mode) {
        case 0:
            sample_mcf(XMEDIA_FALSE);
            break;

        case 1:
            sample_mcf(XMEDIA_TRUE);
            break;

        case 2:
            sample_mcf_yuv_calibrate();
            break;

        default:
            sample_mcf_usage(argv[0]);
            return 0;
    }

    if (XMEDIA_SUCCESS == ret) {
        SAMPLE_PRT("program exit normally!\n");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
    }

    return 0;
}
