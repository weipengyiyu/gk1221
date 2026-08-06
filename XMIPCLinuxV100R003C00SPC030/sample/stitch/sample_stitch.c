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

static sample_comm_sensor_type sample_vio_sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                                          SENSOR3_TYPE, SENSOR4_TYPE };
static sample_comm_screen_type sample_vo_screen_type[MAX_SCREEN_NUM] = { SCREEN0_TYPE, SCREEN0_TYPE};
static xmedia_bool g_force_exit = XMEDIA_FALSE;

static xmedia_bool g_venc_use = XMEDIA_TRUE;

static xmedia_video_stitch_mode g_stitch_calibrate_mode = XMEDIA_VIDEO_STITCH_MODE_CYLINDER_PROJECTION;

static xmedia_u32 g_stitch_num = 2;

static xmedia_s32 g_stitch_wb_gain_k[4] = {4096, 4096, 4096, 4096};
static xmedia_s32 g_stitch_wb_gain_b[4] = {0, 0, 0, 0};
static xmedia_u16 g_stitch_ccm[9] = {256, 0, 0, 0, 256, 0, 0, 0, 256};

static xmedia_video_rect g_dual_stitch_effective_rect =
{
    112,
    104,
    3296,
    1080
};

static xmedia_video_rect g_triple_stitch_effective_rect =
{
    128,
    116,
    3492,
    880
};

static xmedia_video_rect g_quad_stitch_effective_rect =
{
    96,
    84,
    5184,
    816
};

static xmedia_vpss_stitch_blend_config g_dual_stitch_blend_cfg =
{
    XMEDIA_TRUE,
    XMEDIA_TRUE,
    2,
    XMEDIA_VPSS_STITCH_BLEND_MODE_LINEAR,
    {3520, 1288},
    {
        {
            {1564, 0},
            {2151, 0},
            {1564, 1287},
            {2151, 1287},
        },
    }
};

static xmedia_vpss_stitch_blend_config g_triple_stitch_blend_cfg =
{
    XMEDIA_TRUE,
    XMEDIA_TRUE,
    3,
    XMEDIA_VPSS_STITCH_BLEND_MODE_LINEAR,
    {3750, 1100},
    {
        {
            {1126, 0},
            {1587, 0},
            {1126, 1099},
            {1587, 1099},
        },
        {
            {2210, 0},
            {2717, 0},
            {2210, 1099},
            {2717, 1099},
        },
    }
};

static xmedia_vpss_stitch_blend_config g_quad_stitch_blend_cfg =
{
    XMEDIA_TRUE,
    XMEDIA_TRUE,
    4,
    XMEDIA_VPSS_STITCH_BLEND_MODE_LINEAR,
    {5376, 988},
    {
        {
            {1264, 0},
            {1719, 0},
            {1264, 987},
            {1719, 987},
        },
        {
            {2338, 0},
            {2891, 0},
            {2338, 987},
            {2891, 987},
        },
        {
            {3668, 0},
            {4161, 0},
            {3668, 987},
            {4161, 987},
        },
    }
};

static xmedia_void sample_stitch_usage(xmedia_char *args)
{
    printf("\n"
           "***************************************************************\n"
           "Usage: %s [work_mode] [stream_mode]\n"
           "work_mode: \n"
           "    0:  dual stitch(two gc2053)\n"
           "    1:  dual stitch calibrate(two gc2053)\n"
           "    2:  triple stitch(three gc2053)\n"
           "    3:  triple stitch calibrate(three gc2053)\n"
           "    4:  quad stitch(four gc2053)\n"
           "    5:  quad stitch calibrate(four gc2053)\n"
           "stream_mode: (default 1)\n"
           "    0: VO output\n"
           "    1: VENC output\n"
           "e.g: ./sample_stitch 0 || ./sample_stitch 0 0\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

static xmedia_s32 sample_stitch_sys_init(sample_sys_config *sys_config)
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

static xmedia_void sample_stitch_sys_exit(void)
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

static xmedia_void sample_stitch_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_force_exit = XMEDIA_TRUE;
    }
}

static xmedia_s32 sample_stitch_calibrate(xmedia_s32 vi_grp, xmedia_s32 vi_pipe[],
    xmedia_u32 stitch_num, const vi_sensor_info *sensor_info)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 vi_chn = 0;
    xmedia_s32 milli_sec = 1000;
    xmedia_vpss_stitch_calibration_frame_info frame_info;
    xmedia_vpss_stitch_calibration_config stitch_config = {0};
    xmedia_vpss_stitch_calibration_result stitch_result;
    xmedia_vi_stitch_attr vi_stitch_attr;
    xmedia_u32 i;
    xmedia_u32 j;

    vi_stitch_attr.mode = XMEDIA_VIDEO_STITCH_MODE_PLANE_PROJECTION;

    for (i = 0; i < stitch_num; i++) {
        vi_stitch_attr.stitch_correction_attr[i].offset.x = 0;
        vi_stitch_attr.stitch_correction_attr[i].offset.x = 0;
        vi_stitch_attr.stitch_correction_attr[i].out_size.width = sensor_info->width;
        vi_stitch_attr.stitch_correction_attr[i].out_size.height = sensor_info->height;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[0] = 256;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[1] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[2] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[3] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[4] = 256;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[5] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[6] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[7] = 0;
        vi_stitch_attr.stitch_correction_attr[i].pmf_coef[8] = 256;
    }

    ret = xmedia_vi_set_chn_stitch_attr(vi_grp, &vi_stitch_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi grp%d set stitch attr failed!\n", vi_grp);
        return ret;
    }

    for (i = 0; i < stitch_num; i++) {
        ret = xmedia_vi_set_chn_depth(vi_pipe[i], vi_chn, 1);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe[i]);
            return ret;
        }
    }

    usleep(2000000);

    for (i = 0; i < stitch_num; i++) {
        ret = xmedia_vi_acquire_chn_frame(vi_pipe[i], vi_chn, &frame_info.frame_info[i], milli_sec);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vi pipe%d frame failed!\n", vi_pipe[i]);
            goto exit1;
        }
    }

    stitch_config.mode = g_stitch_calibrate_mode;
    stitch_config.stitch_num = stitch_num;

    SAMPLE_PRT("start stitch calibrate with mode:%d\n", stitch_config.mode);

    ret = xmedia_vpss_stitch_calibration(&frame_info, &stitch_config, &stitch_result);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("stitch calibrate failed!\n");
        goto exit2;
    }

    SAMPLE_PRT("stitch calibration result:\n");

    SAMPLE_PRT("stitch output size: width:%u, height:%u\n",
        stitch_result.stitch_out_size.width, stitch_result.stitch_out_size.height);

    SAMPLE_PRT("effective_rect: x:%u y:%u w:%u h:%u\n",
        stitch_result.effective_rect.x, stitch_result.effective_rect.y,
        stitch_result.effective_rect.width, stitch_result.effective_rect.height);

    for (i = 0; i < stitch_num; i++) {
        SAMPLE_PRT("ichn%d out_size.width:%u, out_size.height:%u\n", i,
            stitch_result.out_size[i].width, stitch_result.out_size[i].height);

        SAMPLE_PRT("ichn%d offset.x:%d, offset.y:%d\n", i, stitch_result.offset[i].x, stitch_result.offset[i].y);

        SAMPLE_PRT("ichn%d pmf_coef: %lld %lld %lld %lld %lld %lld %lld %lld %lld\n", i,
            stitch_result.pmf_coef[i][0], stitch_result.pmf_coef[i][1], stitch_result.pmf_coef[i][2],
            stitch_result.pmf_coef[i][3], stitch_result.pmf_coef[i][4], stitch_result.pmf_coef[i][5],
            stitch_result.pmf_coef[i][6], stitch_result.pmf_coef[i][7], stitch_result.pmf_coef[i][8]);

        if (i < stitch_num - 1) {
            for (j = 0; j < XMEDIA_VPSS_OVERLAP_POINT_NUM; j++) {
                SAMPLE_PRT("overlap%d point[%u].x:%u, point[%u].y:%u\n", i,
                    j, stitch_result.overlap_point[i][j].x, j, stitch_result.overlap_point[i][j].y);
            }
        }
    }

    vi_stitch_attr.mode = stitch_config.mode;
    for (i = 0; i < stitch_num; i++) {
        vi_stitch_attr.stitch_correction_attr[i].offset.x = stitch_result.offset[i].x;
        vi_stitch_attr.stitch_correction_attr[i].offset.y = stitch_result.offset[i].y;
        vi_stitch_attr.stitch_correction_attr[i].out_size.width = stitch_result.out_size[i].width;
        vi_stitch_attr.stitch_correction_attr[i].out_size.height = stitch_result.out_size[i].height;
        vi_stitch_attr.stitch_correction_attr[i].out_size.height = stitch_result.out_size[i].height;
        for (j = 0; j < XMEDIA_VIDEO_PMF_COEF_NUM; j++) {
            vi_stitch_attr.stitch_correction_attr[i].pmf_coef[j] = stitch_result.pmf_coef[i][j];
        }
    }

    ret = xmedia_vi_set_chn_stitch_attr(vi_grp, &vi_stitch_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi grp%d set stitch attr failed!\n", vi_grp);
    }

    if (g_stitch_num == 2) {
        g_dual_stitch_blend_cfg.out_size.width = stitch_result.stitch_out_size.width;
        g_dual_stitch_blend_cfg.out_size.height = stitch_result.stitch_out_size.height;
        memcpy(&g_dual_stitch_blend_cfg.overlap_point[0][0], &stitch_result.overlap_point[0][0],
            sizeof(xmedia_video_point) * (VPSS_MAX_STITCH_NUM - 1) * XMEDIA_VPSS_OVERLAP_POINT_NUM);

        memcpy(&g_dual_stitch_effective_rect, &stitch_result.effective_rect, sizeof(xmedia_video_rect));

    } else if (g_stitch_num == 3) {
        g_triple_stitch_blend_cfg.out_size.width = stitch_result.stitch_out_size.width;
        g_triple_stitch_blend_cfg.out_size.height = stitch_result.stitch_out_size.height;
        memcpy(&g_triple_stitch_blend_cfg.overlap_point[0][0], &stitch_result.overlap_point[0][0],
            sizeof(xmedia_video_point) * (VPSS_MAX_STITCH_NUM - 1) * XMEDIA_VPSS_OVERLAP_POINT_NUM);

        memcpy(&g_triple_stitch_effective_rect, &stitch_result.effective_rect, sizeof(xmedia_video_rect));
    } else {
        g_quad_stitch_blend_cfg.out_size.width = stitch_result.stitch_out_size.width;
        g_quad_stitch_blend_cfg.out_size.height = stitch_result.stitch_out_size.height;
        memcpy(&g_quad_stitch_blend_cfg.overlap_point[0][0], &stitch_result.overlap_point[0][0],
            sizeof(xmedia_video_point) * (VPSS_MAX_STITCH_NUM - 1) * XMEDIA_VPSS_OVERLAP_POINT_NUM);

        memcpy(&g_quad_stitch_effective_rect, &stitch_result.effective_rect, sizeof(xmedia_video_rect));
    }

exit2:
    for (i = 0; i < stitch_num; i++) {
        if (xmedia_vi_release_chn_frame(vi_pipe[i], vi_chn, &frame_info.frame_info[i]) != XMEDIA_SUCCESS) {
            SAMPLE_PRT("release vi pipe%d frame failed!\n", vi_pipe[i]);
        }
    }

exit1:
    for (i = 0; i < stitch_num; i++) {
        if (xmedia_vi_set_chn_depth(vi_pipe[i], vi_chn, 0) != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi pipe%d set chn depth failed!\n", vi_pipe[i]);
        }
    }

    return ret;
}

static xmedia_s32 sample_stitch_sys_vb_init(vi_sensor_info *sensor_info, sample_comm_video_param *video_param)
{
    sample_sys_config sys_config = { 0 };
    xmedia_video_size pic_size = { 0 };
    xmedia_s32 blk_size = 0;
    xmedia_s32 ret;
    xmedia_u32 i;

    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    }

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info->width;
    pic_size.height = sensor_info->height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, sensor_info->pixel_format,
                                               sensor_info->bit_width, video_param->compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 12;
    sys_config.vb_conf.common_pool[0].map_mode = XMEDIA_VB_MAP_MODE_NOCACHE;

    if (g_stitch_num == 2) {
        pic_size.width = g_dual_stitch_effective_rect.width;
        pic_size.height = g_dual_stitch_effective_rect.height;
    } else if (g_stitch_num == 2) {
        pic_size.width = g_triple_stitch_effective_rect.width;
        pic_size.height = g_triple_stitch_effective_rect.height;
    } else {
        pic_size.width = g_quad_stitch_effective_rect.width;
        pic_size.height = g_quad_stitch_effective_rect.height;
    }

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, video_param->pixel_fmt,
                                               video_param->data_width, video_param->compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = 2 * blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 8;
    sys_config.vb_conf.common_pool[1].map_mode = XMEDIA_VB_MAP_MODE_NOCACHE;

    pic_size.width = sensor_info->width;
    pic_size.height = sensor_info->height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, video_param->pixel_fmt,
                                               video_param->data_width, video_param->compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 12;
    sys_config.vb_conf.common_pool[2].map_mode = XMEDIA_VB_MAP_MODE_NOCACHE;

    pic_size.width = 640;
    pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, video_param->pixel_fmt,
                                               video_param->data_width, video_param->compress_mode);
    sys_config.vb_conf.common_pool[3].block_size = blk_size;
    sys_config.vb_conf.common_pool[3].block_cnt = 8;
    sys_config.vb_conf.common_pool[3].map_mode = XMEDIA_VB_MAP_MODE_NOCACHE;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_stitch_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    return ret;
}

static xmedia_void sample_stitch_init_isp_differ_attr(xmedia_u32 stitch_num)
{
    xmedia_s32 ret;
    xmedia_isp_diff_attr pipe_differ = {0};
    xmedia_u32 i;
    xmedia_u32 pipe;

    for (pipe = 1; pipe < stitch_num; pipe++) {
        ret = xmedia_isp_get_differ_attr(pipe, &pipe_differ);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get isp diff failed!\n");
        }

        for (i = 0; i < XMEDIA_ISP_BAYER_PATTERN_NUM; i++) {
            pipe_differ.wb_slope[0][i] = g_stitch_wb_gain_k[i];
            pipe_differ.wb_offset[0][i] = g_stitch_wb_gain_b[i];
        }

        for (i = 0; i < XMEDIA_ISP_CCM_MATRIX_SIZE; i++) {
            pipe_differ.ccm[0][i] = g_stitch_ccm[i];
        }

        for (i = 0; i < XMEDIA_ISP_BAYER_PATTERN_NUM; i++) {
            pipe_differ.blc_offset[i] = 0;
        }

        pipe_differ.luma_differ = 0;

        ret = xmedia_isp_set_differ_attr(pipe, &pipe_differ);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("set isp diff failed!\n");
        }
    }

    return;
}

static xmedia_s32 sample_stitch_start_vi_isp(xmedia_u32 stitch_num, xmedia_s32 vi_pipe[],
    vi_sensor_info *sensor_info, sample_comm_video_param *video_param, sample_isp_param *isp_param,
    xmedia_isp_config isp_config[], sample_vi_config *vi_config, xmedia_handle *group)
{
    xmedia_s32 ret;
    xmedia_u32 i;

    xmedia_s32 vi_dev[VI_MAX_STITCH_NUM] = { 0, 2, 1, 3 };
    xmedia_s32 vi_grp0 = 0;
    xmedia_s32 vi_grp1 = 1;
    xmedia_s32 vi_grp2 = 2;

    xmedia_s32 vi_chn = 0;

    sample_vi_stitch_param vi_stitch_param = { 0 };
    xmedia_video_ldc_attr vi_ldc_attr;
    xmedia_isp_lce_attr lce_attr;
    xmedia_isp_drc_attr drc_attr;
    xmedia_isp_dehaze_attr dehaze_attr;

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_sensor_group_config group_cfg = { 0 };

    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;
    xmedia_u32 framerate = 0;

    for (i = 0; i < stitch_num; i++) {
        ret = sample_comm_ircut_set_status_normal(i);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("set vi_dev ircut fail!\n");
            return ret;
        }
        vi_stitch_param.dev[i] = vi_dev[i];
        vi_stitch_param.vi_pipe[i] = vi_pipe[i];
    }

    vi_stitch_param.wdr_grp[0] = vi_grp0;
    vi_stitch_param.wdr_grp[1] = vi_grp1;
    vi_stitch_param.stitch_grp = vi_grp2;
    vi_stitch_param.stitch_en = XMEDIA_TRUE;
    vi_stitch_param.vi_chn = vi_chn;
    vi_stitch_param.gdc_en = XMEDIA_TRUE;
    vi_stitch_param.sensor_type = sensor_type;
    vi_stitch_param.wdr_mode = sensor_info->wdr_mode;
    vi_stitch_param.vi_pipe[0] = vi_pipe[0];
    vi_stitch_param.vi_pipe[1] = vi_pipe[1];
    vi_stitch_param.vi_pipe[2] = vi_pipe[2];
    vi_stitch_param.vi_pipe[3] = vi_pipe[3];
    vi_stitch_param.stitch_num = stitch_num;
    sample_comm_vi_sticth_config_init(&vi_stitch_param, vi_config);

    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    for (i = 0; i < stitch_num; i++) {
        isp_config[i].fps = framerate;
        isp_config[i].pixel_fmt = sensor_info->pixel_format;
        isp_config[i].size.height = sensor_info->height;
        isp_config[i].size.width = sensor_info->width;
        isp_config[i].wdr_mode = sensor_info->wdr_mode;
    }

    isp_config[0].mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config[0].mode_config.master_mode.blend_stat_enable = XMEDIA_TRUE;
    isp_config[0].mode_config.master_mode.blend_luma_enable = XMEDIA_FALSE;
    isp_config[0].mode_config.master_mode.slave_num = stitch_num - 1;
    isp_config[0].mode_config.master_mode.slave_pipe[0] = vi_pipe[1];
    isp_config[0].mode_config.master_mode.slave_pipe[1] = vi_pipe[2];
    isp_config[0].mode_config.master_mode.slave_pipe[2] = vi_pipe[3];

    for (i = 1; i < stitch_num; i++) {
        isp_config[i].mode_config.work_mode = XMEDIA_ISP_WORK_MODE_SLAVE;
        isp_config[i].mode_config.slave_mode.master_pipe = vi_pipe[0];
        isp_config[i].mode_config.slave_mode.follow_info = XMEDIA_ISP_FOLLOW_ALL & (~XMEDIA_ISP_FOLLOW_MLSC);
    }

    group_cfg.type = XMEDIA_SENSOR_GROUP_TYPE_HOST_SLAVE;
    group_cfg.pipe_num = stitch_num;

    for (i = 0; i < stitch_num; i++) {
        isp_param->pipe[i] = vi_pipe[i];
        isp_param->isp_info[i].isp_pipe_en = XMEDIA_TRUE;
        isp_param->isp_info[i].isp_sensor_en = XMEDIA_TRUE;
        isp_param->isp_info[i].sensor_type = sensor_type;
        isp_param->isp_info[i].mirror = mirror;
        isp_param->isp_info[i].flip = flip;
        isp_param->isp_info[i].sns_work_mode = XMEDIA_SENSOR_WORK_MODE_SLAVE;
        isp_param->isp_info[i].signal.source = XMEDIA_SENSOR_TRIG_SOURCE_HOST;
        isp_param->isp_info[i].signal.dev_id = i % 2;
        memcpy(&(isp_param->isp_info[i].isp_config), &isp_config[i], sizeof(xmedia_isp_config));

        group_cfg.pipe[i] = vi_pipe[i];
    }

    ret = sample_comm_isp_init(isp_param, vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("isp init failed!\n");
        return ret;
    }

    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return ret;
    }

    vi_ldc_attr.enable = XMEDIA_TRUE;
    vi_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    vi_ldc_attr.ldcv2_attr.coor_shift_x = 32083;
    vi_ldc_attr.ldcv2_attr.coor_shift_y = 17164;
    vi_ldc_attr.ldcv2_attr.focal_len_x = 37930;
    vi_ldc_attr.ldcv2_attr.focal_len_y = 38040;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -55873;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 28972;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -7852;

    for (i = 0; i < stitch_num; i++) {
        ret = xmedia_vi_set_chn_ldc_attr(i, vi_chn, &vi_ldc_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi set chn ldc attr failed!\n");
            return ret;
        }
    }

    ret = xmedia_sensor_create_group(&group_cfg, group);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sensor_create_group failed!\n");
        return ret;
    }

    ret = sample_comm_isp_start(isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        return ret;
    }

    for (i = 0; i < stitch_num; i++) {
        // disable lce
        lce_attr.enable = XMEDIA_FALSE;

        ret = xmedia_isp_set_lce_attr(i, &lce_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("set isp lce failed!\n");
            return ret;
        }

        // disable dehaze
        dehaze_attr.enable = XMEDIA_FALSE;

        ret = xmedia_isp_set_dehaze_attr(i, &dehaze_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("set isp dehaze failed!\n");
            return ret;
        }

        // disable ltmc
        ret = xmedia_isp_get_drc_attr(i, &drc_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get isp drc failed!\n");
            return ret;
        }

        drc_attr.ltmc_en = XMEDIA_FALSE;

        ret = xmedia_isp_set_drc_attr(i, &drc_attr);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("set isp drc failed!\n");
            return ret;
        }
    }

    return ret;
}

static xmedia_s32 sample_stitch_start_vpss(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn[],
    sample_vpss_config *vpss_config, sample_comm_video_param *video_param, xmedia_video_size vpss_ochn_size[])
{
    xmedia_s32 ret;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_crop_attr vpss_crop_attr;
    xmedia_vpss_stitch_blend_config *stitch_blend_cfg = XMEDIA_NULL;
    xmedia_video_rect effective_rect = {0};
    xmedia_u32 i;

    pic_size.width = 2688;
    pic_size.height = 1520;

    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config->pipe_info[vpss_pipe].pipe_config, pic_size, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        return ret;
    }

    stitch_blend_cfg = &vpss_config->pipe_info[vpss_pipe].pipe_config.stitch_blend_cfg;

    if (g_stitch_num == 2) {
        memcpy(&effective_rect, &g_dual_stitch_effective_rect, sizeof(xmedia_video_rect));
        memcpy(stitch_blend_cfg, &g_dual_stitch_blend_cfg, sizeof(xmedia_vpss_stitch_blend_config));
    } else if (g_stitch_num == 3) {
        memcpy(&effective_rect, &g_triple_stitch_effective_rect, sizeof(xmedia_video_rect));
        memcpy(stitch_blend_cfg, &g_triple_stitch_blend_cfg, sizeof(xmedia_vpss_stitch_blend_config));
    } else {
        memcpy(&effective_rect, &g_quad_stitch_effective_rect, sizeof(xmedia_video_rect));
        memcpy(stitch_blend_cfg, &g_quad_stitch_blend_cfg, sizeof(xmedia_vpss_stitch_blend_config));
    }

    stitch_blend_cfg->mode = XMEDIA_VPSS_STITCH_BLEND_MODE_LINEAR;

    vpss_ochn_size[0].width = effective_rect.width;
    vpss_ochn_size[0].height = effective_rect.height;
    vpss_ochn_size[1].width = 640;
    vpss_ochn_size[1].height = 480;

    vpss_config->pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
    vpss_config->pipe_info[vpss_pipe].pipe_no = vpss_pipe;
    vpss_config->pipe_info[vpss_pipe].stitch_attr.stitch_en = XMEDIA_TRUE;
    for (i = 0; i < g_stitch_num - 1; i++) {
        vpss_config->pipe_info[vpss_pipe].stitch_attr.stitch_blend_attr.fusion_percent[i] = 30;
        vpss_config->pipe_info[vpss_pipe].stitch_attr.stitch_blend_attr.fusion_mid_pos_percent[i] = 50;
    }

    vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[0]].chn_en = XMEDIA_TRUE;
    vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[0]].chn_no = vpss_ochn[0];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[0]].chn_config,
                                                vpss_ochn_size[vpss_ochn[0]], video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        return ret;
    }

    vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[1]].chn_en = XMEDIA_TRUE;
    vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[1]].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[vpss_ochn[1]].chn_config,
                                                vpss_ochn_size[vpss_ochn[1]], video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        return ret;
    }

    ret = sample_comm_vpss_start(vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        return ret;
    }

    vpss_crop_attr.enable = XMEDIA_TRUE;
    vpss_crop_attr.coord_mode = XMEDIA_VIDEO_COORD_MODE_ABS;
    memcpy(&vpss_crop_attr.rect, &effective_rect, sizeof(xmedia_video_rect));

    ret = xmedia_vpss_set_pipe_crop(vpss_pipe, &vpss_crop_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vpss pipe crop failed !\n");
        return ret;
    }

    return ret;
}

static xmedia_s32 sample_stitch_start_venc_vo(xmedia_video_size *vpss_ochn_size,
    xmedia_u32 framerate, sample_venc_config *venc_config, sample_vo_config *vo_config)
{
    xmedia_s32 ret;

    xmedia_s32 venc_chn_cnt = 2;
    xmedia_s32 venc_chn[2] = { 0, 1 };
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR};

    sample_vo_config_input vo_input = { 0 };
    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    xmedia_s32 vo_chn_num = 1;

    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_config->chn_info[venc_chn[0]].venc_en = XMEDIA_TRUE;
        venc_config->chn_info[venc_chn[0]].venc_chn = venc_chn[0];
        venc_config->chn_info[venc_chn[0]].payload_type = payload_type[venc_chn[0]];
        venc_config->chn_info[venc_chn[0]].rc_mode = rc_mode[venc_chn[0]];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config->chn_info[venc_chn[0]]);

        venc_config->chn_info[venc_chn[1]].venc_en = XMEDIA_TRUE;
        venc_config->chn_info[venc_chn[1]].venc_chn = venc_chn[1];
        venc_config->chn_info[venc_chn[1]].payload_type = payload_type[venc_chn[1]];
        venc_config->chn_info[venc_chn[1]].rc_mode = rc_mode[venc_chn[1]];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config->chn_info[venc_chn[1]]);

        ret = sample_comm_venc_start(venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            return ret;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            return ret;
        }
    } else {
        vo_input.screen_type = sample_vo_screen_type[0];
        vo_input.square_sort = 1;

        ret = sample_comm_vo_get_default_config(vo_input, vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            return ret;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            return ret;
        }
    }

    return ret;
}

xmedia_s32 sample_stitch(xmedia_u32 stitch_num, xmedia_bool calibrate_en)
{
    xmedia_s32 ret;
    sample_comm_video_param video_param = { 0 };

    xmedia_s32 vi_grp = 2;
    xmedia_s32 vi_pipe[VI_MAX_STITCH_NUM] = { 0, 1, 2, 3 };
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    vi_sensor_info sensor_info = { 0 };
    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config[VI_MAX_STITCH_NUM] = { 0 };
    xmedia_handle group = 0;

    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn[VI_MAX_STITCH_NUM] = { 0, 1, 2, 3 };
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };
    xmedia_video_stitch_luma_sync_attr luma_sync_attr = {0};

    xmedia_s32 venc_chn[2] = { 0, 1 };
    sample_venc_config venc_config = { 0 };

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    xmedia_s32 vo_chn_num = 1;
    sample_vo_config vo_config = { 0 };

    xmedia_char calibrate_mode;
    xmedia_u32 i;

    g_stitch_num = stitch_num;

    if (calibrate_en == XMEDIA_TRUE) {
        SAMPLE_PRT("input number to select stitch calibrate mode and press enter to confirm!\n");
        SAMPLE_PRT("calibrate mode: 0-PLANE, 1-CYLINDER\n");
        calibrate_mode = getchar();
        if (calibrate_mode == '0') {
            g_stitch_calibrate_mode = XMEDIA_VIDEO_STITCH_MODE_PLANE_PROJECTION;
        } else {
            g_stitch_calibrate_mode = XMEDIA_VIDEO_STITCH_MODE_CYLINDER_PROJECTION;
        }
        getchar();
    }

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    ret = sample_stitch_sys_vb_init(&sensor_info, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_stitch_sys_vb_init failed!\n");
        return ret;
    }

    ret = sample_stitch_start_vi_isp(stitch_num, vi_pipe, &sensor_info, &video_param,
        &isp_param, isp_config, &vi_config, &group);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_stitch_sys_vb_init failed!\n");
        goto sys_exit;
    }

    if (calibrate_en == XMEDIA_TRUE) {
        ret = sample_stitch_calibrate(vi_grp, vi_pipe, stitch_num, &sensor_info);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("stitch calibrate failed!\n");
            goto vi_isp_exit;
        }
    }

    ret = sample_stitch_start_vpss(vpss_pipe, vpss_ochn, &vpss_config, &video_param, vpss_ochn_size);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_stitch_start_vpss failed!\n");
        goto vi_isp_exit;
    }

    for (i = 0; i < stitch_num; i++) {
        ret = sample_comm_sys_vi_bind_vpss(i, vi_chn, vpss_pipe, vpss_ichn[i]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi bind vpss failed !\n");
            goto stop_vpss;
        }
    }

    ret = sample_stitch_start_venc_vo(vpss_ochn_size, framerate, &venc_config, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_stitch_start_venc_vo failed !\n");
        goto unbind_vi;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto stop_venc_vo;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto unbind_vpss0;
        }
    } else {
        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto stop_venc_vo;
        }
    }

    sample_stitch_init_isp_differ_attr(stitch_num);

    luma_sync_attr.enable             = XMEDIA_TRUE;
    luma_sync_attr.vi_grp             = vi_grp;
    luma_sync_attr.frame_interval     = 10;
    luma_sync_attr.smooth_str         = 8;
    luma_sync_attr.shading_adjust_thr = 64;

    ret = xmedia_vpss_set_pipe_stitch_luma_sync_attr(vpss_pipe, &luma_sync_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set vpss stitch luma sync attr failed !\n");
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
        app_liveserver_stop();
        app_liveserver_deinit();
    }

    sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
unbind_vpss0:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }
stop_venc_vo:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }
unbind_vi:
    for (i = 0; i < stitch_num; i++) {
        sample_comm_sys_vi_unbind_vpss(i, vi_chn, vpss_pipe, vpss_ichn[i]);
    }
stop_vpss:
    sample_comm_vpss_stop(&vpss_config);
vi_isp_exit:
    sample_comm_isp_stop(&isp_param);
    sample_comm_vi_stop(&vi_config);
    xmedia_sensor_destroy_group(group);
    sample_comm_isp_exit(&isp_param);
sys_exit:
    sample_stitch_sys_exit();

    return ret;
}

int main(int argc, char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 work_mode = 0;
    xmedia_s32 stream_mode = 0;

    signal(SIGINT, sample_stitch_handle_sig);
    signal(SIGTERM, sample_stitch_handle_sig);

    if (argc == 2) {
        if (!strncmp(argv[1], "-h", 2)) {
            sample_stitch_usage(argv[0]);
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
            sample_stitch_usage(argv[0]);
            return 0;
        }
    } else {
        sample_stitch_usage(argv[0]);
        return 0;
    }

    work_mode = atoi(argv[1]);

    switch (work_mode) {
        case 0:
            ret = sample_stitch(2, XMEDIA_FALSE);
            break;

        case 1:
            ret = sample_stitch(2, XMEDIA_TRUE);
            break;

        case 2:
            ret = sample_stitch(3, XMEDIA_FALSE);
            break;

        case 3:
            ret = sample_stitch(3, XMEDIA_TRUE);
            break;

        case 4:
            ret = sample_stitch(4, XMEDIA_FALSE);
            break;

        case 5:
            ret = sample_stitch(4, XMEDIA_TRUE);
            break;

        default:
            sample_stitch_usage(argv[0]);
            return 0;
    }

    if (XMEDIA_SUCCESS == ret) {
        SAMPLE_PRT("program exit normally!\n");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
    }

    return 0;
}
