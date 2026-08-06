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

#define SAMPLE_RESOLUTION_THRESHOLD (3200 * 2250)

static sample_comm_sensor_type sample_vio_sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                                          SENSOR3_TYPE, SENSOR4_TYPE };
static sample_comm_screen_type sample_vo_screen_type[MAX_SCREEN_NUM] = { SCREEN0_TYPE, SCREEN0_TYPE};
static xmedia_bool g_force_exit = XMEDIA_FALSE;

static xmedia_bool g_venc_use = XMEDIA_TRUE;

xmedia_void sample_vio_usage(xmedia_char *args)
{
    printf("\n"
           "***************************************************************\n"
           "Usage: %s [work_mode] [stream_mode]\n"
           "work_mode: \n"
           "    0:  vi online vpss online\n"
           "    1:  vi offline vpss offline\n"
           "    2:  vi offline vpss offline wdr\n"
           "    3:  vi offline vpss offline dis\n"
           "    4:  vi offline vpss offline ldc + spread\n"
           "    5:  vi offline vpss offline fisheye\n"
           "    6: vi offline vpss offline four grid\n"
           "    7: vi offline vpss offline switch linear and wdr\n"
           "    8: vi offline vpss offline switch resolution\n"
           "    9: vi offline vpss offline 2ch\n"
           "stream_mode: (default 1)\n"
           "    0: VO output\n"
           "    1: VENC output\n"
           "e.g: ./sample_vio 0 || ./sample_vio 0 0\n"
           "***************************************************************\n"
           "\n",
           args);
    return;
}

xmedia_s32 sample_vio_sys_init(sample_sys_config *sys_config)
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

xmedia_void sample_vio_sys_exit(void)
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

xmedia_void sample_vio_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        g_force_exit = XMEDIA_TRUE;
    }
}

xmedia_s32 sample_vio_vi_online_vpss_online()
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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
    vo_input.square_sort = 1;
    vo_input.screen_type = sample_vo_screen_type[0];

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;
    sys_config.sys_conf.pipe_mode[0].viproc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    sys_config.sys_conf.pipe_mode[0].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 20;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 3;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate,payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline()
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

    xmedia_s32 venc_chnl = 0;
    xmedia_s32 venc_chn[2] = { 0, 1 };
    xmedia_s32 venc_chn_cnt = 2;
    sample_venc_config venc_config = { 0 };
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H264, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H264CBR};

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    xmedia_s32 vo_chn_num = 1;
    sample_vo_config_input vo_input = { 0 };
    sample_vo_config vo_config = { 0 };
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[vi_pipe].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 5;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;

    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_wdr()
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe0 = 0;
    xmedia_s32 vi_pipe1 = 1;
    xmedia_s32 vi_grp = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };
    sample_vi_wdr_param wdr_param = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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

    vo_input.intf_sync = XMEDIA_VO_INTF_SYNC_800x480_50;
    vo_input.intf_type = XMEDIA_INTF_TYPE_LCD;
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sensor_type = sample_comm_vi_get_wdr_sensor_type(sensor_type);

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[vi_pipe0].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe0].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe0].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 4;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 5;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    sys_config.scene_cap.need_set_scene = XMEDIA_TRUE;
    sys_config.scene_cap.npu_load = XMEDIA_NPU_LOAD_LIGHT;
    sys_config.scene_cap.scene_capability.vi_chn.width = sensor_info.width;
    sys_config.scene_cap.scene_capability.vi_chn.height = sensor_info.height;
    if (sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_NONE && sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        sys_config.scene_cap.scene_capability.vi_chn.wdr_enable = XMEDIA_TRUE;
    } else {
        sys_config.scene_cap.scene_capability.vi_chn.wdr_enable = XMEDIA_FALSE;
    }
    sys_config.scene_cap.scene_capability.vpu_chn[0].vpu_chn_id = venc_chn[0];
    sys_config.scene_cap.scene_capability.vpu_chn[0].capability.framerate = framerate;
    sys_config.scene_cap.scene_capability.vpu_chn[0].capability.width = sensor_info.width;
    sys_config.scene_cap.scene_capability.vpu_chn[0].capability.height = sensor_info.height;
    sys_config.scene_cap.scene_capability.vpu_chn[1].vpu_chn_id = venc_chn[1];
    sys_config.scene_cap.scene_capability.vpu_chn[1].capability.framerate = framerate;
    sys_config.scene_cap.scene_capability.vpu_chn[1].capability.width = 640;
    sys_config.scene_cap.scene_capability.vpu_chn[1].capability.height = 480;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    wdr_param.vi_dev      = vi_dev;
    wdr_param.vi_pipe[0]  = vi_pipe0;
    wdr_param.vi_pipe[1]  = vi_pipe1;
    wdr_param.vi_grp      = vi_grp;
    wdr_param.vi_chn      = vi_chn;
    wdr_param.sensor_type = sensor_type;
    wdr_param.wdr_mode    = sensor_info.wdr_mode;
    sample_comm_vi_wdr_config_init(&wdr_param, &vi_config);

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe0] = vi_pipe0;
    isp_param.isp_info[vi_pipe0].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe0].mirror = mirror;
    isp_param.isp_info[vi_pipe0].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe0].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe0, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe0, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_dis(void)
{
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };
    xmedia_vi_dis_config vi_dis_config = { 0 };
    xmedia_vi_dis_attr vi_dis_attr = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_JPEG };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR};
    xmedia_s32 venc_chnl = 0;
    xmedia_s32 venc_chn[2] = { 0, 1 };
    xmedia_s32 venc_chn_cnt = 2;
    sample_venc_config venc_config = { 0 };

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[1] = { 0 };
    xmedia_s32 vo_chn_num = 1;
    sample_vo_config_input vo_input = { 0 };
    sample_vo_config vo_config = { 0 };
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    }

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 6;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;
    vi_config.pipe_info[vi_pipe].pipe_config.gdc_en = XMEDIA_TRUE;
    vi_dis_config.mode = XMEDIA_VI_DIS_MODE_6_DOF_GME;
    vi_dis_config.crop_ratio = 80;
    vi_dis_config.motion_level = XMEDIA_VI_DIS_MOTION_LEVEL_LOW;
    vi_dis_config.scale = XMEDIA_TRUE;
    vi_dis_config.buf_num = 3;
    vi_dis_attr.enable = XMEDIA_TRUE;
    vi_dis_attr.hor_limit = 2048;
    vi_dis_attr.ver_limit = 2048;
    vi_dis_attr.still_crop = XMEDIA_FALSE;
    vi_dis_attr.smooth_en = XMEDIA_TRUE;
    vi_dis_attr.motion_stable_coef = 0;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    ret = xmedia_vi_set_chn_dis_config(vi_pipe, vi_chn, &vi_dis_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn dis config failed!\n");
        goto exit1;
    }

    ret = xmedia_vi_set_chn_dis_attr(vi_pipe, vi_chn, &vi_dis_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn dis attr failed!\n");
        goto exit1;
    }

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate,payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_ldc_spread(void)
{
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };
    xmedia_video_ldc_attr vi_ldc_attr = { 0 };
    xmedia_vi_spread_attr vi_spread_attr = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
    }

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 5;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;
    vi_config.pipe_info[vi_pipe].pipe_config.gdc_en = XMEDIA_TRUE;

    vi_ldc_attr.enable = XMEDIA_TRUE;
    vi_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    vi_ldc_attr.ldcv2_attr.focal_len_x = 79908;
    vi_ldc_attr.ldcv2_attr.focal_len_y = 79965;
    vi_ldc_attr.ldcv2_attr.coor_shift_x = 60544;
    vi_ldc_attr.ldcv2_attr.coor_shift_y = 36220;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -53082;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 23062;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -5125;

    vi_spread_attr.enable = XMEDIA_TRUE;
    vi_spread_attr.spread_coef = 4;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    ret = xmedia_vi_set_chn_ldc_attr(vi_pipe, vi_chn, &vi_ldc_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn ldc attr failed!\n");
        goto exit1;
    }

    ret = xmedia_vi_set_chn_spread_attr(vi_pipe, vi_chn, &vi_spread_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi set chn spread attr failed!\n");
        goto exit1;
    }

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_fisheye(void)
{
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };
    xmedia_vi_fisheye_correction_attr vi_fisheye_correction_attr = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        sys_config.sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
        sys_config.sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    }

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 6;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;
    vi_config.pipe_info[vi_pipe].pipe_config.gdc_en = XMEDIA_TRUE;

    vi_fisheye_correction_attr.enable = XMEDIA_TRUE;
    vi_fisheye_correction_attr.out_size.width = sensor_info.width;
    vi_fisheye_correction_attr.out_size.height = sensor_info.height;
    vi_fisheye_correction_attr.fisheye_attr.hor_offset = 33;
    vi_fisheye_correction_attr.fisheye_attr.ver_offset = -38;
    vi_fisheye_correction_attr.fisheye_attr.mount_mode = XMEDIA_VI_FISHEYE_MOUNT_MODE_WALL;
    vi_fisheye_correction_attr.fisheye_attr.rgn_mode = XMEDIA_VI_FISHEYE_RGN_MODE_PAN_TILT;
    vi_fisheye_correction_attr.fisheye_attr.black_check_en = XMEDIA_FALSE;
    vi_fisheye_correction_attr.fisheye_attr.rgn_num = 1;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].view_mode = XMEDIA_VI_FISHEYE_VIEW_MODE_NORM;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].out_radius = 1573;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].pan_tilt_attr.pan = 180;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].pan_tilt_attr.tilt = 180;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].hor_zoom = 4095;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].out_rect.x = 0;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].out_rect.y = 0;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].out_rect.width = sensor_info.width;
    vi_fisheye_correction_attr.fisheye_attr.fisheye_rgn_attr[0].out_rect.height = sensor_info.height;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    ret = xmedia_vi_set_chn_fisheye_attr(vi_pipe, vi_chn, &vi_fisheye_correction_attr);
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

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_four_grid()
{
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    xmedia_u32 sensor_clk_ch = 1;
    xmedia_u32 sensor_rst_ch = 1;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe_num = 4;
    xmedia_s32 vpss_pipe[4] = {0,1,2,3};
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[1] = {0};
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

    xmedia_s32 vo_dev = 0;
    xmedia_s32 vo_layer = vo_dev;
    xmedia_s32 vo_chn[4] = {0,1,2,3};
    xmedia_s32 vo_chn_num = 4;
    sample_vo_config_input vo_input = { 0 };
    sample_vo_config vo_config = { 0 };
    vo_input.square_sort = 4;
    vo_input.screen_type = sample_vo_screen_type[0];

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[vi_pipe].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 5;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 10;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 10;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].sns_clk_ch = sensor_clk_ch;
    isp_param.isp_info[vi_pipe].sns_rst_ch = sensor_rst_ch;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;
    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vo default config failed !\n");
        goto exit4;
    }

    for(i = 0 ;i < vpss_pipe_num;i++) {
        // vpss config
        ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe[i]].pipe_config, pic_size, &video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            goto exit2;
        }

        vpss_ochn_size[0].width = vo_config.layer_config.img_size.width/2;
        vpss_ochn_size[0].height = vo_config.layer_config.img_size.height/2;

        vpss_config.pipe_info[vpss_pipe[i]].pipe_en = XMEDIA_TRUE;
        vpss_config.pipe_info[vpss_pipe[i]].pipe_no = vpss_pipe[i];

        vpss_chnl = vpss_ochn[0];
        vpss_config.pipe_info[vpss_pipe[i]].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
        vpss_config.pipe_info[vpss_pipe[i]].chn_info[vpss_chnl].chn_no = vpss_ochn[0];
        ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe[i]].chn_info[vpss_chnl].chn_config,
                                                    vpss_ochn_size[vpss_chnl], &video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            goto exit2;
        }
    }
    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    for(i = 0 ;i < vpss_pipe_num;i++) {
        ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe[i], vpss_ichn);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi bind vpss failed !\n");
            goto exit3;
        }
    }

    // vo init
    vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;
    ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vo start failed !\n");
        goto exit4;
    }
    for(i = 0 ;i < vpss_pipe_num;i++) {
        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe[i], vpss_ochn[0], vo_layer, vo_chn[i]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    PAUSE(g_force_exit);

    for(i = 0 ;i < vpss_pipe_num;i++) {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe[i], vpss_ochn[0], vo_layer, vo_chn[i]);
    }

exit5:
    sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);

exit4:
    for(i = 0 ;i < vpss_pipe_num;i++) {
        sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe[i], vpss_ichn);
    }

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

#define ISP_DYNAMIC_SWITCH_SLEEP_TIME 5000
static xmedia_s32 sample_vio_switch_to_linear(sample_vi_config *vi_config, sample_comm_video_param *video_param)
{
    vi_sensor_info           sensor_info  = { 0 };
    xmedia_isp_attr          isp_attr     = { 0 };
    xmedia_s32               ret          = XMEDIA_SUCCESS;
    xmedia_s32               sensor_type  = sample_vio_sensor_type[0];
    xmedia_s32               vi_dev       = 2;
    xmedia_s32               vi_pipe      = 0;
    xmedia_s32               vi_chn       = 0;
    xmedia_sensor_attr       attr         = {0};
    xmedia_u8                mipi_lane[4] = {1, 2, 4 ,8};
    xmedia_sensor_property   property     = { 0 };
    xmedia_u64               start, end;

    sample_comm_vi_stop(vi_config);
    xmedia_sensor_stop(vi_pipe);

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);

    ret = xmedia_sensor_set_mipi_lanes(vi_pipe, mipi_lane[sensor_info.lane_mode]);
    CHECK_RET(ret, "sensor set mipi_lanes");

    attr.width    = sensor_info.width;
    attr.height   = sensor_info.height;
    attr.wdr_mode = XMEDIA_VIDEO_WDR_MODE_NONE;
    ret = xmedia_sensor_set_attr(vi_pipe, &attr);
    CHECK_RET(ret, "sensor set attr");

    xmedia_sys_get_cur_pts(&start);
    xmedia_isp_get_attr(vi_pipe, &isp_attr);
    xmedia_sensor_get_property(vi_pipe, &property);
    isp_attr.size.width  = sensor_info.width;
    isp_attr.size.height = sensor_info.height;
    isp_attr.fps         = property.max_fps;
    isp_attr.wdr_mode    = XMEDIA_VIDEO_WDR_MODE_NONE;
    xmedia_isp_set_attr(vi_pipe, &isp_attr);
    do {
        usleep(ISP_DYNAMIC_SWITCH_SLEEP_TIME);
        xmedia_isp_get_attr(vi_pipe, &isp_attr);
    } while (isp_attr.wdr_mode != XMEDIA_VIDEO_WDR_MODE_NONE);
    xmedia_sys_get_cur_pts(&end);
    SAMPLE_PRT("switch to linear cost time: %llu us.\n", end - start);

    memset(vi_config, 0, sizeof(sample_vi_config));
    vi_config->dev_info[vi_dev].dev_en                    = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev].dev_no                    = vi_dev;
    vi_config->dev_info[vi_dev].sensor_type               = sensor_type;
    vi_config->pipe_info[vi_pipe].pipe_en                 = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].pipe_no                 = vi_pipe;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config->dev_bind_pipe[vi_dev].pipe[0]              = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev].pipe[1]              = -1;

    if ((sensor_info.width * sensor_info.height) > SAMPLE_RESOLUTION_THRESHOLD &&
        sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_NONE &&
        sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        system("echo 594000 > /sys/devices/mipi_rx/devfreq/mipi_rx/userspace/set_freq");
    } else {
        system("echo 475000 > /sys/devices/mipi_rx/devfreq/mipi_rx/userspace/set_freq");
    }

    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_vi_start failed !\n");
        return ret;
    }

    xmedia_sensor_start(vi_pipe);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vio_switch_to_wdr(sample_vi_config *vi_config, sample_comm_video_param *video_param)
{
    vi_sensor_info           sensor_info  = { 0 };
    xmedia_isp_attr          isp_attr     = { 0 };
    xmedia_s32               ret          = XMEDIA_SUCCESS;
    xmedia_s32               sensor_type  = sample_vio_sensor_type[1];
    xmedia_s32               vi_dev       = 2;
    xmedia_s32               vi_chn       = 0;
    xmedia_s32               vi_pipe0     = 0;
    xmedia_s32               vi_pipe1     = 1;
    xmedia_s32               vi_grp       = 0;
    xmedia_sensor_attr       attr         = {0};
    xmedia_u8                mipi_lane[4] = {1, 2, 4 ,8};
    xmedia_sensor_property   property     = { 0 };
    xmedia_u64               start, end;

    sample_comm_vi_stop(vi_config);
    xmedia_sensor_stop(vi_pipe0);

    sensor_type = sample_comm_vi_get_wdr_sensor_type(sensor_type);
    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);

    ret = xmedia_sensor_set_mipi_lanes(vi_pipe0, mipi_lane[sensor_info.lane_mode]);
    CHECK_RET(ret, "sensor set mipi_lanes");

    attr.width    = sensor_info.width;
    attr.height   = sensor_info.height;
    attr.wdr_mode = XMEDIA_VIDEO_WDR_MODE_2TO1_LINE;
    ret = xmedia_sensor_set_attr(vi_pipe0, &attr);
    CHECK_RET(ret, "sensor set attr");

    xmedia_sys_get_cur_pts(&start);
    xmedia_isp_get_attr(vi_pipe0, &isp_attr);
    xmedia_sensor_get_property(vi_pipe0, &property);
    isp_attr.size.width  = sensor_info.width;
    isp_attr.size.height = sensor_info.height;
    isp_attr.fps         = property.max_fps;
    isp_attr.wdr_mode    = XMEDIA_VIDEO_WDR_MODE_2TO1_LINE;
    xmedia_isp_set_attr(vi_pipe0, &isp_attr);
    do {
        usleep(ISP_DYNAMIC_SWITCH_SLEEP_TIME);
        xmedia_isp_get_attr(vi_pipe0, &isp_attr);
    } while (isp_attr.wdr_mode != XMEDIA_VIDEO_WDR_MODE_2TO1_LINE);
    xmedia_sys_get_cur_pts(&end);
    SAMPLE_PRT("switch to wdr cost time: %llu us.\n", end - start);

    memset(vi_config, 0, sizeof(sample_vi_config));
    vi_config->dev_info[vi_dev].dev_en                               = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev].dev_no                               = vi_dev;
    vi_config->dev_info[vi_dev].sensor_type                          = sensor_type;
    vi_config->pipe_info[vi_pipe0].pipe_en                           = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe0].pipe_no                           = vi_pipe0;
    vi_config->pipe_info[vi_pipe0].chn_info[vi_chn].chn_en           = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe0].chn_info[vi_chn].chn_no           = vi_chn;
    vi_config->pipe_info[vi_pipe1].pipe_en                           = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe1].pipe_no                           = vi_pipe1;
    vi_config->pipe_info[vi_pipe1].chn_info[vi_chn].chn_en           = XMEDIA_FALSE;
    vi_config->pipe_info[vi_pipe1].chn_info[vi_chn].chn_no           = vi_chn;
    vi_config->dev_bind_pipe[vi_dev].pipe[0]                         = vi_pipe0;
    vi_config->dev_bind_pipe[vi_dev].pipe[1]                         = vi_pipe1;
    vi_config->grp_info[vi_grp].grp                                  = vi_grp;
    vi_config->grp_info[vi_grp].grp_en                               = XMEDIA_TRUE;
    vi_config->grp_info[vi_grp].grp_config.grp_type                  = XMEDIA_VI_GRP_TYPE_WDR;
    vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[0] = vi_pipe0;
    vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.pipe_id[1] = vi_pipe1;
    vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.wdr_mode   = sensor_info.wdr_mode;
    vi_config->grp_info[vi_grp].grp_config.wdr_grp_config.cache_line = sensor_info.height;

    if ((sensor_info.width * sensor_info.height) > SAMPLE_RESOLUTION_THRESHOLD &&
        sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_NONE &&
        sensor_info.wdr_mode != XMEDIA_VIDEO_WDR_MODE_BUILT_IN) {
        system("echo 594000 > /sys/devices/mipi_rx/devfreq/mipi_rx/userspace/set_freq");
    } else {
        system("echo 475000 > /sys/devices/mipi_rx/devfreq/mipi_rx/userspace/set_freq");
    }

    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return ret;
    }

    xmedia_sensor_start(vi_pipe0);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_switch_linear_wdr()
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    xmedia_s32 sensor_type = sample_vio_sensor_type[0];
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[vi_pipe].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = sensor_info.width;
    pic_size.height = sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 4;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 5;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;

    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    /* ----------------------------------------------------------------- */
    /* ---------- dynamic switch between linear and wdr begin ---------- */
    /* ----------------------------------------------------------------- */
    printf("---------- press enter to switch linear to 2to1wdr. ----------\n");
    PAUSE(g_force_exit);
    sample_vio_switch_to_wdr(&vi_config, &video_param);

    printf("---------- press enter to switch 2to1wdr to linear. ----------\n");
    PAUSE(g_force_exit);
    sample_vio_switch_to_linear(&vi_config, &video_param);
    /* --------------------------------------------------------------- */
    /* ---------- dynamic switch between linear and wdr end ---------- */
    /* --------------------------------------------------------------- */

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

static xmedia_s32 sample_vio_switch_to_2M(sample_vi_config *vi_config, sample_comm_video_param *video_param)
{
    xmedia_s32             ret          = XMEDIA_SUCCESS;
    xmedia_s32             vi_dev       = 2;
    xmedia_s32             vi_pipe      = 0;
    xmedia_s32             vi_chn       = 0;
    vi_sensor_info         sensor_info  = { 0 };
    xmedia_s32             sensor_type  = OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT;
    xmedia_isp_attr        isp_attr     = { 0 };
    xmedia_sensor_attr     attr         = {0};
    xmedia_u8              mipi_lane[4] = {1, 2, 4 ,8};
    xmedia_sensor_property property     = { 0 };
    xmedia_u64             start, end;

    sample_comm_vi_stop(vi_config);
    xmedia_sensor_stop(vi_pipe);

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);

    ret = xmedia_sensor_set_mipi_lanes(vi_pipe, mipi_lane[sensor_info.lane_mode]);
    CHECK_RET(ret, "sensor set mipi_lanes");

    attr.width    = sensor_info.width;
    attr.height   = sensor_info.height;
    attr.wdr_mode = sensor_info.wdr_mode;
    ret = xmedia_sensor_set_attr(vi_pipe, &attr);
    CHECK_RET(ret, "sensor set attr");

    xmedia_sys_get_cur_pts(&start);

    xmedia_sensor_get_property(vi_pipe, &property);
    xmedia_isp_get_attr(vi_pipe, &isp_attr);
    isp_attr.size.width  = sensor_info.width;
    isp_attr.size.height = sensor_info.height;
    isp_attr.wdr_mode    = sensor_info.wdr_mode;
    isp_attr.fps         = property.max_fps;
    xmedia_isp_set_attr(vi_pipe, &isp_attr);
    do {
        usleep(ISP_DYNAMIC_SWITCH_SLEEP_TIME);
        xmedia_isp_get_attr(vi_pipe, &isp_attr);
    } while (isp_attr.size.width != sensor_info.width || isp_attr.size.height != sensor_info.height);
    xmedia_sys_get_cur_pts(&end);
    SAMPLE_PRT("switch to 2M cost time: %llu us.\n", end - start);

    memset(vi_config, 0, sizeof(sample_vi_config));
    vi_config->dev_info[vi_dev].dev_en                    = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev].dev_no                    = vi_dev;
    vi_config->dev_info[vi_dev].sensor_type               = sensor_type;
    vi_config->pipe_info[vi_pipe].pipe_en                 = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].pipe_no                 = vi_pipe;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config->dev_bind_pipe[vi_dev].pipe[0]              = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev].pipe[1]              = -1;

    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return ret;
    }

    xmedia_sensor_start(vi_pipe);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vio_switch_to_8M(sample_vi_config *vi_config, sample_comm_video_param *video_param)
{
    xmedia_s32             ret          = XMEDIA_SUCCESS;
    xmedia_s32             vi_dev       = 2;
    xmedia_s32             vi_pipe      = 0;
    xmedia_s32             vi_chn       = 0;
    vi_sensor_info         sensor_info  = { 0 };
    xmedia_s32             sensor_type  = OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT;
    xmedia_isp_attr        isp_attr     = { 0 };
    xmedia_sensor_attr     attr         = {0};
    xmedia_u8              mipi_lane[4] = {1, 2, 4 ,8};
    xmedia_sensor_property property     = { 0 };
    xmedia_u64             start, end;

    sample_comm_vi_stop(vi_config);
    xmedia_sensor_stop(vi_pipe);

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);

    ret = xmedia_sensor_set_mipi_lanes(vi_pipe, mipi_lane[sensor_info.lane_mode]);
    CHECK_RET(ret, "sensor set mipi_lanes");

    attr.width    = sensor_info.width;
    attr.height   = sensor_info.height;
    attr.wdr_mode = sensor_info.wdr_mode;
    ret = xmedia_sensor_set_attr(vi_pipe, &attr);
    CHECK_RET(ret, "sensor set attr");

    xmedia_sys_get_cur_pts(&start);
    xmedia_sensor_get_property(vi_pipe, &property);
    xmedia_isp_get_attr(vi_pipe, &isp_attr);
    isp_attr.size.width  = sensor_info.width;
    isp_attr.size.height = sensor_info.height;
    isp_attr.wdr_mode    = sensor_info.wdr_mode;
    isp_attr.fps         = property.max_fps;
    xmedia_isp_set_attr(vi_pipe, &isp_attr);
    do {
        usleep(ISP_DYNAMIC_SWITCH_SLEEP_TIME);
        xmedia_isp_get_attr(vi_pipe, &isp_attr);
    } while (isp_attr.size.width != sensor_info.width || isp_attr.size.height != sensor_info.height);
    xmedia_sys_get_cur_pts(&end);
    SAMPLE_PRT("switch to 8M cost time: %llu us.\n", end - start);

    memset(vi_config, 0, sizeof(sample_vi_config));
    vi_config->dev_info[vi_dev].dev_en                    = XMEDIA_TRUE;
    vi_config->dev_info[vi_dev].dev_no                    = vi_dev;
    vi_config->dev_info[vi_dev].sensor_type               = sensor_type;
    vi_config->pipe_info[vi_pipe].pipe_en                 = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].pipe_no                 = vi_pipe;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config->pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config->dev_bind_pipe[vi_dev].pipe[0]              = vi_pipe;
    vi_config->dev_bind_pipe[vi_dev].pipe[1]              = -1;

    // vi start
    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return ret;
    }

    xmedia_sensor_start(vi_pipe);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_switch_resolution()
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };
    sample_sys_config sys_config = { 0 };

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_pipe = 0;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    xmedia_s32 sensor_type = OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT;
    xmedia_u32 framerate = 0;
    vi_sensor_info sensor_info = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_bool mirror = XMEDIA_FALSE;
    xmedia_bool flip = XMEDIA_FALSE;

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_ichn = 0;
    xmedia_s32 vpss_ochn[2] = { 0, 1 };
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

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
    vo_input.screen_type = sample_vo_screen_type[0];
    vo_input.square_sort = 1;

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    sample_comm_vi_get_sensor_info(sensor_type, &sensor_info);
    sample_comm_vi_get_framerate_by_sensor(sensor_type, &framerate);

    // sys init
    sys_config.sys_conf.pipe_mode[vi_pipe].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
    sys_config.sys_conf.pipe_mode[vi_pipe].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

    sys_config.vb_conf.max_pool_cnt = 25;

    pic_size.width = 3840;//sensor_info.width;
    pic_size.height = 2160;//sensor_info.height;
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, sensor_info.pixel_format,
                                               sensor_info.bit_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[0].block_size = blk_size;
    sys_config.vb_conf.common_pool[0].block_cnt = 2;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = blk_size;
    sys_config.vb_conf.common_pool[1].block_cnt = 5;

    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[2].block_size = blk_size;
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        return ret;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type;
    vi_config.pipe_info[vi_pipe].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].pipe_no = vi_pipe;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    isp_config.fps = framerate;
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info.pixel_format;
    isp_config.size.height = sensor_info.height;
    isp_config.size.width = sensor_info.width;
    isp_config.wdr_mode = sensor_info.wdr_mode;

    // isp pipe init
    isp_param.pipe[vi_pipe] = vi_pipe;
    isp_param.isp_info[vi_pipe].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe].sensor_type = sensor_type;
    isp_param.isp_info[vi_pipe].mirror = mirror;
    isp_param.isp_info[vi_pipe].flip = flip;

    memcpy(&(isp_param.isp_info[vi_pipe].isp_config), &isp_config, sizeof(xmedia_isp_config));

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

    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    vpss_ochn_size[0].width = sensor_info.width;
    vpss_ochn_size[0].height = sensor_info.height;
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
        goto exit2;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[vpss_chnl], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit2;
    }

    // vpss start
    ret = sample_comm_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        goto exit2;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind vpss failed !\n");
        goto exit3;
    }

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate, payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate, &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];
        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate, &venc_config.chn_info[venc_chnl]);

        ret = sample_comm_venc_start(&venc_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit5;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit6;
        }

        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit7;
        }
    } else {
        // vo init
        ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            goto exit4;
        }

        ret = sample_comm_vo_start(vo_dev, vo_layer, vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            goto exit4;
        }

        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vo failed !\n");
            goto exit5;
        }
    }

    /* ------------------------------------------------------------ */
    /* ---------- dynamic switch between 2M and 8M begin ---------- */
    /* ------------------------------------------------------------ */
    printf("---------- press enter to switch 2M to 8M. ----------\n");
    PAUSE(g_force_exit);
    sample_vio_switch_to_8M(&vi_config, &video_param);

    printf("---------- press enter to switch 8M to 2M. ----------\n");
    PAUSE(g_force_exit);
    sample_vio_switch_to_2M(&vi_config, &video_param);
    /* --------------------------------------------------------------- */
    /* ---------- dynamic switch between linear and wdr end ---------- */
    /* --------------------------------------------------------------- */

    PAUSE(g_force_exit);

    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop_get_stream();
    }

exit7:
    if (g_venc_use == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
    }

exit6:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);
    } else {
        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn[0], vo_layer, vo_chn[0]);
    }

exit5:
    if (g_venc_use == XMEDIA_TRUE) {
        sample_comm_venc_stop(&venc_config);
    } else {
        sample_comm_vo_stop(vo_dev, vo_layer, vo_chn, vo_chn_num);
    }

exit4:
    sample_comm_sys_vi_unbind_vpss(vi_pipe, vi_chn, vpss_pipe, vpss_ichn);

exit3:
    sample_comm_vpss_stop(&vpss_config);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}

xmedia_s32 sample_vio_vi_offline_vpss_offline_2ch(void)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size[2] = { 0 };
    xmedia_video_size sub_pic_size = { 0 };
    sample_comm_video_param video_param = { 0 };

    sample_comm_video_param video_param1 = { 0 };
    sample_sys_config sys_config = { 0 };
    xmedia_u32 i;

    xmedia_s32 vi_dev = 2;
    xmedia_s32 vi_dev1 = 0;

    xmedia_s32 vi_pipe0 = 0;
    xmedia_s32 vi_pipe1 = 1;
    xmedia_s32 vi_chn = 0;
    sample_vi_config vi_config = { 0 };

    sample_comm_sensor_type sensor_type[MAX_SENSOR_NUM] = { SENSOR0_TYPE, SENSOR1_TYPE, SENSOR2_TYPE,
                                                            SENSOR3_TYPE, SENSOR4_TYPE };
    xmedia_u32 framerate[MAX_SENSOR_NUM] = { 0 };
    vi_sensor_info sensor_info[MAX_SENSOR_NUM] = { 0 };
    sample_isp_param isp_param = { 0 };
    xmedia_isp_config isp_config = { 0 };
    xmedia_isp_config isp_config1 = { 0 };

    xmedia_s32 vpss_chnl = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_pipe1 = 1;
    xmedia_s32 vpss_ochn[4] = { 0, 1, 2, 3};
    sample_vpss_config vpss_config = { 0 };
    xmedia_video_size vpss_ochn_size[VPSS_MAX_OCHN_NUM] = { 0 };

    xmedia_s32 venc_chnl = 0;
    xmedia_s32 venc_chn[4] = { 0, 1, 2, 3};
    xmedia_s32 venc_chn_cnt = 4;
    sample_venc_config venc_config = { 0 };
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { PT_H265, PT_H265, PT_H265,PT_H265 };
    xmedia_venc_rc_mode rc_mode[VENC_MAX_CHN_NUM] = {VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR,VENC_RC_MODE_H265CBR};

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
    sys_config.vb_conf.common_pool[2].block_cnt = 3;

    // vi pipe1 yuv
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[3].block_size = blk_size;
    sys_config.vb_conf.common_pool[3].block_cnt = 3;


    // vpss chn0
    blk_size = sample_comm_sys_get_buffer_size(pic_size[0], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[5].block_size = blk_size;
    sys_config.vb_conf.common_pool[5].block_cnt = 3;

    // vpss chn1
    blk_size = sample_comm_sys_get_buffer_size(pic_size[1], video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[7].block_size = blk_size;
    sys_config.vb_conf.common_pool[7].block_cnt = 3;


    // vpss chn2
    sub_pic_size.width = 640;
    sub_pic_size.height = 480;
    blk_size = sample_comm_sys_get_buffer_size(sub_pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[6].block_size = blk_size;
    sys_config.vb_conf.common_pool[6].block_cnt = 3+3;



    sys_config.vb_conf.supplement_config = 1;

    ret = sample_vio_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init failed !\n");
        goto exit0;
    }

    vi_config.dev_info[vi_dev].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev].dev_no = vi_dev;
    vi_config.dev_info[vi_dev].sensor_type = sensor_type[vi_dev];
    vi_config.pipe_info[vi_pipe0].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe0].pipe_no = vi_pipe0;
    vi_config.pipe_info[vi_pipe0].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe0].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev].pipe[0] = vi_pipe0;
    vi_config.dev_bind_pipe[vi_dev].pipe[1] = -1;

    vi_config.dev_info[vi_dev1].dev_en = XMEDIA_TRUE;
    vi_config.dev_info[vi_dev1].dev_no = vi_dev1;
    vi_config.dev_info[vi_dev1].sensor_type = sensor_type[vi_dev1];
    vi_config.pipe_info[vi_pipe1].pipe_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe1].pipe_no = vi_pipe1;
    vi_config.pipe_info[vi_pipe1].chn_info[vi_chn].chn_en = XMEDIA_TRUE;
    vi_config.pipe_info[vi_pipe1].chn_info[vi_chn].chn_no = vi_chn;
    vi_config.dev_bind_pipe[vi_dev1].pipe[0] = vi_pipe1;
    vi_config.dev_bind_pipe[vi_dev1].pipe[1] = -1;

    isp_config.fps = framerate[vi_dev];
    isp_config.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config.mode_config.master_mode.slave_num = 0;
    isp_config.pixel_fmt = sensor_info[vi_dev].pixel_format;
    isp_config.size.height = sensor_info[vi_dev].height;
    isp_config.size.width = sensor_info[vi_dev].width;
    isp_config.wdr_mode = sensor_info[vi_dev].wdr_mode;

    isp_config1.fps = framerate[vi_dev1];
    isp_config1.mode_config.work_mode = XMEDIA_ISP_WORK_MODE_MASTER;
    isp_config1.mode_config.master_mode.blend_stat_enable = XMEDIA_FALSE;
    isp_config1.mode_config.master_mode.slave_num = 0;
    isp_config1.pixel_fmt = sensor_info[vi_dev1].pixel_format;
    isp_config1.size.height = sensor_info[vi_dev1].height;
    isp_config1.size.width = sensor_info[vi_dev1].width;
    isp_config1.wdr_mode = sensor_info[vi_dev1].wdr_mode;

    isp_param.pipe[vi_pipe0] = vi_pipe0;
    isp_param.isp_info[vi_pipe0].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe0].sensor_type = sensor_type[vi_dev];
    isp_param.isp_info[vi_pipe0].sns_work_mode = XMEDIA_SENSOR_WORK_MODE_NORMAL;

    isp_param.pipe[vi_pipe1] = vi_pipe1;
    isp_param.isp_info[vi_pipe1].isp_pipe_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe1].isp_sensor_en = XMEDIA_TRUE;
    isp_param.isp_info[vi_pipe1].sensor_type = sensor_type[vi_dev1];
    isp_param.isp_info[vi_pipe1].sns_work_mode = XMEDIA_SENSOR_WORK_MODE_NORMAL;
    memcpy(&(isp_param.isp_info[vi_pipe0].isp_config), &isp_config, sizeof(xmedia_isp_config));
    memcpy(&(isp_param.isp_info[vi_pipe1].isp_config), &isp_config1, sizeof(xmedia_isp_config));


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


    // isp start
    ret = sample_comm_isp_start(&isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto exit2;
    }


    ret = sample_comm_sys_vi_bind_vpss(vi_pipe0, vi_chn, vpss_pipe, vpss_chnl);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind mcf failed !\n");
        goto exit4;
    }

    ret = sample_comm_sys_vi_bind_vpss(vi_pipe1, vi_chn, vpss_pipe1, vpss_chnl);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vi bind mcf failed !\n");
        goto exit5;
    }

    // vpss config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe].pipe_config,
        pic_size[0], &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed!\n");
        goto exit5;
    }

    // vpss pipe1 config
    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config.pipe_info[vpss_pipe1].pipe_config,
        pic_size[1], &video_param1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed!\n");
        goto exit5;
    }

    vpss_ochn_size[0].width = sensor_info[vi_dev].width;
    vpss_ochn_size[0].height = sensor_info[vi_dev].height;
    vpss_ochn_size[1].width = 640;
    vpss_ochn_size[1].height = 480;
    vpss_ochn_size[2].width = sensor_info[vi_dev1].width;
    vpss_ochn_size[2].height = sensor_info[vi_dev1].height;
    vpss_ochn_size[3].width = 640;
    vpss_ochn_size[3].height = 480;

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

    vpss_config.pipe_info[vpss_pipe1].pipe_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe1].pipe_no = vpss_pipe1;

    vpss_chnl = vpss_ochn[0];
    vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_no = vpss_ochn[0];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[2], &video_param1);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        goto exit5;
    }

    vpss_chnl = vpss_ochn[1];
    vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_en = XMEDIA_TRUE;
    vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_no = vpss_ochn[1];
    ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config.pipe_info[vpss_pipe1].chn_info[vpss_chnl].chn_config,
                                                vpss_ochn_size[3], &video_param1);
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

    if (g_venc_use == XMEDIA_TRUE) {
        // venc init
        app_liveserver_init();
        app_liveserver_start(vpss_ochn_size, venc_chn_cnt, framerate[vi_dev], payload_type);

        venc_chnl = venc_chn[0];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[0], framerate[vi_dev1], &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[1];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[1], framerate[vi_dev1], &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[2];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[2], framerate[vi_dev], &venc_config.chn_info[venc_chnl]);

        venc_chnl = venc_chn[3];
        venc_config.chn_info[venc_chnl].venc_en = XMEDIA_TRUE;
        venc_config.chn_info[venc_chnl].venc_chn = venc_chnl;
        venc_config.chn_info[venc_chnl].payload_type = payload_type[venc_chnl];
        venc_config.chn_info[venc_chnl].rc_mode = rc_mode[venc_chnl];

        sample_comm_venc_get_default_chn_info(vpss_ochn_size[3], framerate[vi_dev], &venc_config.chn_info[venc_chnl]);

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
            goto exit9_1;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe1, vpss_ochn[0], venc_chn[2]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit9_2;
        }

        ret = sample_comm_sys_vpss_bind_venc(vpss_pipe1, vpss_ochn[1], venc_chn[3]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind venc failed !\n");
            goto exit9_2;
        }
        //sample_comm_sys_from_venc_get_bind_table(venc_chn,venc_chn_cnt);
        ret = sample_comm_venc_start_get_stream(venc_chn, venc_chn_cnt, XMEDIA_TRUE, XMEDIA_FALSE, ".");
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto exit10;
        }
    }

    PAUSE(g_force_exit);

    sample_comm_venc_stop_get_stream();

exit10:
    app_liveserver_stop();
    app_liveserver_deinit();
    sample_comm_sys_vpss_unbind_venc(vpss_pipe1, vpss_ochn[1], venc_chn[3]);

exit9_2:
    sample_comm_sys_vpss_unbind_venc(vpss_pipe1, vpss_ochn[0], venc_chn[2]);
exit9_1:
    sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[1], venc_chn[1]);
exit9:
    sample_comm_sys_vpss_unbind_venc(vpss_pipe, vpss_ochn[0], venc_chn[0]);

exit8:
    sample_comm_venc_stop(&venc_config);

exit6:
    sample_comm_vpss_stop(&vpss_config);

exit5:
    ret = sample_comm_sys_vi_unbind_vpss(vi_pipe1, vi_chn, vpss_pipe1, 0);

exit4:
    ret = sample_comm_sys_vi_unbind_vpss(vi_pipe0, vi_chn, vpss_pipe, 0);

exit2:
    sample_comm_isp_stop(&isp_param);

exit1:
    sample_comm_vi_stop(&vi_config);

exit0:
    sample_comm_isp_exit(&isp_param);
    sample_vio_sys_exit();

    return ret;
}


int main(int argc, char **argv)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 work_mode = 0;
    xmedia_s32 stream_mode = 0;

    signal(SIGINT, sample_vio_handle_sig);
    signal(SIGTERM, sample_vio_handle_sig);

    if (argc == 2) {
        if (!strncmp(argv[1], "-h", 2)) {
            sample_vio_usage(argv[0]);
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
            sample_vio_usage(argv[0]);
            return 0;
        }
    } else {
        sample_vio_usage(argv[0]);
        return 0;
    }

    work_mode = atoi(argv[1]);

    switch (work_mode) {
        case 0:
            ret = sample_vio_vi_online_vpss_online();
            break;

        case 1:
            ret = sample_vio_vi_offline_vpss_offline();
            break;

        case 2:
            ret = sample_vio_vi_offline_vpss_offline_wdr();
            break;

        case 3:
            ret = sample_vio_vi_offline_vpss_offline_dis();
            break;

        case 4:
            ret = sample_vio_vi_offline_vpss_offline_ldc_spread();
            break;

        case 5:
            ret = sample_vio_vi_offline_vpss_offline_fisheye();
            break;

        case 6:
            ret = sample_vio_vi_offline_vpss_offline_four_grid();
            break;

        case 7:
            ret = sample_vio_vi_offline_vpss_offline_switch_linear_wdr();
            break;

        case 8:
            ret = sample_vio_vi_offline_vpss_offline_switch_resolution();
            break;
        case 9:
            ret = sample_vio_vi_offline_vpss_offline_2ch();
            break;

        default:
            sample_vio_usage(argv[0]);
            return 0;
    }

    if (XMEDIA_SUCCESS == ret) {
        SAMPLE_PRT("program exit normally!\n");
    } else {
        SAMPLE_PRT("program exit abnormally!\n");
    }

    return 0;
}
