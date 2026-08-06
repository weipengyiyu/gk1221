/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <pthread.h>
#include <sys/mount.h>
#include <sys/syscall.h>
#include "sample_comm.h"
#include "sample_vehicle_media.h"
#include "sample_comm_livestream.h"
#include "sample_comm_private_udp.h"
#include "math_fun.h"
#include "xmedia_type.h"
#include "xmedia_debug.h"
#include "sample_comm_sys.h"
#include "sample_comm_venc.h"
#include "xcam_livestream_rtsp_server.h"
#include "xcam_liveserver.h"
#include "sample_vehicle_pq_load.h"

#define SD_DEV0 "/dev/mmcblk1p1"
#define SD_DEV1 "/dev/mmcblk1"
#define SD_DIR "/mnt/"

typedef struct {
    sample_venc_getstream_para getstream_para;
    sample_vcl_record_cfg record_cfg;
} sample_vcl_rec_param;

#define MIPI_RX_PHY0_BASE_ADDE 0x11030000
#define MIPI_RX_PHY1_BASE_ADDE 0x11040000
#define MIPI_RX_PHY2_BASE_ADDE 0x11050000
#define MIPI_RX_PHY3_BASE_ADDE 0x11060000

static xmedia_bool g_use_demo_pq = XMEDIA_FALSE;

static sample_vcl_rec_param g_get_rec_param;

static pthread_t g_venc_pid;

static xmedia_s32 g_mem_dev;

static xmedia_void *sample_vcl_media_sys_memmap(xmedia_u32 phy_addr, xmedia_u32 size)
{
    xmedia_u32 diff;
    xmedia_u32 page_phy;
    xmedia_u32 page_size;
    xmedia_u8* page_addr;

    page_phy = phy_addr & 0xfffff000;
    diff = phy_addr - page_phy;

    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;
    page_addr = mmap((void *)0, page_size, PROT_READ|PROT_WRITE, MAP_SHARED, g_mem_dev, page_phy);
    if (MAP_FAILED == page_addr) {
        SAMPLE_PRT("media sys mmap error\n");
        return XMEDIA_NULL;
    }

    return (xmedia_void *)(page_addr + diff);
}

static xmedia_s32 sample_vcl_media_sys_memunmap(xmedia_void *vir_addr, xmedia_u32 size)
{
    xmedia_u32 page_addr;
    xmedia_u32 page_size;
    xmedia_u32 diff;

    page_addr = (((xmedia_u32)vir_addr) & 0xfffff000);
    diff = (xmedia_u32)vir_addr - page_addr;
    page_size = ((size + diff - 1) & 0xfffff000) + 0x1000;

    munmap((xmedia_void*)page_addr, page_size);

    return XMEDIA_SUCCESS;
}

static xmedia_bool sample_vehicle_is_directory_exists(const xmedia_char *path)
{
    struct stat statbuf;
    if (stat(path, &statbuf) == 0) {
        return S_ISDIR(statbuf.st_mode);
    }
    return XMEDIA_FALSE;
}

static xmedia_s32 sample_vehicle_record_save_stream(FILE* pFd, xmedia_venc_stream* pstStream)
{
    xmedia_s32 i;

    for (i = 0; i < pstStream->pack_count; i++) {
        fwrite(pstStream->pack[i].vir_addr + pstStream->pack[i].offset,
               pstStream->pack[i].len - pstStream->pack[i].offset, 1, pFd);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vehicle_record_liveserver_send_video_data(xcam_handle venc_handle, xmedia_payload_type payload_type, xmedia_venc_stream *stream)
{
    xcam_livestream_rtsp_data rtsp_data;
    xcam_bool is_key_frame = XCAM_FALSE;
    xmedia_venc_data_type data_type;
    xmedia_s32 ret;
    xmedia_u64 cur_pts = 0;

    if (xcam_liveserver_is_init() == XCAM_FALSE) {
        return XCAM_LIVESERVER_ERR_NOT_INIT;
    }

    data_type = stream->pack[0].data_type;
    if (payload_type == PT_H265) {
        is_key_frame = ((data_type.h265e_type == H265E_NALU_VPS)
            || (data_type.h265e_type == H265E_NALU_ISLICE)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    } else if (payload_type == PT_H264) {
        is_key_frame = ((data_type.h264e_type == H264E_NALU_IDRSLICE)
            || (data_type.h264e_type == H264E_NALU_ISLICE)
            || (data_type.h264e_type == H264E_NALU_SPS)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    }

    xmedia_sys_get_cur_pts(&cur_pts);
    rtsp_data.pts_us = cur_pts;
    rtsp_data.seq_num = stream->seq;
    rtsp_data.is_key_frame = is_key_frame;
    rtsp_data.block_cnt = stream->pack_count;
    for (xcam_u32 idx = 0; idx < stream->pack_count; ++idx) {
        rtsp_data.data_ptr[idx] = stream->pack[idx].vir_addr;
        rtsp_data.data_len[idx] = stream->pack[idx].len;
    }

    ret = xcam_liveserver_send_video_data(venc_handle, &rtsp_data);

    return ret;
}

static xmedia_s32 sample_vehicle_record_get_time_str(xmedia_char *time_str)
{
    xmedia_s32 ret;
    static xmedia_s32 num = -1;
    struct tm t;
    struct timeval tv;
    static struct tm last_time;
    xmedia_u32 buf_size = 64;

    if (gettimeofday(&tv, NULL) != 0) {
        SAMPLE_PRT("gettimeofday error\n");
        return XMEDIA_FAILURE;
    }

    if (tv.tv_usec > 500000) { /* 500000: Unit Conversion */
        tv.tv_sec++;
    }

    localtime_r((time_t *)&tv.tv_sec, &t);

    if (t.tm_year == 0) {
        SAMPLE_PRT("localtime_r error\n");
        return XMEDIA_FAILURE;
    }

    if ((t.tm_year == last_time.tm_year) &&
        (t.tm_mon == last_time.tm_mon) &&
        (t.tm_mday == last_time.tm_mday) &&
        (t.tm_hour == last_time.tm_hour) &&
        (t.tm_min == last_time.tm_min) &&
        (t.tm_sec == last_time.tm_sec)) {
        num++;
    } else {
        num = 0;
    }

    if (num >= 100) {
        SAMPLE_PRT("num=%d, file name over lenght error!\n", num);
        return XMEDIA_FAILURE;
    }

    memcpy(&last_time, &t, sizeof(struct tm));
    ret = snprintf(time_str, buf_size, "%4d_%02d_%02d_%02d%02d%02d",
        t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec); /* 1900: count begin */
    if (ret < 0) {
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_bool sample_vehicle_venc_is_idr(xmedia_venc_chn_attr *chn_attr, xmedia_venc_stream *venc_stream)
{
    xcam_bool is_key_frame = XCAM_FALSE;
    xmedia_venc_data_type data_type;

    data_type = venc_stream->pack[0].data_type;
    if (chn_attr->venc_attr.en_type == PT_H265) {
        is_key_frame = ((data_type.h265e_type == H265E_NALU_VPS)
            || (data_type.h265e_type == H265E_NALU_ISLICE)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    } else if (chn_attr->venc_attr.en_type == PT_H264) {
        is_key_frame = ((data_type.h264e_type == H264E_NALU_IDRSLICE)
            || (data_type.h264e_type == H264E_NALU_ISLICE)
            || (data_type.h264e_type == H264E_NALU_SPS)) ? XMEDIA_TRUE : XMEDIA_FALSE;
    }

    return is_key_frame;
}

static xmedia_void* sample_vehicle_venc_get_stream_proc(xmedia_void *pData)
{
    sample_vcl_rec_param *rec_param = (sample_vcl_rec_param*)pData;
    sample_venc_getstream_para *param = &rec_param->getstream_para;
    sample_vcl_record_cfg *record_cfg = &rec_param->record_cfg;
    xmedia_s32 chn_cnt = param->cnt;
    xmedia_s32 i;
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_venc_chn_attr venc_chn_attr;
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM];
    xmedia_char file_post_fix[VENC_MAX_CHN_NUM][10];

    xmedia_char file_name[VENC_MAX_CHN_NUM][512];
    xmedia_char file_path[256];
    FILE *file_ptr[VENC_MAX_CHN_NUM];

    struct timeval time_out;
    xmedia_venc_stream venc_stream;
    xmedia_venc_chn_status stat;
    xmedia_u32 venc_mask = 0;

    static xmedia_u32 file_id[VENC_MAX_CHN_NUM] = {0};
    static xmedia_u64 start_pts[VENC_MAX_CHN_NUM] = {0};
    static xmedia_u64 end_pts[VENC_MAX_CHN_NUM] = {0};
    static xmedia_bool frist_frame[VENC_MAX_CHN_NUM] = {0};
    xmedia_char time_str[64] = {0};

    xmedia_u64 recode_duration = record_cfg->rec_duration * 1000 * 1000;

    if (chn_cnt >= VENC_MAX_CHN_NUM) {
        SAMPLE_PRT("input venc chn count invaild\n");
        return XMEDIA_NULL;
    }

    memset(file_path, 0, 256);
    snprintf(file_path, 256, "%s%s", SD_DIR, param->save_path);
    mkdir(file_path, S_IRWXU|S_IRWXG|S_IRWXO);

    if (record_cfg->rec_enable) {
        param->save_stream = XMEDIA_TRUE;
    }

    if (mount(SD_DEV0, SD_DIR, "vfat", MS_DIRSYNC, NULL) != 0 && mount(SD_DEV1, SD_DIR, "vfat", MS_DIRSYNC, NULL) != 0) {
        SAMPLE_PRT("sd mount fail\n");
        param->save_stream = XMEDIA_FALSE;
    }

    if (!sample_vehicle_is_directory_exists(file_path)) {
        if (mkdir(file_path, 0755) != 0) {
            SAMPLE_PRT("mkdir %s fail\n", file_path);
            param->save_stream = XMEDIA_FALSE;
        }
    }

    for (i = 0; i < chn_cnt; ++i) {
        if (param->venc_chn[i] < 0) {
            continue;
        }

        ret = xmedia_venc_get_chn_attr(param->venc_chn[i], &venc_chn_attr);
        if (XMEDIA_SUCCESS != ret) {
            SAMPLE_PRT("xmedia_venc_get_chn_attr chn[%d] failed with %#x!\n", param->venc_chn[i], ret);
            return XMEDIA_NULL;
        }

        payload_type[i] = venc_chn_attr.venc_attr.en_type;

        ret = sample_comm_venc_get_file_post_fix(payload_type[i], file_post_fix[i]);
        if (XMEDIA_SUCCESS != ret) {
            SAMPLE_PRT("sample_comm_venc_get_file_post_fix [%d] failed with %#x!\n", payload_type[i], ret);
            return XMEDIA_NULL;
        }

        if (param->save_stream == XMEDIA_TRUE) {
            if (PT_JPEG != payload_type[i]) {
                sample_vehicle_record_get_time_str(time_str);
                snprintf(file_name[i], 512, "%s/%d_%s%s", file_path, file_id[i], time_str, file_post_fix[i]);
                SAMPLE_PRT("file_name %s !\n", file_name[i]);
                file_ptr[i] = fopen(file_name[i], "wb");
                if (!file_ptr[i]) {
                    SAMPLE_PRT("open file %s failed!\n", file_name[i]);
                    return XMEDIA_NULL;
                }
                chmod(file_name[i], S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
            }
        }
        venc_mask |= 1 << param->venc_chn[i];
    }

    while (param->thread_start) {
        time_out.tv_sec  = 2;
        time_out.tv_usec = 0;
        ret = xmedia_venc_select(venc_mask, &time_out);
        if (ret == XMEDIA_ERRCODE_INVALID_PARAM || ret == XMEDIA_FAILURE) {
            SAMPLE_PRT("select err\n");
            break;
        } else if (ret == XMEDIA_ERRCODE_TIMEOUT) {
            param->stream_timeout_cnt++;
            SAMPLE_PRT("get venc stream time out, continue. \n");
            usleep(100 * 1000);
            continue;
        }

        for (i = 0; i < chn_cnt; ++i) {
            if (param->venc_chn[i] < 0) {
                continue;
            }

            ret = xmedia_venc_query_status(param->venc_chn[i], &stat);
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_PRT("xmedia_venc_query_status chn[%d] failed with %#x!\n", i, ret);
                break;
            }

            if (0 == stat.cur_packs) {
                continue;
            }

            memset(&venc_stream, 0, sizeof(venc_stream));
            venc_stream.pack = (xmedia_venc_pack*)malloc(sizeof(xmedia_venc_pack) * stat.cur_packs);
            if (XMEDIA_NULL == venc_stream.pack) {
                SAMPLE_PRT("malloc stream pack failed!\n");
                break;
            }

            venc_stream.pack_count = stat.cur_packs;
            ret = xmedia_venc_get_stream(param->venc_chn[i], &venc_stream, -1);
            if (XMEDIA_SUCCESS != ret) {
                free(venc_stream.pack);
                venc_stream.pack = XMEDIA_NULL;
                xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                SAMPLE_PRT("xmedia_venc_get_stream failed with %#x!\n", ret);
                break;
            }

            if (param->save_stream == XMEDIA_TRUE) {
                frist_frame[i] = sample_vehicle_venc_is_idr(&venc_chn_attr, &venc_stream);
                if (start_pts[i] == 0) {
                    start_pts[i] = venc_stream.pack[0].pts;
                }

                end_pts[i] = venc_stream.pack[0].pts;
                if (frist_frame[i] && (recode_duration <= (end_pts[i] - start_pts[i]))) {
                    start_pts[i] = venc_stream.pack[0].pts;
                    file_id[i]++;
                    SAMPLE_PRT("new file  \n");

                    fclose(file_ptr[i]);
                    sample_vehicle_record_get_time_str(time_str);
                    snprintf(file_name[i], 512, "%s/%d_%s%s", file_path, file_id[i], time_str, file_post_fix[i]);
                    SAMPLE_PRT("file_name %s !\n", file_name[i]);
                    file_ptr[i] = fopen(file_name[i], "wb");
                    if (!file_ptr[i]) {
                        free(venc_stream.pack);
                        venc_stream.pack = XMEDIA_NULL;
                        xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                        SAMPLE_PRT("open file %s failed!\n", file_name[i]);
                        return XMEDIA_NULL;
                    }
                    chmod(file_name[i], S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);
                }
            }


            if (((payload_type[i] == PT_H264) || (payload_type[i] == PT_H265))) {
                sample_vehicle_record_liveserver_send_video_data(i, payload_type[i], &venc_stream);
            }

            if ((param->save_stream == XMEDIA_TRUE) && (PT_JPEG != payload_type[i])) {
                ret = sample_vehicle_record_save_stream(file_ptr[i], &venc_stream);
                if (XMEDIA_SUCCESS != ret) {
                    SAMPLE_PRT("save stream failed!\n");
                    free(venc_stream.pack);
                    venc_stream.pack = XMEDIA_NULL;
                    xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
                    break;
                }
            }

            ret = xmedia_venc_release_stream(param->venc_chn[i], &venc_stream);
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_PRT("xmedia_venc_release_stream failed!\n");
                free(venc_stream.pack);
                venc_stream.pack = XMEDIA_NULL;
                break;
            }

            free(venc_stream.pack);
            venc_stream.pack = XMEDIA_NULL;
        }
    }

    if (param->save_stream == XMEDIA_TRUE) {
        for (i = 0; i < chn_cnt; ++i) {
            if (param->venc_chn[i] < 0) {
                continue;
            }
            if (PT_JPEG != payload_type[i]) {
                fclose(file_ptr[i]);
            }
        }
    }

    return (xmedia_void*)XMEDIA_SUCCESS;
}


static xmedia_s32 sample_vehicle_venc_start_get_stream(xmedia_s32 venc_chn[], xmedia_s32 cnt, sample_vcl_venc_stream_cfg *stream_cfg)
{
    xmedia_u32 i;

    memset(&g_get_rec_param, 0, sizeof(g_get_rec_param));
    g_get_rec_param.getstream_para.thread_start = XMEDIA_TRUE;
    g_get_rec_param.getstream_para.cnt = cnt;
    for(i = 0; i < cnt; i++) {
        g_get_rec_param.getstream_para.venc_chn[i] = venc_chn[i];
    }

    g_get_rec_param.getstream_para.save_jpeg = stream_cfg->save_jpeg;
    g_get_rec_param.getstream_para.save_stream = stream_cfg->save_stream;

    strcpy(g_get_rec_param.getstream_para.save_path, stream_cfg->save_path);

    g_get_rec_param.record_cfg.rec_enable = stream_cfg->record_cfg.rec_enable;
    g_get_rec_param.record_cfg.rec_duration = stream_cfg->record_cfg.rec_duration;

    return pthread_create(&g_venc_pid, 0, sample_vehicle_venc_get_stream_proc, (xmedia_void*)&g_get_rec_param);
}

static xmedia_s32 sample_vehicle_venc_stop_get_stream(void)
{
    if (XMEDIA_TRUE == g_get_rec_param.getstream_para.thread_start) {
        g_get_rec_param.getstream_para.thread_start = XMEDIA_FALSE;

        if (g_venc_pid > 0) {
            pthread_join(g_venc_pid, 0);
        }

        usleep(1000 * 1000);

        SAMPLE_PRT("umount \n");
        umount(SD_DIR);
    }
    return XMEDIA_SUCCESS;
}

static xmedia_void sample_vcl_media_load_pqbin(xmedia_s32 sensor_type, xmedia_s32 vi_pipe, xmedia_s32 vpss_pipe)
{
    xmedia_char pqbin_path[256] = {0};
    sample_vcl_bin_module_info module;

    module.vi.enable = XMEDIA_TRUE;
    module.vi.pipe = vi_pipe;
    module.vpss.enable = XMEDIA_TRUE;
    module.vpss.pipe = vpss_pipe;
    module.mcf.enable = XMEDIA_FALSE;

    SAMPLE_PRT("--------------------load pq bin-----------------\n");
    if ((OMNIVISION_OS08A20_MIPI_2M_30FPS_10BIT == sensor_type) ||
        (OMNIVISION_OS08A20_MIPI_4M_30FPS_10BIT == sensor_type) ||
        (OMNIVISION_OS08A20_MIPI_5M_30FPS_10BIT == sensor_type) ||
        (OMNIVISION_OS08A20_MIPI_8M_30FPS_10BIT == sensor_type)) {
        snprintf(pqbin_path, sizeof(pqbin_path), "./os08a20_linear_isp_vpss.bin");
        sample_vcl_pq_bin_import(&module, pqbin_path);
    } else if ((OMNIVISION_OX03F10_MIPI_1M_10FPS_14BIT_BUILT_IN == sensor_type) ||
               (OMNIVISION_OX03F10_MIPI_3M_60FPS_14BIT_BUILT_IN == sensor_type) ||
               (OMNIVISION_OX03F10_MIPI_3M_60FPS_10BIT == sensor_type)) {
        if (g_use_demo_pq) {
            snprintf(pqbin_path, sizeof(pqbin_path), "./ox03f10_linear_isp_vpss.bin");
            // snprintf(pqbin_path, sizeof(pqbin_path), "/param/ox03f10_linear_isp_vpss.bin");
        } else {
            snprintf(pqbin_path, sizeof(pqbin_path), "./ox03f10_linear_isp_vpss_vehicle.bin");
        }

        sample_vcl_pq_bin_import(&module, pqbin_path);
    } else if (OMNIVISION_OS04A10_MIPI_4M_30FPS_12BIT == sensor_type) {
        snprintf(pqbin_path, sizeof(pqbin_path), "./os04a10_linear_isp_vpss_ainr.bin");
        sample_vcl_pq_bin_import(&module, pqbin_path);
    } else {
        SAMPLE_PRT("this sensor_type[%d] not support pqbin\n", sensor_type);
    }

    return;
}

static xmedia_s32 sample_vcl_media_set_isp_ae_attr(xmedia_s32 isp_pipe)
{
    xmedia_s32 ret;
    xmedia_ae_exposure_attr exposure_attr;

    ret = xmedia_ae_get_exposure_attr(isp_pipe, &exposure_attr);
    CHECK_RET(ret, "xmedia_ae_get_exposure_attr failed!");

    /* 配置anti_flicker, 抗闪, 解决flicker闪烁问题 */
    exposure_attr.auto_attr.anti_flicker.enable = XMEDIA_TRUE;
    exposure_attr.auto_attr.anti_flicker.frequency = 50;
    exposure_attr.auto_attr.anti_flicker.mode = XMEDIA_AE_ANTIFLICKER_NORMAL_MODE;

    ret = xmedia_ae_set_exposure_attr(isp_pipe, &exposure_attr);
    CHECK_RET(ret, "xmedia_ae_set_exposure_attr failed!");

    SAMPLE_PRT("sample_vcl_media_set_isp_ae_attr ok...\n");
    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_set_isp_param(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 i, j;
    sample_isp_param *isp_param = &media_cfg->isp_cfg.isp_param;
    sample_vcl_vpss_cfg *vpss_cfg = &media_cfg->vpss_cfg;
    sample_vcl_bind_cfg *vpss_bind_cfg = NULL;

    for (i = 0; i < ISP_MAX_PIPE_NUM; i++) {
        if (isp_param->isp_info[i].isp_pipe_en == XMEDIA_FALSE) {
            continue;
        }

        for (j = 0; j < VPSS_MAX_PIPE_NUM; j++) {
            vpss_bind_cfg = &vpss_cfg->vpss_bind_cfg[j];
            if (vpss_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
                continue;
            }

            if (vpss_bind_cfg->src_chn.mod_id == MOD_ID_VI && vpss_bind_cfg->dst_chn.mod_id == MOD_ID_VPSS) {
                if (isp_param->pipe[i] == vpss_bind_cfg->src_chn.dev_id) {
                    sample_vcl_media_load_pqbin(isp_param->isp_info[i].sensor_type, isp_param->pipe[i], vpss_bind_cfg->dst_chn.dev_id);
                    break;
                }
            }
        }

        if (media_cfg->link_mode != SERDES_PC_MODE) {
            (xmedia_void)sample_vcl_media_set_isp_ae_attr(isp_param->pipe[i]);
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_set_ldc_attr(sample_vi_config *vi_cfg)
{
    xmedia_s32 i, j;
    xmedia_s32 ret;
    xmedia_video_ldc_attr vi_ldc_attr = { 0 };

    g_use_demo_pq = XMEDIA_FALSE;

    vi_ldc_attr.enable = XMEDIA_TRUE;
    vi_ldc_attr.version = XMEDIA_VIDEO_LDC_V2;
    vi_ldc_attr.ldcv2_attr.focal_len_x = 41384;
    vi_ldc_attr.ldcv2_attr.focal_len_y = 40719;
    vi_ldc_attr.ldcv2_attr.coor_shift_x = 29530;
    vi_ldc_attr.ldcv2_attr.coor_shift_y = 28149;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[0] = -50498;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[1] = 22038;
    vi_ldc_attr.ldcv2_attr.src_calibration_ratio[2] = -4363;

    for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
        if (vi_cfg->pipe_info[i].pipe_en == XMEDIA_FALSE) {
            continue;
        }

        if (vi_cfg->pipe_info[i].pipe_config.gdc_en == XMEDIA_FALSE) {
            continue;
        }

        for (j = 0; j < VI_MAX_PHY_CHN_NUM; j++) {
            if (vi_cfg->pipe_info[i].chn_info[j].chn_en == XMEDIA_FALSE) {
                continue;
            }

            g_use_demo_pq = XMEDIA_TRUE;
            ret = xmedia_vi_set_chn_ldc_attr(vi_cfg->pipe_info[i].pipe_no, vi_cfg->pipe_info[i].chn_info[j].chn_no, &vi_ldc_attr);
            CHECK_RET(ret, "xmedia_vi_set_chn_ldc_attr failed!");
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_sys_bind(sample_vcl_bind_cfg *bind_cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_chn_info *src_chn = &bind_cfg->src_chn;
    xmedia_chn_info *dst_chn = &bind_cfg->dst_chn;

    if (src_chn->mod_id == MOD_ID_VI && dst_chn->mod_id == MOD_ID_VPSS) {
        ret = sample_comm_sys_vi_bind_vpss(src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vi(dev%d:chn%d) bind vpss(dev%d:chn%d) failed !\n",
                src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
            return ret;
        }
    } else if (src_chn->mod_id == MOD_ID_VPSS && dst_chn->mod_id == MOD_ID_VO) {
        ret = sample_comm_sys_vpss_bind_vo(src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss(dev%d:chn%d) bind vo(dev%d:chn%d) failed !\n",
                src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
            return ret;
        }
    } else if (src_chn->mod_id == MOD_ID_VPSS && dst_chn->mod_id == MOD_ID_VENC) {
        ret = sample_comm_sys_vpss_bind_venc(src_chn->dev_id, src_chn->chn_id, dst_chn->chn_id);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss(dev%d:chn%d) bind venc(dev%d:chn%d) failed !\n",
                src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
            return ret;
        }
    } else if (src_chn->mod_id == MOD_ID_VO && dst_chn->mod_id == MOD_ID_VENC) {
        ret = sample_comm_vo_bind_venc(src_chn->dev_id, dst_chn->chn_id);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo(dev%d:chn%d) bind venc(dev%d:chn%d) failed !\n",
                src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
            return ret;
        }
    } else if (src_chn->mod_id == MOD_ID_VDEC && dst_chn->mod_id == MOD_ID_VPSS) {
        ret = sample_comm_sys_vdec_bind_vpss(src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vdec(dev%d:chn%d) bind vpss(dev%d:chn%d) failed !\n",
                src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
            return ret;
        }
    }

    return ret;
}

static xmedia_void sample_vcl_sys_unbind(sample_vcl_bind_cfg *bind_cfg)
{
    xmedia_chn_info *src_chn = &bind_cfg->src_chn;
    xmedia_chn_info *dst_chn = &bind_cfg->dst_chn;

    if (src_chn->mod_id == MOD_ID_VI && dst_chn->mod_id == MOD_ID_VPSS) {
        sample_comm_sys_vi_unbind_vpss(src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
    } else if (src_chn->mod_id == MOD_ID_VPSS && dst_chn->mod_id == MOD_ID_VO) {
        sample_comm_sys_vpss_unbind_vo(src_chn->dev_id, src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
    } else if (src_chn->mod_id == MOD_ID_VPSS && dst_chn->mod_id == MOD_ID_VENC) {
        sample_comm_sys_vpss_unbind_venc(src_chn->dev_id, src_chn->chn_id, dst_chn->chn_id);
    } else if (src_chn->mod_id == MOD_ID_VO && dst_chn->mod_id == MOD_ID_VENC) {
        sample_comm_vo_unbind_venc(src_chn->dev_id, dst_chn->chn_id);
    } else if (src_chn->mod_id == MOD_ID_VDEC && dst_chn->mod_id == MOD_ID_VPSS) {
        sample_comm_sys_vdec_unbind_vpss(src_chn->chn_id, dst_chn->dev_id, dst_chn->chn_id);
    }

    return;
}

static xmedia_s32 sample_vcl_media_venc_check(xmedia_s32 venc_chn, sample_vcl_media_cfg *media_cfg, xmedia_video_size *venc_size)
{
    xmedia_s32 i, j;
    xmedia_chn_info src_chn_info;
    xmedia_video_size src_size = {0};
    sample_vcl_bind_cfg *venc_bind_cfg = XMEDIA_NULL;
    sample_vcl_vo_dev_cfg *vo_dev_cfg = XMEDIA_NULL;
    sample_vcl_vpss_cfg *vpss_cfg = XMEDIA_NULL;
    vpss_chn_info *vpss_chn_info = XMEDIA_NULL;
    sample_vcl_venc_cfg *venc_cfg =  &media_cfg->venc_cfg;

    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        venc_bind_cfg = &venc_cfg->venc_bind_cfg[i];
        if (venc_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
            continue;
        }

        if (venc_bind_cfg->dst_chn.chn_id == venc_chn) {
            memcpy(&src_chn_info, &venc_bind_cfg->src_chn, sizeof(src_chn_info));
            break;
        }
    }

    if (i == VENC_MAX_CHN_NUM) {
        SAMPLE_PRT("not find venc chn(%d) bind info, just use default size\n", venc_chn);
        return XMEDIA_FAILURE;
    }

    if (src_chn_info.mod_id == MOD_ID_VO) {
        for (i = 0; i < VO_MAX_DEV_NUM; i++) {
            vo_dev_cfg = &media_cfg->vo_dev_cfg[i];
            if (vo_dev_cfg->vo_en == XMEDIA_FALSE || vo_dev_cfg->vo_dev != src_chn_info.dev_id) {
                continue;
            }

            memcpy(&src_size, &vo_dev_cfg->vo_config.layer_config.img_size, sizeof(src_size));
            break;
        }
    } else if (src_chn_info.mod_id == MOD_ID_VPSS) {
        vpss_cfg = &media_cfg->vpss_cfg;
        for (i = 0; i < VPSS_MAX_PIPE_NUM; i++) {
            if (vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_en == XMEDIA_FALSE ||
                vpss_cfg->vpss_main_cfg.pipe_info[i].pipe_no != src_chn_info.dev_id) {
                continue;
            }

            for (j = 0; j < VPSS_MAX_PHY_OCHN_NUM; j++) {
                vpss_chn_info = &vpss_cfg->vpss_main_cfg.pipe_info[i].chn_info[j];
                if (vpss_chn_info->chn_en == XMEDIA_FALSE || vpss_chn_info->chn_no != src_chn_info.chn_id) {
                    continue;
                }

                memcpy(&src_size, &vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j], sizeof(src_size));
            }
        }
    }

    if (src_size.width == 0 || src_size.height == 0) {
        SAMPLE_PRT("not find pre mode video size, just use default size[%d %d]\n", venc_size->width, venc_size->height);
        return XMEDIA_SUCCESS;
    }

    if (src_size.width < venc_size->width || src_size.height < venc_size->height) {
        SAMPLE_PRT(" [warning] venc size(%u, %u) is bigger than src size (%u, %u), use src video size now!\n",
                   venc_size->width, venc_size->height, src_size.width, src_size.height);
        venc_size->width  = src_size.width;
        venc_size->height = src_size.height;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_venc_set_vui_param(xmedia_handle venc_chnhdl, xmedia_payload_type payload_type, xmedia_u32 frame_rate)
{
    xmedia_s32 ret;
    xmedia_venc_h264_vui h264_vui;
    xmedia_venc_h265_vui h265_vui;

    if (PT_H264 == payload_type) {
        ret = xmedia_venc_get_h264_vui(venc_chnhdl, &h264_vui);
        CHECK_RET(ret, "xmedia_venc_get_h264_vui failed!");

        h264_vui.vui_time_info.timing_info_present_flag = 1;
        h264_vui.vui_time_info.time_scale = 2 * frame_rate;
        ret = xmedia_venc_set_h264_vui(venc_chnhdl, &h264_vui);
        CHECK_RET(ret, "xmedia_venc_set_h264_vui failed!");
    } else if (PT_H265 == payload_type) {
        ret = xmedia_venc_get_h265_vui(venc_chnhdl, &h265_vui);
        CHECK_RET(ret, "xmedia_venc_get_h265_vui failed!");

        h265_vui.vui_time_info.timing_info_present_flag = 1;
        h265_vui.vui_time_info.time_scale = frame_rate;
        ret = xmedia_venc_set_h265_vui(venc_chnhdl, &h265_vui);
        CHECK_RET(ret, "xmedia_venc_set_h265_vui failed!");
    } else {
        SAMPLE_PRT("media venc[%d] payload_type[%d] not support vui!\n", venc_chnhdl, payload_type);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_venc_start(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    xmedia_s32 venc_cnt;
    xmedia_s32 venc_chn[VENC_MAX_CHN_NUM];
    sample_vcl_venc_cfg *venc_cfg = NULL;
    sample_vcl_bind_cfg *venc_bind_cfg = NULL;
    xmedia_payload_type payload_type[VENC_MAX_CHN_NUM] = { 0 };
    venc_cfg = &media_cfg->venc_cfg;

    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        if (venc_cfg->venc_config.chn_info[i].venc_en == XMEDIA_FALSE) {
            continue;
        }

        ret = sample_vcl_media_venc_check(venc_cfg->venc_config.chn_info[i].venc_chn, media_cfg, &venc_cfg->venc_size[i]);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("sample vcl media venc check failed !\n");
            return XMEDIA_FAILURE;
        }

        sample_comm_venc_get_default_chn_info(venc_cfg->venc_size[i], venc_cfg->framerate, &venc_cfg->venc_config.chn_info[i]);
    }

    ret = sample_comm_venc_start(&venc_cfg->venc_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("venc start failed !\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0, venc_cnt = 0; i < VENC_MAX_CHN_NUM; i++) {
        venc_bind_cfg = &venc_cfg->venc_bind_cfg[i];
        if (venc_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
            continue;
        }

        ret = sample_vcl_sys_bind(venc_bind_cfg);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc bind failed !\n");
            goto venc_start_exit;
        }

        ret = sample_vcl_media_venc_set_vui_param(venc_cfg->venc_config.chn_info[i].venc_chn,venc_cfg->venc_config.chn_info[i].payload_type,venc_cfg->framerate);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc set vui failed !\n");
            goto venc_bind_exit;
        }

        venc_chn[venc_cnt] = venc_bind_cfg->dst_chn.chn_id;
        payload_type[venc_cnt] = venc_cfg->venc_config.chn_info[venc_cnt].payload_type;
        venc_cnt++;
    }

    if (venc_cnt > 0) {
        if (venc_cfg->stream_cfg.live_enable == XMEDIA_TRUE) {
            app_liveserver_init();
            app_liveserver_start(venc_cfg->venc_size, venc_cnt, venc_cfg->framerate,payload_type);
        } else if (venc_cfg->stream_cfg.private_udp_enable == XMEDIA_TRUE) {
            sample_comm_socket_lowdelay_send_init();
        }

        if (venc_cfg->stream_cfg.record_cfg.rec_enable) {
            ret = sample_vehicle_venc_start_get_stream(venc_chn, venc_cnt, &venc_cfg->stream_cfg);
        } else {
            ret = sample_comm_venc_start_get_stream(venc_chn, venc_cnt, venc_cfg->stream_cfg.save_stream,
                venc_cfg->stream_cfg.save_jpeg, venc_cfg->stream_cfg.save_path);
        }
        
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("venc start get stream failed !\n");
            goto venc_bind_exit;
        }
    }

    return XMEDIA_SUCCESS;

venc_bind_exit:
    if (venc_cfg->stream_cfg.live_enable == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
    } else if (venc_cfg->stream_cfg.private_udp_enable == XMEDIA_TRUE) {
        sample_comm_socket_lowdelay_send_deinit();
    }

    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        venc_bind_cfg = &venc_cfg->venc_bind_cfg[i];
        if (venc_bind_cfg->bind_cfg_en) {
            sample_vcl_sys_unbind(venc_bind_cfg);
        }
    }

venc_start_exit:
    sample_comm_venc_stop(&venc_cfg->venc_config);

    return XMEDIA_FAILURE;
}

static xmedia_s32 sample_vcl_media_venc_stop(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 i;
    sample_vcl_venc_cfg *venc_cfg = NULL;
    sample_vcl_bind_cfg *venc_bind_cfg = NULL;

    venc_cfg = &media_cfg->venc_cfg;

    if (venc_cfg->stream_cfg.live_enable == XMEDIA_TRUE) {
        app_liveserver_stop();
        app_liveserver_deinit();
    } else if (venc_cfg->stream_cfg.private_udp_enable == XMEDIA_TRUE) {
        sample_comm_socket_lowdelay_send_deinit();
    }

    if (venc_cfg->stream_cfg.record_cfg.rec_enable) {
        sample_vehicle_venc_stop_get_stream();
    } else {
        sample_comm_venc_stop_get_stream();
    }

    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        venc_bind_cfg = &venc_cfg->venc_bind_cfg[i];
        if (venc_bind_cfg->bind_cfg_en) {
            sample_vcl_sys_unbind(venc_bind_cfg);
        }
    }

    sample_comm_venc_stop(&venc_cfg->venc_config);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_vo_start(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 i, j;
    sample_vcl_vo_dev_cfg *vo_dev_cfg = NULL;
    sample_vcl_vo_chn_cfg *vo_chn_cfg = NULL;
    sample_vcl_bind_cfg *vo_bind_cfg = NULL;

    // vo start
    for (i = 0; i < VO_MAX_DEV_NUM; i++) {
        vo_dev_cfg = &media_cfg->vo_dev_cfg[i];
        if (vo_dev_cfg->vo_en == XMEDIA_FALSE) {
            continue;
        }

        vo_chn_cfg = &vo_dev_cfg->vo_chn_cfg;
        ret = sample_comm_vo_start(vo_dev_cfg->vo_dev, vo_dev_cfg->vo_layer, vo_chn_cfg->vo_chn,
                                   vo_chn_cfg->vo_chn_num, XMEDIA_TRUE, &vo_dev_cfg->vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vo start failed !\n");
            return XMEDIA_FAILURE;
        }

        for (j = 0; j < VO_MAX_CHN_NUM; j++) {
            vo_bind_cfg = &vo_chn_cfg->vo_bind_cfg[j];
            if (vo_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
                continue;
            }

            ret = sample_vcl_sys_bind(vo_bind_cfg);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("vo bind vpss failed !\n");
                goto vo_start_exit;
            }
        }
    }

    return XMEDIA_SUCCESS;

vo_start_exit:
    sample_comm_vo_stop(vo_dev_cfg->vo_dev, vo_dev_cfg->vo_layer, vo_chn_cfg->vo_chn, vo_chn_cfg->vo_chn_num);

    return XMEDIA_FAILURE;
}

static xmedia_s32 sample_vcl_media_vo_stop(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 i, j;
    sample_vcl_vo_dev_cfg *vo_dev_cfg = NULL;
    sample_vcl_vo_chn_cfg *vo_chn_cfg = NULL;
    sample_vcl_bind_cfg *vo_bind_cfg = NULL;

    for (i = 0; i < VO_MAX_DEV_NUM; i++) {
        vo_dev_cfg = &media_cfg->vo_dev_cfg[i];
        if (vo_dev_cfg->vo_en == XMEDIA_FALSE) {
            continue;
        }

        vo_chn_cfg = &vo_dev_cfg->vo_chn_cfg;
        for (j = 0; j < VO_MAX_CHN_NUM; j++) {
            vo_bind_cfg = &vo_chn_cfg->vo_bind_cfg[j];
            if (vo_bind_cfg->bind_cfg_en) {
                sample_vcl_sys_unbind(vo_bind_cfg);
            }
        }

        sample_comm_vo_stop(vo_dev_cfg->vo_dev, vo_dev_cfg->vo_layer, vo_chn_cfg->vo_chn, vo_chn_cfg->vo_chn_num);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_media_vdec_start(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    xmedia_u32 i;
    sample_vcl_vdec_cfg *vdec_cfg = &media_cfg->vdec_cfg;
    const xmedia_u32 chn_num = vdec_cfg->vdec_chn_num;
    xmedia_u32 buf_size = 0;
    xmedia_u32 width = vdec_cfg->dec_width;
    xmedia_u32 height = vdec_cfg->dec_height;
    xmedia_vdec_send_mode send_mode = vdec_cfg->send_mode;
    xmedia_payload_type vdec_type = vdec_cfg->vdec_type;
    xmedia_video_compress_mode compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    sample_vdec_attr vdec_attr[VDEC_MAX_CHN_NUM] = {0};

    if (vdec_cfg->compress_en) {
        compress_mode = XMEDIA_VIDEO_COMPRESS_MODE_TILE;
    }

    for (i = 0; i < chn_num; i++) {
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
        vdec_attr[i].chn_attr.userdata_attr.enable = XMEDIA_FALSE;
        vdec_attr[i].chn_attr.userdata_attr.max_userdata_size = 1024;
    }

    ret = sample_comm_vdec_start(chn_num, vdec_attr);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vdec start failed!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vcl_media_vdec_stop(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 vdec_chn_num = media_cfg->vdec_cfg.vdec_chn_num;

    sample_comm_vdec_stop(vdec_chn_num);

    return;
}

static xmedia_s32 sample_vcl_media_vpss_start(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 i, j;
    sample_comm_video_param *video_param = NULL;
    sample_vcl_vpss_cfg *vpss_cfg = NULL;
    vpss_pipe_info *pipe_info = NULL;
    vpss_chn_info *chn_info = NULL;
    sample_vcl_bind_cfg *vpss_bind_cfg = NULL;

    video_param = &media_cfg->vi_cfg.video_param;
    vpss_cfg = &media_cfg->vpss_cfg;

    for (i = 0; i < VPSS_MAX_PIPE_NUM; i++) {
        pipe_info = &vpss_cfg->vpss_main_cfg.pipe_info[i];
        if (pipe_info->pipe_en == XMEDIA_FALSE) {
            continue;
        }

        ret = sample_comm_vpss_get_default_pipe_cfg(&pipe_info->pipe_config, vpss_cfg->vpss_sup_cfg[i].pic_size, video_param);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get default pipe cfg failed !\n");
            return XMEDIA_FAILURE;
        }

        for (j = 0; j < VPSS_MAX_PHY_OCHN_NUM; j++) {
            chn_info = &pipe_info->chn_info[j];
            if (chn_info->chn_en == XMEDIA_FALSE) {
                continue;
            }

            ret = sample_comm_vpss_get_default_ochn_cfg(&chn_info->chn_config, vpss_cfg->vpss_sup_cfg[i].vpss_ochn_size[j], video_param);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("get default pipe cfg failed !\n");
                return XMEDIA_FAILURE;
            }

            if (media_cfg->vdec_cfg.send_mode == XMEDIA_VDEC_SEND_MODE_FRAME) {
                chn_info->chn_config.mode = XMEDIA_VPSS_OCHN_MODE_AUTO;
            }
        }
    }

    ret = sample_comm_vpss_start(&vpss_cfg->vpss_main_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vpss start failed !\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < VPSS_MAX_PIPE_NUM; i++) {
        vpss_bind_cfg = &vpss_cfg->vpss_bind_cfg[i];
        if (vpss_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
            continue;
        }

        ret = sample_vcl_sys_bind(vpss_bind_cfg);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("vpss bind vi failed !\n");
            goto vpss_start_exit;
        }
    }

    return XMEDIA_SUCCESS;

vpss_start_exit:
    sample_comm_vpss_stop(&vpss_cfg->vpss_main_cfg);

    return XMEDIA_FAILURE;
}

static xmedia_s32 sample_vcl_media_vpss_stop(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 i;
    sample_vcl_bind_cfg *vpss_bind_cfg = NULL;

    for (i = 0; i < VPSS_MAX_PIPE_NUM; i++) {
        vpss_bind_cfg = &media_cfg->vpss_cfg.vpss_bind_cfg[i];
        if (vpss_bind_cfg->bind_cfg_en) {
            sample_vcl_sys_unbind(vpss_bind_cfg);
        }
    }

    sample_comm_vpss_stop(&media_cfg->vpss_cfg.vpss_main_cfg);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_vcap_start(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    sample_isp_param *isp_param = NULL;
    sample_vi_config *vi_config = NULL;
    sample_comm_video_param *video_param = NULL;
    sample_vcl_serdes_cfg *serdes_cfg = NULL;

    isp_param = &media_cfg->isp_cfg.isp_param;
    vi_config = &media_cfg->vi_cfg.vi_config;
    video_param = &media_cfg->vi_cfg.video_param;
    serdes_cfg = &media_cfg->serdes_cfg;

    // vi start
    ret = sample_comm_vi_start(vi_config, video_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start vi failed!\n");
        return XMEDIA_FAILURE;
    }

    ret = sample_vcl_media_set_ldc_attr(vi_config);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_vcl_media_set_ldc_attr failed!\n");
        goto vi_start_exit;
    }

    // init serdes
    if (media_cfg->link_mode == SERDES_MODE) {
        ret = s100_d100_init(serdes_cfg);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("s100_d100_init failed!\n");
            goto vi_start_exit;
        }
    }

    // isp start
    ret = sample_comm_isp_start(isp_param);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("start isp failed!\n");
        goto d100_init_exit;
    }

    return XMEDIA_SUCCESS;

d100_init_exit:
    sample_comm_isp_stop(isp_param);

vi_start_exit:
    sample_comm_vi_stop(vi_config);

    if (media_cfg->link_mode == SERDES_MODE) {
        s100_d100_deinit();
    }

    return XMEDIA_FAILURE;
}

static xmedia_s32 sample_vcl_media_vcap_stop(sample_vcl_media_cfg *media_cfg)
{
    sample_isp_param *isp_param = NULL;
    sample_vi_config *vi_config = NULL;

    isp_param = &media_cfg->isp_cfg.isp_param;
    vi_config = &media_cfg->vi_cfg.vi_config;

    sample_comm_isp_stop(isp_param);

    sample_comm_vi_stop(vi_config);

    if (media_cfg->link_mode == SERDES_MODE) {
        s100_d100_deinit();
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_get_rect_cfg(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 ret;
    xmedia_s32 i, j;
    xmedia_u32 vpss_pipe;
    xmedia_u32 vpss_chn;
    xmedia_u32 width_usr = 0, height_usr = 0;
    sample_vcl_vo_dev_cfg *vo_dev_cfg = NULL;
    sample_vcl_bind_cfg *vo_bind_cfg = NULL;
    sample_vcl_vpss_cfg *vpss_cfg = NULL;
    xmedia_vo_partition_mode vo_part_mode_user;

    vpss_cfg = &media_cfg->vpss_cfg;

    /* get vo config param */
    for (i = 0; i < VO_MAX_DEV_NUM; i++) {
        vo_dev_cfg = &media_cfg->vo_dev_cfg[i];
        if (vo_dev_cfg->vo_en == XMEDIA_FALSE) {
            continue;
        }

        width_usr = vo_dev_cfg->vo_config.layer_config.img_size.width;
        height_usr = vo_dev_cfg->vo_config.layer_config.img_size.height;
        vo_part_mode_user = vo_dev_cfg->vo_config.layer_config.part_mode;

        ret = sample_comm_vo_get_default_config(vo_dev_cfg->vo_input, &vo_dev_cfg->vo_config);
        if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("get vo default config failed !\n");
            return XMEDIA_FAILURE;
        }

        vo_dev_cfg->vo_config.layer_config.part_mode = vo_part_mode_user;

        if (0 != vo_dev_cfg->framerate) {
            vo_dev_cfg->vo_config.dev_config.user_sync_config.frame_rate = vo_dev_cfg->framerate;
        }

        // set virtual vo size by user
        if ((i == 2 || i == 3) && width_usr && height_usr) {
            vo_dev_cfg->vo_config.layer_config.img_size.width = width_usr;
            vo_dev_cfg->vo_config.layer_config.img_size.height = height_usr;
            vo_dev_cfg->vo_config.dev_config.user_sync_config.timing_info.hact = width_usr;
            vo_dev_cfg->vo_config.dev_config.user_sync_config.timing_info.vact = height_usr;
        }

        if (vo_dev_cfg->callback) {
            vo_dev_cfg->callback(&vo_dev_cfg->vo_config);
        }

        /* 虚拟vo不重新配置对应宽高 */
        for (j = 0; j < VO_MAX_CHN_NUM && i != 2 && i != 3; j++) {
            vo_bind_cfg = &vo_dev_cfg->vo_chn_cfg.vo_bind_cfg[j];
            if (vo_bind_cfg->bind_cfg_en == XMEDIA_FALSE) {
                continue;
            }

            /* 调整vo的输出宽高和vpss一致，vo可使用直通模式，不经过vgs */
            if (vo_dev_cfg->vo_config.layer_config.part_mode == XMEDIA_VO_PARTITION_MODE_MULTI &&
                vo_bind_cfg->src_chn.mod_id == MOD_ID_VPSS && vo_bind_cfg->dst_chn.mod_id == MOD_ID_VO) {
                vpss_pipe = vo_bind_cfg->src_chn.dev_id;
                vpss_chn = vo_bind_cfg->src_chn.chn_id;
                vpss_cfg->vpss_sup_cfg[vpss_pipe].vpss_ochn_size[vpss_chn].width = vo_dev_cfg->vo_config.chn_attr[j].out_rect.width;
                vpss_cfg->vpss_sup_cfg[vpss_pipe].vpss_ochn_size[vpss_chn].height = vo_dev_cfg->vo_config.chn_attr[j].out_rect.height;
            }
        }

        SAMPLE_PRT(" vo dev[%d] img_size(%u, %u)\n", i, vo_dev_cfg->vo_config.layer_config.img_size.width, vo_dev_cfg->vo_config.layer_config.img_size.height);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_media_get_sys_config(xmedia_s32 sensor_num, vi_sensor_info *sensor_info, sample_vcl_media_cfg *media_cfg, sample_sys_config *sys_config)
{
    xmedia_s32 i;
    xmedia_s32 blk_size = 0;
    xmedia_video_size pic_size = {0};
    sample_comm_video_param *video_param = &media_cfg->vi_cfg.video_param;

    if (0 == sensor_num) {
        SAMPLE_PRT("sensor num[%d] is ill!\n", sensor_num);
        return XMEDIA_FAILURE;
    }

    /* sys config */
    switch (media_cfg->work_mode) {
        case WORK_MODE_OFFLINE_OFFLINE:
            for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
                sys_config->sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
                sys_config->sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
                sys_config->sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
            }

            break;

        case WORK_MODE_OFFLINE_ONLINE:
            for (i = 0; i < VI_MAX_PIPE_NUM; i++) {
                sys_config->sys_conf.pipe_mode[i].vicap_viproc_mode = XMEDIA_WORK_MODE_OFFLINE;
                sys_config->sys_conf.pipe_mode[i].viproc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
                sys_config->sys_conf.pipe_mode[i].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
            }

            break;

        case WORK_MODE_ONLINE_OFFLINE:
            sys_config->sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;
            sys_config->sys_conf.pipe_mode[0].viproc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;
            sys_config->sys_conf.pipe_mode[0].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

            break;

        case WORK_MODE_ONLINE_ONLINE:
            sys_config->sys_conf.pipe_mode[0].vicap_viproc_mode = XMEDIA_WORK_MODE_ONLINE;
            sys_config->sys_conf.pipe_mode[0].viproc_vpss_mode = XMEDIA_WORK_MODE_ONLINE;
            sys_config->sys_conf.pipe_mode[0].gdc_vpss_mode = XMEDIA_WORK_MODE_OFFLINE;

            break;

        default:
            SAMPLE_PRT("work_mode[%d] is ill!\n", media_cfg->work_mode);
            return XMEDIA_FAILURE;
    }

    /* configure vb */
    sys_config->vb_conf.supplement_config = XMEDIA_VB_SUPPLEMENT_ISP_INFO_ENABLE | XMEDIA_VB_SUPPLEMENT_VDEC_INFO_ENABLE;
    sys_config->vb_conf.max_pool_cnt = 25;

    pic_size.width  = ALIGN_UP(sensor_info->width, 16);
    pic_size.height = ALIGN_UP(sensor_info->height, 16);
    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, sensor_info->pixel_format,
                                               sensor_info->bit_width, video_param->compress_mode);
    sys_config->vb_conf.common_pool[0].block_size = blk_size;
    sys_config->vb_conf.common_pool[0].block_cnt = 8 * sensor_num;

    blk_size = sample_comm_sys_get_buffer_size(pic_size, video_param->video_fmt, video_param->pixel_fmt,
                                               video_param->data_width, video_param->compress_mode);
    sys_config->vb_conf.common_pool[1].block_size = blk_size;
    sys_config->vb_conf.common_pool[1].block_cnt = 12 * sensor_num;

    if (media_cfg->isp_cfg.isp_param.ainr_open == XMEDIA_TRUE){
        /* ainr vcap pipe目前仅支持raw 12bit */
        blk_size = sample_comm_sys_get_ainr_buffer_size(&pic_size, video_param->video_fmt, sensor_info->pixel_format,
                                                         XMEDIA_VIDEO_DATA_WIDTH_12, video_param->compress_mode,
                                                         XMEDIA_VB_AINR_DIRECTION_INPUT);

        sys_config->vb_conf.common_pool[2].block_size = blk_size;
        sys_config->vb_conf.common_pool[2].block_cnt = 3;

        blk_size = sample_comm_sys_get_ainr_buffer_size(&pic_size, video_param->video_fmt, sensor_info->pixel_format,
                                                         XMEDIA_VIDEO_DATA_WIDTH_12, video_param->compress_mode,
                                                         XMEDIA_VB_AINR_DIRECTION_OUTPUT);
        sys_config->vb_conf.common_pool[3].block_size = blk_size;
        sys_config->vb_conf.common_pool[3].block_cnt = 2;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_media_sys_start(sample_vcl_media_cfg *media_cfg)
{
    CHECK_NULL_PTR(media_cfg);

    xmedia_s32 ret;

    ret = sample_vcl_media_get_rect_cfg(media_cfg);
    CHECK_RET(ret, "sample vcl media get rect cfg failed!");

    ret = sample_vcl_media_vcap_start(media_cfg);
    CHECK_RET(ret, "sample vcl media vcap start failed!");
    
    ret = sample_vcl_media_vpss_start(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample vcl media vpss start failed!\n");
        goto vcap_start_exit;
    }

    (xmedia_void)sample_vcl_media_set_isp_param(media_cfg);

    ret = sample_vcl_media_vo_start(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample vcl media vo start failed!\n");
        goto vpss_start_exit;
    }

    ret = sample_vcl_media_venc_start(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample vcl media venc start failed!\n");
        goto vo_start_exit;
    }

    return XMEDIA_SUCCESS;

vo_start_exit:
    (xmedia_void)sample_vcl_media_vo_stop(media_cfg);

vpss_start_exit:
    (xmedia_void)sample_vcl_media_vpss_stop(media_cfg);

vcap_start_exit:
    (xmedia_void)sample_vcl_media_vcap_stop(media_cfg);

    return ret;
}

xmedia_void sample_vcl_media_sys_stop(sample_vcl_media_cfg *media_cfg)
{
    CHECK_NULL_PTR_VOID(media_cfg);

    (xmedia_void)sample_vcl_media_venc_stop(media_cfg);

    (xmedia_void)sample_vcl_media_vo_stop(media_cfg);

    (xmedia_void)sample_vcl_media_vpss_stop(media_cfg);

    (xmedia_void)sample_vcl_media_vcap_stop(media_cfg);

    return;
}

xmedia_s32 sample_vcl_media_playback_start(sample_vcl_media_cfg *media_cfg)
{
    CHECK_NULL_PTR(media_cfg);

    xmedia_s32 ret;

    ret = sample_vcl_media_get_rect_cfg(media_cfg);
    CHECK_RET(ret, "sample vcl media get rect cfg failed!");

    ret = sample_vcl_media_vdec_start(media_cfg);
    CHECK_RET(ret, "sample vcl media vdec start failed!");

    ret = sample_vcl_media_vpss_start(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample vcl media vpss start failed!\n");
        goto vdec_start_exit;
    }

    ret = sample_vcl_media_vo_start(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample vcl media vo start failed!\n");
        goto vpss_start_exit;
    }

    return XMEDIA_SUCCESS;

vpss_start_exit:
    (xmedia_void)sample_vcl_media_vpss_stop(media_cfg);

vdec_start_exit:
    (xmedia_void)sample_vcl_media_vdec_stop(media_cfg);

    return ret;
}

xmedia_void sample_vcl_media_playback_stop(sample_vcl_media_cfg *media_cfg)
{
    CHECK_NULL_PTR_VOID(media_cfg);

    (xmedia_void)sample_vcl_media_vo_stop(media_cfg);

    (xmedia_void)sample_vcl_media_vpss_stop(media_cfg);

    (xmedia_void)sample_vcl_media_vcap_stop(media_cfg);

    return;
}

xmedia_s32 sample_vcl_media_sys_init(xmedia_s32 sensor_num, vi_sensor_info *sensor_info, sample_vcl_media_cfg *media_cfg)
{
    CHECK_NULL_PTR(sensor_info);
    CHECK_NULL_PTR(media_cfg);

    xmedia_s32 ret = 0;
    sample_sys_config sys_config = {0};

    ret = sample_vcl_media_get_sys_config(sensor_num, sensor_info, media_cfg, &sys_config);
    CHECK_RET(ret, "get sys config");

    ret = sample_comm_sys_init(&sys_config);
    CHECK_RET(ret, "sys init");

    ret = sample_comm_region_init();
    CHECK_RET(ret, "region init");

    ret = sample_comm_isp_init(&media_cfg->isp_cfg.isp_param, &media_cfg->vi_cfg.vi_config);
    CHECK_RET(ret, "isp init");

    if (media_cfg->isp_cfg.isp_param.ainr_open == XMEDIA_TRUE) {
        ret = sample_comm_isp_ainr_init(&media_cfg->isp_cfg.isp_param, &media_cfg->vi_cfg.vi_config);
	    CHECK_RET(ret, "isp ainr init");
    }

    ret = sample_comm_vgs_init();
    CHECK_RET(ret, "vgs init");

    ret = sample_comm_vi_init();
    CHECK_RET(ret, "vi init");

    ret = sample_comm_vpss_init();
    CHECK_RET(ret, "vpss init");

    ret = sample_comm_mcf_init();
    CHECK_RET(ret, "mcf init");

    ret = sample_comm_vo_init();
    CHECK_RET(ret, "vo init");

    ret = sample_comm_venc_init();
    CHECK_RET(ret, "venc init");

    ret = sample_comm_vdec_init();
    CHECK_RET(ret, "vdec init");

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vcl_media_sys_exit(sample_vcl_media_cfg *media_cfg)
{
    (xmedia_void)sample_comm_vdec_exit();

    (xmedia_void)sample_comm_venc_exit();

    (xmedia_void)sample_comm_vo_exit();

    (xmedia_void)sample_comm_mcf_exit();

    (xmedia_void)sample_comm_vpss_exit();

    (xmedia_void)sample_comm_vi_exit();

    (xmedia_void)sample_comm_vgs_exit();

    if (media_cfg->isp_cfg.isp_param.ainr_open == XMEDIA_TRUE) {
        (xmedia_void)sample_comm_isp_ainr_exit(&media_cfg->isp_cfg.isp_param);
    }

    (xmedia_void)sample_comm_isp_exit(&media_cfg->isp_cfg.isp_param);

    (xmedia_void)sample_comm_region_exit();

    (xmedia_void)sample_comm_sys_exit();

    return;
}

xmedia_s32 sample_vcl_media_sys_set_reg(xmedia_u32 addr, xmedia_u32 value)
{
    xmedia_u32 *vir_addr = XMEDIA_NULL;

    vir_addr = sample_vcl_media_sys_memmap(addr, sizeof(value));
    if (XMEDIA_NULL == vir_addr) {
        SAMPLE_PRT("media sys set reg error\n");
        return XMEDIA_FAILURE;
    }

    *vir_addr = value;

    (xmedia_void)sample_vcl_media_sys_memunmap(vir_addr, sizeof(value));

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_media_sys_get_reg(xmedia_u32 addr, xmedia_u32 *value)
{
    xmedia_u32 *vir_addr;

    vir_addr = sample_vcl_media_sys_memmap(addr, sizeof(*value));
    if (XMEDIA_NULL == vir_addr) {
        SAMPLE_PRT("media sys get reg error\n");
        return XMEDIA_FAILURE;
    }

    *value = *vir_addr;

    (xmedia_void)sample_vcl_media_sys_memunmap(vir_addr, sizeof(*value));

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_media_sys_memopen(xmedia_void)
{
    if (g_mem_dev <= 0) {
        g_mem_dev = open ("/dev/mem", O_CREAT | O_RDWR | O_SYNC);
        if (g_mem_dev <= 0) {
            SAMPLE_PRT("media sys memopen[%s] error\n", "/dev/mem");
            return XMEDIA_FAILURE;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_void sample_vcl_media_sys_memclose(xmedia_void)
{
    if (g_mem_dev > 0) {
        close(g_mem_dev);
        g_mem_dev = 0;
    }

    return;
}
