
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include "sample_comm_livestream.h"
#include "sample_comm_sys.h"
#include "sample_comm_vdec.h"
#include "sample_comm_venc.h"
#include "sample_comm_vgs.h"
#include "sample_comm_vo.h"
#include "sample_comm_vpss.h"

typedef struct {
    xmedia_u32 vdec_chn_num;
    xmedia_u32 vdec_chan[VDEC_MAX_CHN_NUM];
    xmedia_s32 vpss_pipe[VPSS_MAX_PIPE_NUM];
    xmedia_s32 vpss_ochn[VPSS_MAX_OCHN_NUM];
    xmedia_u32 vo_chn_num;
    xmedia_s32 vo_chn[VO_MAX_CHN_NUM];
    xmedia_s32 vo_dev[VO_MAX_DEV_NUM];
    xmedia_s32 vo_layer[VO_MAX_LAYER_NUM];
} sample_chan_info;

typedef struct {
    xmedia_bool play_once;
    xmedia_bool bypass;
    xmedia_bool rtsp_en;
    xmedia_bool en_userdata;
    xmedia_bool compress_en;
    xmedia_bool lowdelay_en;
    xmedia_s32 chan_num;
    xmedia_s32 dec_width;
    xmedia_s32 dec_height;
    xmedia_s32 disp_width;
    xmedia_s32 disp_height;
    xmedia_u32 pts_delta_us;
    xmedia_s32 line_cnt;
    xmedia_bool max_userdata_size;
    xmedia_payload_type vdec_type;
    xmedia_vdec_send_mode send_mode;
    sample_comm_screen_type screen_type;
} sample_vdec_param;

static sample_chan_info g_chan_info = {
    .vdec_chn_num = 1,
    .vo_chn_num = 1,
    .vo_dev[0] = 0,
    .vo_layer[0] = 0,
    .vo_dev[1] = 1,
    .vo_layer[1] = 1,
    .vdec_chan[0] = 0,
    .vpss_pipe[0] = 0,
    .vpss_ochn[0] = 0,
    .vo_chn[0] = 0,
    .vdec_chan[1] = 1,
    .vpss_pipe[1] = 1,
    .vpss_ochn[1] = 0,
    .vo_chn[1] = 1,
    .vdec_chan[2] = 2,
    .vpss_pipe[2] = 2,
    .vpss_ochn[2] = 0,
    .vo_chn[2] = 2,
    .vdec_chan[3] = 3,
    .vpss_pipe[3] = 3,
    .vpss_ochn[3] = 0,
    .vo_chn[3] = 3,
};

static sample_vdec_param g_smp_vdec_param = {
    .play_once = XMEDIA_FALSE,
    .bypass = XMEDIA_FALSE,
    .rtsp_en = XMEDIA_FALSE,
    .en_userdata = XMEDIA_FALSE,
    .compress_en = XMEDIA_FALSE,
    .lowdelay_en = XMEDIA_FALSE,
    .vdec_type = PT_H265,
    .send_mode = XMEDIA_VDEC_SEND_MODE_STREAM,
    .dec_width = 3840,
    .dec_height = 2160,
    .screen_type = SIL9024_BT1120_1920X1080P60,
    .disp_width = 1920,
    .disp_height = 1088,
    .pts_delta_us = 33333,
    .max_userdata_size = 1024,
    .line_cnt = 1,
};

FILE *g_es_file = XMEDIA_NULL;
static sample_venc_config g_rtsp_venc_config = {0};
static xmedia_bool g_rtsp_started = XMEDIA_FALSE;

xmedia_void sample_vdec_handle_sig(xmedia_s32 signo)
{
    if (SIGINT == signo || SIGTSTP == signo || SIGTERM == signo) {
        xmedia_vb_exit();
        xmedia_sys_exit();
        SAMPLE_PRT("\033[0;31mprogram exit abnormally!\033[0;39m\n");
    }

    exit(0);
}

xmedia_void sample_vdec_usage(char *prg_nm)
{
    printf(" --- VDEC-VPSS-VO DEMO ---\n");
    printf(" usage: %s vfile vtype -[options] \n", prg_nm);
    printf(" vtype: h264/h265\n");
    printf(" options:\n"
           " -w,       user set dec width\n"
           " -h,       user set dec height\n"
           " -once,    send stream one time only\n"
           " -frame,   send stream by frame\n"
           " -ldy,     enable lowdelay\n"
           " -cmp,     enable compress\n"
           " -lcd,     display by lcd\n"
           " -mipi,    display by mipi\n"
           " -fps,     display fps\n"
           " -usd,     enable userdata decode.\n"
           " -bypass,  decode only, not bind vpss vo.\n"
           " -rtsp,    push decoded output to RTSP as well.\n");
    printf(" examples: \n");
    printf(" ./sample_vdec vfile h265\n");
    return;
}

xmedia_s32 sample_vdec_parse_arg(int argc, char *argv[])
{
    xmedia_s32 index = 0;
    xmedia_u32 pts_delta_us = 0;
    xmedia_u32 disp_fps = 0;
    xmedia_s32 width = 0;
    xmedia_s32 hight = 0;

    if (argc < 3) {
        sample_vdec_usage(argv[0]);
        return XMEDIA_FAILURE;
    }

    if (!strcasecmp("h264", argv[2])) {
        g_smp_vdec_param.vdec_type = PT_H264;
    } else if (!strcasecmp("h265", argv[2])) {
        g_smp_vdec_param.vdec_type = PT_H265;
    } else {
        SAMPLE_PRT("unsupport video codec type!\n");
        return XMEDIA_FAILURE;
    }

    g_es_file = fopen(argv[1], "rb");
    if (g_es_file == XMEDIA_NULL) {
        SAMPLE_PRT("open file %s error!\n", argv[1]);
        return XMEDIA_FAILURE;
    }

    for (index = 0; index < argc; index++) {
        if (strcasestr("-once", argv[index])) {
            SAMPLE_PRT("Play once only.\n");
            g_smp_vdec_param.play_once = XMEDIA_TRUE;
        }

        if (strcasestr("-bypass", argv[index])) {
            SAMPLE_PRT("decode only, no vpss vo.\n");
            g_smp_vdec_param.bypass = XMEDIA_TRUE;
        }

        if (strcasestr("-rtsp", argv[index])) {
            SAMPLE_PRT("enable RTSP push for decoded stream.\n");
            g_smp_vdec_param.rtsp_en = XMEDIA_TRUE;
        }

        if (strcasestr("-frame", argv[index])) {
            SAMPLE_PRT("send frame mode.\n");
            g_smp_vdec_param.send_mode = XMEDIA_VDEC_SEND_MODE_FRAME;
        }

        if (strcasestr("-ldy", argv[index])) {
            SAMPLE_PRT("enable lowdelay.\n");
            g_smp_vdec_param.lowdelay_en = XMEDIA_TRUE;
            g_smp_vdec_param.send_mode = XMEDIA_VDEC_SEND_MODE_FRAME;
        }

        if (strcasestr("-fps", argv[index])) {
            disp_fps = atoi(argv[index + 1]);
            pts_delta_us = 1000000 / disp_fps;
            SAMPLE_PRT("set disp fsp %u, pts_delta_us: %u\n", disp_fps, pts_delta_us);
            g_smp_vdec_param.pts_delta_us = pts_delta_us;
        }

        if (strcasestr("-usd", argv[index])) {
            SAMPLE_PRT("enable userdata.\n");
            g_smp_vdec_param.en_userdata = XMEDIA_TRUE;
        }
        if (strcasestr("-cmp", argv[index])) {
            SAMPLE_PRT("enable compress.\n");
            g_smp_vdec_param.compress_en = XMEDIA_TRUE;
        }

        if (strcasestr("-w", argv[index])) {
            if ((width = atoi(argv[index + 1])) < 0) {
                SAMPLE_PRT("invalid width:%s.\n", argv[index + 1]);
                return XMEDIA_FAILURE;
            }

            g_smp_vdec_param.dec_width = ALIGN_UP(width, 16);
            SAMPLE_PRT("set dec width: %u\n", g_smp_vdec_param.dec_width);
        }

        if (strcasestr("-h", argv[index])) {
            if ((hight = atoi(argv[index + 1])) < 0) {
                SAMPLE_PRT("invalid hight:%s.\n", argv[index + 1]);
                return XMEDIA_FAILURE;
            }

            g_smp_vdec_param.dec_height = ALIGN_UP(hight, 16);
            SAMPLE_PRT("set dec height: %u\n", g_smp_vdec_param.dec_height);
        }

        if (strcasestr("-lcd", argv[index])) {
            SAMPLE_PRT("display lcd mode.\n");
            g_smp_vdec_param.screen_type = MICROTECH_MTF050_LCD_800X480;
            g_smp_vdec_param.disp_width = 800;
            g_smp_vdec_param.disp_height = 480;
        }

        if (strcasestr("-mipi", argv[index])) {
            SAMPLE_PRT("display mipi mode.\n");
            g_smp_vdec_param.screen_type = SATOZ_SAT935_MIPI_800X1280_RGB8888_24BIT;
            g_smp_vdec_param.disp_width = 800;
            g_smp_vdec_param.disp_height = 1280;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_sys_vb_init(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_u32 buf_size = 0;
    xmedia_video_size pic_size = {0};
    sample_sys_config sys_config = {0};
    sample_comm_video_param video_param = {0};

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;

    // vpss vb pool config
    pic_size.width = g_smp_vdec_param.dec_width;
    pic_size.height = g_smp_vdec_param.dec_height;
    buf_size = sample_comm_sys_get_buffer_size(pic_size, video_param.video_fmt, video_param.pixel_fmt,
                                               video_param.data_width, video_param.compress_mode);
    sys_config.vb_conf.common_pool[1].block_size = buf_size;
    // sys_config.vb_conf.common_pool[1].block_cnt = 8;
    sys_config.vb_conf.common_pool[1].block_cnt = 12;
    sys_config.vb_conf.common_pool[1].map_mode = XMEDIA_VB_MAP_MODE_NONE;

    sys_config.vb_conf.max_pool_cnt = 20;
    sys_config.vb_conf.supplement_config = XMEDIA_VB_SUPPLEMENT_VDEC_INFO_ENABLE;

    ret = sample_comm_sys_init(&sys_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sys init fail!\n");
        return ret;
    }

    ret = sample_comm_vgs_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vsg init failed!\n");
        return ret;
    }

    ret = sample_comm_vdec_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vdec init fail!\n");
        return ret;
    }

    ret = sample_comm_vpss_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss init failed!\n");
        return ret;
    }

    ret = sample_comm_vo_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vo init fail!\n");
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_void sample_sys_vb_exit(xmedia_void)
{
    sample_comm_vo_exit();
    sample_comm_vpss_exit();
    sample_comm_vdec_exit();
    sample_comm_vgs_exit();
    sample_comm_sys_exit();

    return;
}

xmedia_s32 sample_vdec_start(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_u32 i;
    const xmedia_u32 chan_num = g_chan_info.vdec_chn_num;
    xmedia_u32 buf_size = 0;
    xmedia_u32 width = g_smp_vdec_param.dec_width;
    xmedia_u32 height = g_smp_vdec_param.dec_height;
    xmedia_vdec_send_mode send_mode = g_smp_vdec_param.send_mode;
    xmedia_payload_type vdec_type = g_smp_vdec_param.vdec_type;
    xmedia_video_compress_mode compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    sample_vdec_attr vdec_attr[VDEC_MAX_CHN_NUM] = {0};

    if (g_smp_vdec_param.compress_en) {
        compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_TILE;
    }

    for (i = 0; i < chan_num; i++) {
        buf_size = xmedia_vdec_get_frame_buffer_size(vdec_type, width, height, compress_mode);
        vdec_attr[i].chn_attr.vdec_type = vdec_type;
        vdec_attr[i].chn_attr.pic_width = width;
        vdec_attr[i].chn_attr.pic_height = height;
        vdec_attr[i].chn_attr.send_mode = send_mode;
        vdec_attr[i].chn_attr.compress_mode = compress_mode;
        vdec_attr[i].chn_attr.video_format = XMEDIA_VIDEO_FMT_TILE_64x64;
        vdec_attr[i].chn_attr.stream_buf_size = MIN2(64 * 1024 + width * height * 3 / 2, 16 * 1024 * 1024);
        vdec_attr[i].chn_attr.frame_buf_cnt = 3;
        vdec_attr[i].chn_attr.frame_buf_size = buf_size;
        vdec_attr[i].chn_attr.userdata_attr.enable = g_smp_vdec_param.en_userdata;
        vdec_attr[i].chn_attr.userdata_attr.max_userdata_size = g_smp_vdec_param.max_userdata_size;
        vdec_attr[i].chn_attr.lowdelay_attr.enable = g_smp_vdec_param.lowdelay_en;
        vdec_attr[i].chn_attr.lowdelay_attr.line_cnt = g_smp_vdec_param.line_cnt;
    }

    ret = sample_comm_vdec_start(chan_num, vdec_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vdec start failed!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

// xmedia_s32 sample_vpss_start(sample_vpss_config *vpss_config)
// {
//     xmedia_s32 ret;
//     xmedia_s32 i = 0;
//     xmedia_s32 chnl = 0;
//     xmedia_s32 vdec_chan = 0;
//     xmedia_s32 vpss_pipe = 0;
//     xmedia_s32 vpss_ochn = {0};
//     xmedia_video_size pic_size = {0};
//     sample_comm_video_param video_param = {0};
//     xmedia_video_size vpss_ochn_size[1] = {0};

//     if (g_smp_vdec_param.bypass) {
//         return XMEDIA_SUCCESS;
//     }

//     video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
//     video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
//     video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
//     video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
//     pic_size.width = g_smp_vdec_param.dec_width;
//     pic_size.height = g_smp_vdec_param.dec_height;
//     vpss_ochn_size[0].width = g_smp_vdec_param.disp_width;
//     vpss_ochn_size[0].height = g_smp_vdec_param.disp_height;

//     ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config->pipe_info[0].pipe_config, pic_size, &video_param);
//     if (ret != XMEDIA_SUCCESS) {
//         SAMPLE_PRT("get default pipe cfg failed !\n");
//         return ret;
//     }

//     for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
//         vpss_pipe = g_chan_info.vpss_pipe[i];
//         vpss_ochn = g_chan_info.vpss_ochn[i];

//         vpss_config->pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
//         vpss_config->pipe_info[vpss_pipe].pipe_no = vpss_pipe;

//         chnl = vpss_ochn;
//         vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
//         vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_no = vpss_ochn;
//         ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config,
//                                                     vpss_ochn_size[0], &video_param);
//         if (ret != XMEDIA_SUCCESS) {
//             SAMPLE_PRT("get default pipe cfg failed !\n");
//             return ret;
//         }

//         vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config.mode = XMEDIA_VPSS_OCHN_MODE_AUTO;
//     }

//     ret = sample_comm_vpss_start(vpss_config);
//     if (ret != XMEDIA_SUCCESS) {
//         SAMPLE_PRT("vpss start failed !\n");
//         return ret;
//     }

//     for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
//         vpss_pipe = g_chan_info.vpss_pipe[i];
//         vpss_ochn = g_chan_info.vpss_ochn[i];
//         ret = sample_comm_sys_vdec_bind_vpss(vdec_chan, vpss_pipe, vpss_ochn);
//         if (ret != XMEDIA_SUCCESS) {
//             SAMPLE_PRT("vdec chn: %d bind vpss pipe: %d, chn:%d failed !\n", vdec_chan, vpss_pipe, vpss_ochn);
//             return ret;
//         }
//     }

//     return XMEDIA_SUCCESS;
// }
xmedia_s32 sample_vpss_start(sample_vpss_config *vpss_config)
{
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    xmedia_s32 chnl = 0;
    xmedia_s32 vdec_chan = 0;
    xmedia_s32 vpss_pipe = 0;
    xmedia_video_size pic_size = {0};
    sample_comm_video_param video_param = {0};
    xmedia_video_size vpss_ochn_size[2] = {0};  // 支持两个输出通道

    if (g_smp_vdec_param.bypass) {
        return XMEDIA_SUCCESS;
    }

    video_param.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    video_param.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    video_param.data_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    video_param.compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    pic_size.width = g_smp_vdec_param.dec_width;
    pic_size.height = g_smp_vdec_param.dec_height;

    // 输出通道0：用于显示
    vpss_ochn_size[0].width = g_smp_vdec_param.disp_width;
    vpss_ochn_size[0].height = g_smp_vdec_param.disp_height;
    // 输出通道1：用于RTSP（尺寸与显示相同）
    vpss_ochn_size[1].width = g_smp_vdec_param.disp_width;
    vpss_ochn_size[1].height = g_smp_vdec_param.disp_height;

    ret = sample_comm_vpss_get_default_pipe_cfg(&vpss_config->pipe_info[0].pipe_config, pic_size, &video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get default pipe cfg failed !\n");
        return ret;
    }

    for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
        vpss_pipe = g_chan_info.vpss_pipe[i];
        vpss_config->pipe_info[vpss_pipe].pipe_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].pipe_no = vpss_pipe;

        // 配置输出通道0（用于 VO）
        chnl = 0;
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_no = chnl;
        ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config,
                                                    vpss_ochn_size[0], &video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default ochn cfg for ch0 failed !\n");
            return ret;
        }
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config.mode = XMEDIA_VPSS_OCHN_MODE_AUTO;

        // 配置输出通道1（用于 RTSP）
        chnl = 1;
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_en = XMEDIA_TRUE;
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_no = chnl;
        ret = sample_comm_vpss_get_default_ochn_cfg(&vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config,
                                                    vpss_ochn_size[1], &video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default ochn cfg for ch1 failed !\n");
            return ret;
        }
        vpss_config->pipe_info[vpss_pipe].chn_info[chnl].chn_config.mode = XMEDIA_VPSS_OCHN_MODE_AUTO;
    }

    ret = sample_comm_vpss_start(vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        return ret;
    }

    // VDEC → VPSS 绑定（只需一次，VPSS 会自动将输入帧分发到所有启用的输出通道）
    for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
        vdec_chan = g_chan_info.vdec_chan[i];
        vpss_pipe = g_chan_info.vpss_pipe[i];
        ret = sample_comm_sys_vdec_bind_vpss(vdec_chan, vpss_pipe, 0);  // 第三个参数无关紧要
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vdec chn: %d bind vpss pipe: %d failed !\n", vdec_chan, vpss_pipe);
            return ret;
        }
    }

    return XMEDIA_SUCCESS;
}


xmedia_s32 sample_vo_start(xmedia_void)
{
    xmedia_u32 i;
    xmedia_s32 ret;
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
    xmedia_s32 vo_chn;
    xmedia_s32 vo_chn_num = g_chan_info.vo_chn_num;
    xmedia_s32 vo_dev = g_chan_info.vo_dev[0];
    xmedia_s32 vo_layer = g_chan_info.vo_layer[0];
    sample_vo_config_input vo_input = {0};
    sample_vo_config vo_config = {0};

    if (g_smp_vdec_param.bypass) {
        return XMEDIA_SUCCESS;
    }

    vo_input.screen_type = g_smp_vdec_param.screen_type;
    vo_input.square_sort = 1;

    ret = sample_comm_vo_get_default_config(vo_input, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("get vo default config failed !\n");
        return ret;
    }

    vo_config.layer_config.part_mode = XMEDIA_VO_PARTITION_MODE_MULTI;

    ret = sample_comm_vo_start(vo_dev, vo_layer, g_chan_info.vo_chn, vo_chn_num, XMEDIA_TRUE, &vo_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vo start failed !\n");
        return ret;
    }

    for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
        vpss_pipe = g_chan_info.vpss_pipe[i];
        vpss_ochn = g_chan_info.vpss_ochn[i];
        vo_chn = g_chan_info.vo_chn[i];
        ret = sample_comm_sys_vpss_bind_vo(vpss_pipe, vpss_ochn, vo_layer, vo_chn);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss pipe: %d, chn:%d bind vo layer: %d, chn: %d failed !\n",
                       vpss_pipe, vpss_ochn, vo_layer, vo_chn);
            return ret;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vdec_stop(xmedia_void)
{
    xmedia_s32 vdec_chn_num = g_chan_info.vdec_chn_num;

    sample_comm_vdec_stop(vdec_chn_num);

    return;
}

xmedia_void sample_vpss_stop(sample_vpss_config *vpss_config)
{
    xmedia_s32 i = 0;

    if (g_smp_vdec_param.bypass) {
        return;
    }

    for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
        sample_comm_sys_vdec_unbind_vpss(i, i, i);
    }

    sample_comm_vpss_stop(vpss_config);

    return;
}

xmedia_void sample_vo_stop(xmedia_void)
{
    xmedia_u32 i;
    xmedia_s32 vpss_pipe;
    xmedia_s32 vpss_ochn;
    xmedia_s32 vo_chn;
    xmedia_s32 vo_chn_num = g_chan_info.vo_chn_num;
    xmedia_s32 vo_dev = g_chan_info.vo_dev[0];
    xmedia_s32 vo_layer = g_chan_info.vo_layer[0];

    if (g_smp_vdec_param.bypass) {
        return;
    }

    for (i = 0; i < g_chan_info.vdec_chn_num; i++) {
        vpss_pipe = g_chan_info.vpss_pipe[i];
        vpss_ochn = g_chan_info.vpss_ochn[i];
        vo_chn = g_chan_info.vo_chn[i];

        sample_comm_sys_vpss_unbind_vo(vpss_pipe, vpss_ochn, vo_layer, vo_chn);
    }

    sample_comm_vo_stop(vo_dev, vo_layer, g_chan_info.vo_chn, vo_chn_num);

    return;
}

xmedia_s32 sample_vdec_rtsp_start(xmedia_video_size *vpss_out_size, xmedia_payload_type payload_type)
{
    xmedia_s32 ret;
    xmedia_s32 venc_chn[1] = {0};
    xmedia_u32 framerate = 30;
    xmedia_payload_type payload[1] = {payload_type};
    memset(&g_rtsp_venc_config, 0, sizeof(g_rtsp_venc_config));

    ret = sample_comm_venc_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_init failed!\n");
        return ret;
    }

    // 基本配置
    g_rtsp_venc_config.chn_info[0].venc_en = XMEDIA_TRUE;
    g_rtsp_venc_config.chn_info[0].venc_chn = 0;
    g_rtsp_venc_config.chn_info[0].payload_type = payload_type;

    // 先获取默认编码参数（会填充合理的宽高、帧率、码率等）
    sample_comm_venc_get_default_chn_info(*vpss_out_size, framerate, &g_rtsp_venc_config.chn_info[0]);

    // 关键修改：将 RC 模式改为固定 QP（FIXQP），避免 ISP 依赖
    g_rtsp_venc_config.chn_info[0].rc_mode = (payload_type == PT_H264) ?
        VENC_RC_MODE_H264FIXQP : VENC_RC_MODE_H265FIXQP;
    g_rtsp_venc_config.chn_info[0].venc_gop_attr.gop_mode = VENC_GOPMODE_NORMALP;

    ret = sample_comm_venc_start(&g_rtsp_venc_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_start failed!\n");
        goto exit2;
    }

    // ret = sample_comm_sys_vpss_bind_venc(0, 0, 0);
    ret = sample_comm_sys_vpss_bind_venc(0, 1, 0);   // pipe 0, vpss输出通道1, venc通道0
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_sys_vpss_bind_venc failed!\n");
        goto exit1;
    }

    ret = app_liveserver_init();
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("app_liveserver_init failed!\n");
        goto exit2;
    }

    ret = app_liveserver_start(vpss_out_size, 1, framerate, payload);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("app_liveserver_start failed!\n");
        goto exit3;
    }

    ret = sample_comm_venc_start_get_stream(venc_chn, 1, XMEDIA_FALSE, XMEDIA_FALSE, ".");
    g_rtsp_started = (ret == XMEDIA_SUCCESS);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_comm_venc_start_get_stream failed!\n");
        goto exit5;
    }

    return XMEDIA_SUCCESS;

exit5:
    app_liveserver_stop();
    app_liveserver_deinit();
exit3:
    sample_comm_venc_stop(&g_rtsp_venc_config);
exit2:
    // sample_comm_sys_vpss_unbind_venc(0, 0, 0);
    sample_comm_sys_vpss_unbind_venc(0, 1, 0);
exit1:
    sample_comm_venc_stop(&g_rtsp_venc_config);
    sample_comm_venc_exit();
    return ret;
}

xmedia_void sample_vdec_rtsp_stop(xmedia_void)
{
    if (g_rtsp_started) {
        sample_comm_venc_stop_get_stream();
        g_rtsp_started = XMEDIA_FALSE;
    }
    sample_comm_sys_vpss_unbind_venc(0, 0, 0);
    sample_comm_venc_stop(&g_rtsp_venc_config);
    app_liveserver_stop();
    app_liveserver_deinit();
    sample_comm_venc_exit();
}

xmedia_void sample_vdec_send_stream()
{
    xmedia_s32 i = 0;
    const xmedia_s32 chan_num = g_chan_info.vdec_chn_num;
    pthread_t stm_thread[VDEC_MAX_CHN_NUM] = {0};
    pthread_t frm_thread[VDEC_MAX_CHN_NUM] = {0};
    pthread_t usd_thread[VDEC_MAX_CHN_NUM] = {0};
    vdec_thread_param thread_param[VDEC_MAX_CHN_NUM] = {0};

    for (i = 0; i < chan_num; i++) {
        thread_param[i].es_file = g_es_file;
        thread_param[i].type = g_smp_vdec_param.vdec_type;
        thread_param[i].send_mode = g_smp_vdec_param.send_mode;
        thread_param[i].chn_id = i;
        thread_param[i].interval_time = 10 * 1000;
        thread_param[i].pts_init = 0;
        thread_param[i].pts_increase = g_smp_vdec_param.pts_delta_us;
        thread_param[i].thread_ctrl = THREAD_CTRL_START;
        thread_param[i].circle_send = !g_smp_vdec_param.play_once;
        thread_param[i].milli_sec = 0;
    }

    sample_comm_vdec_start_send_stream(chan_num, &thread_param[0], &stm_thread[0]);

    if (g_smp_vdec_param.bypass) {
        sample_comm_vdec_start_get_pic(chan_num, &thread_param[0], &frm_thread[0]);
    }

    if (g_smp_vdec_param.en_userdata) {
        sample_comm_vdec_start_get_usd(chan_num, &thread_param[0], &usd_thread[0]);
    }

    sample_comm_vdec_cmd_ctrl(chan_num, &thread_param[0]);

    sample_comm_vdec_stop_send_stream(chan_num, &thread_param[0], &stm_thread[0]);

    if (g_smp_vdec_param.bypass) {
        sample_comm_vdec_stop_get_pic(chan_num, &thread_param[0], &frm_thread[0]);
    }

    if (g_smp_vdec_param.en_userdata) {
        sample_comm_vdec_stop_get_usd(chan_num, &thread_param[0], &usd_thread[0]);
    }

    return;
}

int main(int argc, char *argv[])
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    sample_vpss_config vpss_config = {0};

    signal(SIGINT, sample_vdec_handle_sig);
    signal(SIGTERM, sample_vdec_handle_sig);

    ret = sample_vdec_parse_arg(argc, argv);
    if (ret != XMEDIA_SUCCESS) {
        return XMEDIA_FAILURE;
    }

    ret = sample_sys_vb_init();
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    ret = sample_vdec_start();
    if (ret != XMEDIA_SUCCESS) {
        goto exit0;
    }

    ret = sample_vpss_start(&vpss_config);
    if (ret != XMEDIA_SUCCESS) {
        goto exit1;
    }

    ret = sample_vo_start();
    if (ret != XMEDIA_SUCCESS) {
        goto exit2;
    }

    if (g_smp_vdec_param.rtsp_en) {
        xmedia_video_size vpss_out_size = {0};
        vpss_out_size.width = g_smp_vdec_param.disp_width;
        vpss_out_size.height = g_smp_vdec_param.disp_height;
        ret = sample_vdec_rtsp_start(&vpss_out_size, g_smp_vdec_param.vdec_type == PT_H265 ? PT_H265 : PT_H264);
        if (ret != XMEDIA_SUCCESS) {
            goto exit3;
        }
    }

    sample_vdec_send_stream();

    if (g_smp_vdec_param.rtsp_en) {
        sample_vdec_rtsp_stop();
    }

    sample_vo_stop();
    return ret;

exit3:
    sample_vo_stop();
exit2:
    sample_vpss_stop(&vpss_config);
exit1:
    sample_vdec_stop();
exit0:
    sample_sys_vb_exit();

    if (g_es_file != XMEDIA_NULL) {
        fclose(g_es_file);
        g_es_file = XMEDIA_NULL;
    }

    return ret;
}
