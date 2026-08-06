#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <semaphore.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <errno.h>

#include "aov_media.h"
#include "media_comm.h"
#include "periph_comm.h"

#define LAYER_NUM_FOUR 4
#define VENC_STR_BUF_DEFAULT_MAX_FRAME_COUNT     50
#define SDCARD_MOUNT_PATH  "/mnt"

#define SDCARD_DEVICE0 "10010000.sdhci"
#define SDCARD_DEVICE1 "10020000.sdhci"
#define SDCARD_DEVICE2 "11940000.sdhci"
#define SDCARD_BIND_DONE_BASE "bind@/devices/platform/soc"
#define SDCARD_UNBIND_DONE_BASE "unbind@/devices/platform/soc"
#define SDCARD_DRIVER "/sys/bus/platform/drivers/sdhci-lotus"

static xmedia_bool g_transfer_drv_already_load = XMEDIA_FALSE;
static xmedia_bool g_audio_already_open = XMEDIA_FALSE;
static xmedia_s32 g_svp_handle = -1;
static pthread_t g_venc_thread_pid = 0;
static xmedia_bool g_media_thread = XMEDIA_TRUE;
static aov_stream_thread_param g_stream_param = {0};
volatile static xmedia_bool g_en_aov_venc_chn = XMEDIA_FALSE;
volatile static xmedia_bool g_en_normal_venc_chn = XMEDIA_FALSE;
static pthread_mutex_t g_sync_mutex = PTHREAD_MUTEX_INITIALIZER;

#ifdef AOV_APP_TIMESTAMP
typedef struct time_stamp {
    xmedia_u64 sensor_out;
    xmedia_u64 npu_svp_end;
    xmedia_u64 suspend_in;
    xmedia_u64 resume_in;
} time_stamp;

volatile static time_stamp time_index = {0};
volatile static time_stamp timestamp[50] = {0};
static xmedia_s32 test_num = 0;
#endif

xmedia_s32 aov_system(xmedia_char *command)
{
    FILE* fp = popen(command, "w");
    if (fp == NULL)
    {
        MEDIA_ERR("aov system command open fail \n");
        return XMEDIA_FAILURE;
    }

    pclose(fp);
    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_suspend()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_pm_attr pm_attr = {0};

    pm_attr.rtc_attr.rtc_enable = XMEDIA_TRUE;
    pm_attr.rtc_attr.rtc_timeout = 100;//1000ms

    s32Ret = xmedia_pm_set_attr(&pm_attr);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("pm set fail \n");
    }

#ifdef AOV_APP_TIMESTAMP
    if(test_num != 0) {
        timestamp[time_index.suspend_in].suspend_in = media_comm_get_cur_time();
        time_index.suspend_in++;
    }

    test_num ++;

    if (time_index.suspend_in == 10) {
        for (test_num = 1; test_num < 30; test_num ++) {
            MEDIA_PRT("dudu debug aov %d test: resume[%lld] sensor_out[%lld] svp_end[%lld] suspend[%lld]\n",test_num,
            timestamp[test_num].resume_in,timestamp[test_num].sensor_out,timestamp[test_num].npu_svp_end,timestamp[test_num].suspend_in);
        }
        sleep(20);
    }
#endif
    aov_system("echo mem >/sys/power/state");

#ifdef AOV_APP_TIMESTAMP
    timestamp[time_index.resume_in].resume_in = media_comm_get_cur_time();
    time_index.resume_in++;
#endif
    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_drv_audio_load()
{
    g_audio_already_open = XMEDIA_TRUE;
    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_drv_audio_unload()
{
    g_audio_already_open = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_drv_sdcard_load()
{
    xmedia_s32 s32Ret = XMEDIA_SUCCESS;
    xmedia_char buf[256] = {0};
    pthread_mutex_lock(&g_sync_mutex);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_BIND_DONE_BASE,SDCARD_DEVICE0);
    periph_comm_drv_bind(SDCARD_DEVICE0, SDCARD_DRIVER, buf);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_BIND_DONE_BASE,SDCARD_DEVICE1);
    periph_comm_drv_bind(SDCARD_DEVICE1, SDCARD_DRIVER, buf);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_BIND_DONE_BASE,SDCARD_DEVICE2);
    periph_comm_drv_bind(SDCARD_DEVICE2, SDCARD_DRIVER, buf);

    s32Ret = periph_comm_mount_sdcard(SDCARD_MOUNT_PATH, 2000);
    if(s32Ret != XMEDIA_SUCCESS)
    {
        MEDIA_ERR("mount SD failed!\n");
        g_transfer_drv_already_load = XMEDIA_FALSE;
    } else {
        g_transfer_drv_already_load = XMEDIA_TRUE;
    }
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_drv_sdcard_unload()
{
    xmedia_char buf[256] = {0};
    pthread_mutex_lock(&g_sync_mutex);

    periph_comm_umount_sdcard(SDCARD_MOUNT_PATH);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_UNBIND_DONE_BASE,SDCARD_DEVICE2);
    periph_comm_drv_unbind(SDCARD_DEVICE2, SDCARD_DRIVER, buf);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_UNBIND_DONE_BASE,SDCARD_DEVICE1);
    periph_comm_drv_unbind(SDCARD_DEVICE1, SDCARD_DRIVER, buf);

    memset(buf, 0 , sizeof(buf));
    snprintf(buf, 256, "%s/%s", SDCARD_UNBIND_DONE_BASE,SDCARD_DEVICE0);
    periph_comm_drv_unbind(SDCARD_DEVICE0, SDCARD_DRIVER, buf);
    g_transfer_drv_already_load = XMEDIA_FALSE;
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_get_aov_chn_state(xmedia_bool* aov_chn_state)
{
    pthread_mutex_lock(&g_sync_mutex);
    *aov_chn_state = g_en_aov_venc_chn;
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_set_aov_chn_state(xmedia_bool aov_chn_state)
{
    pthread_mutex_lock(&g_sync_mutex);
    g_en_aov_venc_chn = aov_chn_state;
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_get_normal_chn_state(xmedia_bool* normal_chn_state)
{
    pthread_mutex_lock(&g_sync_mutex);
    *normal_chn_state = g_en_normal_venc_chn;
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_set_normal_chn_state(xmedia_bool normal_chn_state)
{
    pthread_mutex_lock(&g_sync_mutex);
    g_en_normal_venc_chn = normal_chn_state;
    pthread_mutex_unlock(&g_sync_mutex);
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_clear_buf(xmedia_s32 venc_chn)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_venc_recv_pic_param  recv_param = {0};
    recv_param.recv_pic_num = -1;

    s32Ret = xmedia_venc_stop_recv_frame(venc_chn);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov clear buf stop recv chn[%d] frame fail\n",venc_chn);
        return XMEDIA_FAILURE;
    }

    s32Ret = xmedia_venc_reset_chn(venc_chn);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov clear buf reset chn[%d] frame fail\n",venc_chn);
        return XMEDIA_FAILURE;
    }

    s32Ret = xmedia_venc_start_recv_frame(venc_chn, &recv_param);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov clear buf start recv chn[%d] frame fail\n",venc_chn);
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_stream_write(FILE* pFd, xmedia_venc_stream* venc_stream)
{
    xmedia_s32 i;
    for (i = 0; i < venc_stream->pack_count; i++) {
        fwrite(venc_stream->pack[i].vir_addr + venc_stream->pack[i].offset,
               venc_stream->pack[i].len - venc_stream->pack[i].offset, 1, pFd);
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_get_transfer_path(xmedia_s32 venc_chn, xmedia_char *file_path)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_venc_chn_attr venc_chn_attr = {0};
    xmedia_char buf[256] = {0};

    s32Ret = xmedia_venc_get_chn_attr(venc_chn, &venc_chn_attr);
    if (XMEDIA_SUCCESS != s32Ret) 
    {
        MEDIA_ERR("xmedia_venc_get_chn_attr chn[%d] failed with %#x!\n", venc_chn, s32Ret);
        return s32Ret;
    }

    switch (venc_chn_attr.venc_attr.en_type)
    {
        case PT_H264:
            snprintf(buf, 255, "/mnt/stream_chn%d%s", venc_chn, ".h264");
                break;
        case PT_H265:
            snprintf(buf, 255, "/mnt/stream_chn%d%s", venc_chn, ".h265");
                break;
        case PT_JPEG:
            snprintf(buf, 255, "/mnt/stream_chn%d%s", venc_chn, ".jpg");
            break;
        case PT_MJPEG:
            snprintf(buf, 255, "/mnt/stream_chn%d%s", venc_chn, ".mjpeg");
            break;
        default:
            MEDIA_ERR("venc type is invail exit stream thread \n");
            return XMEDIA_FAILURE;
    }
    strcpy(file_path, buf);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_save_stream(xmedia_s32 venc_chn, xmedia_s32 packs)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_venc_stream venc_stream = {0};
    xmedia_char file_path[256] = {0};
    xmedia_s32 milli_sec = 1;
    FILE * venc_fd = NULL;

    memset(file_path, 0, sizeof(file_path));
    s32Ret = aov_venc_get_transfer_path(venc_chn, file_path);
    if (s32Ret != XMEDIA_SUCCESS)
    {
        MEDIA_ERR("get venc type fail \n");
        return XMEDIA_FAILURE;
    }

    venc_fd = fopen(file_path,"ab");
    if (venc_fd== NULL)
    {
        MEDIA_ERR("open aov chn fd fail,file_path:%s,errno:%s\n", file_path, strerror(errno));
        return XMEDIA_FAILURE;
    }

    memset(&venc_stream, 0, sizeof(venc_stream));
    venc_stream.pack = (xmedia_venc_pack*)malloc(sizeof(xmedia_venc_pack) * packs);
    if (XMEDIA_NULL == venc_stream.pack) {
        MEDIA_ERR("malloc stream pack failed!\n");
        return XMEDIA_FAILURE;
    }

    venc_stream.pack_count = packs;
    s32Ret = xmedia_venc_get_stream(venc_chn, &venc_stream, milli_sec);
    if (XMEDIA_SUCCESS != s32Ret) {
        free(venc_stream.pack);
        venc_stream.pack = XMEDIA_NULL;
        xmedia_venc_release_stream(venc_chn, &venc_stream);
        MEDIA_ERR("xmedia_venc_get_stream chn %d failed with %#x! \n",venc_chn, s32Ret);
        return XMEDIA_FAILURE;
    }

    aov_venc_stream_write(venc_fd, &venc_stream);

    s32Ret = xmedia_venc_release_stream(venc_chn, &venc_stream);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("xmedia_venc_release_stream failed!\n");
        free(venc_stream.pack);
        venc_stream.pack = XMEDIA_NULL;
        return XMEDIA_FAILURE;
    }

    fflush(venc_fd);
    fsync(fileno(venc_fd));
    free(venc_stream.pack);
    venc_stream.pack = XMEDIA_NULL;
    fclose(venc_fd);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_get_buf_full(venc_aov_chn_param *aov_chn_param, xmedia_bool *buf_full)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_venc_chn_status stat = {0};
    xmedia_s32 i = 0;
#ifdef VENC_THRESHOLD_UPDATE
    static xmedia_s32 max_frame_size[VENC_MAX_CHN_NUM] = {0};
    static xmedia_s32 last_frame_size[VENC_MAX_CHN_NUM] = {0};
    static xmedia_s32 cur_frame_size[VENC_MAX_CHN_NUM] = {0};
#endif

    *buf_full = XMEDIA_FALSE;

    for (i = 0; i < aov_chn_param->s32Cnt; i++) {
        s32Ret = xmedia_venc_query_status(aov_chn_param->venc_chn[i], &stat);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("get venc query fail chn[%d] \n",aov_chn_param->venc_chn[i]);
            return s32Ret;
        }

        if (aov_chn_param->chn_max_size[aov_chn_param->venc_chn[i]] - stat.left_stream_bytes <= aov_chn_param->chn_threshold_size[aov_chn_param->venc_chn[i]]) {
            *buf_full |= XMEDIA_TRUE;
        } else {
            *buf_full |= XMEDIA_FALSE;
        }

        if (stat.left_stream_frames >= VENC_STR_BUF_DEFAULT_MAX_FRAME_COUNT) {
            *buf_full |= XMEDIA_TRUE;
        } else {
            *buf_full |= XMEDIA_FALSE;
        }

#ifdef VENC_THRESHOLD_UPDATE
        cur_frame_size[i] = stat.left_stream_bytes;
        last_frame_size[i] = cur_frame_size[i] - last_frame_size[i];
        max_frame_size[i] = (max_frame_size[i] > last_frame_size[i]) ? max_frame_size[i] : last_frame_size[i];
        aov_chn_param->chn_threshold_size[aov_chn_param->venc_chn[i]] = (aov_chn_param->chn_threshold_size[aov_chn_param->venc_chn[i]] > max_frame_size[i]) ? aov_chn_param->chn_threshold_size[aov_chn_param->venc_chn[i]] : max_frame_size[i];
#if 0
        MEDIA_PRT("DEBUG VENC CHN%d\n",aov_chn_param->venc_chn[i]);
        MEDIA_PRT("cur frame: %d\n",stat.left_stream_frames);
        MEDIA_PRT("max_size:  %d\n",aov_chn_param->chn_max_size[aov_chn_param->venc_chn[i]]);
        MEDIA_PRT("used:      %d\n",stat.left_stream_bytes);
        MEDIA_PRT("remaining: %d\n",aov_chn_param->chn_max_size[aov_chn_param->venc_chn[i]]- stat.left_stream_bytes);
        MEDIA_PRT("threshold: %d\n",aov_chn_param->chn_threshold_size[aov_chn_param->venc_chn[i]]);
        MEDIA_PRT("last_frame:%d\n",last_frame_size[i]);
        MEDIA_PRT("max_frame: %d\n",max_frame_size[i]);
#endif
        last_frame_size[i] = stat.left_stream_bytes;
#endif
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_venc_get_buf_empty(venc_aov_chn_param *aov_chn_param, xmedia_bool *buf_empty)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_venc_chn_status stat = {0};
    xmedia_s32 i = 0;

    *buf_empty = XMEDIA_TRUE;

    for (i = 0; i < aov_chn_param->s32Cnt; i++) {
        s32Ret = xmedia_venc_query_status(aov_chn_param->venc_chn[i], &stat);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("get venc query fail chn[%d] \n",aov_chn_param->venc_chn[i]);
            return s32Ret;
        }

        if (stat.cur_packs == 0)
        {
            *buf_empty &= XMEDIA_TRUE;
        } else {
            *buf_empty &= XMEDIA_FALSE;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_isp_set_frame_rate(xmedia_s32 isp_pipe, xmedia_float fps)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_isp_attr attr = {0};

    s32Ret = xmedia_isp_get_attr(isp_pipe, &attr);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov get isp fps err\n");
        return s32Ret;
    }

    attr.fps = fps;

    s32Ret = xmedia_isp_set_attr(isp_pipe, &attr);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov set isp fps err\n");
        return s32Ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_isp_set_max_exptime(xmedia_s32 isp_pipe, xmedia_s32 millisec)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_ae_exposure_attr ae_attr = {0};

    s32Ret = xmedia_ae_get_exposure_attr(isp_pipe, &ae_attr);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov get ae attr fail \n");
        return s32Ret;
    }

    ae_attr.auto_attr.exp_time_range.max = millisec * 1000;//us

    s32Ret = xmedia_ae_set_exposure_attr(isp_pipe, &ae_attr);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov get ae attr fail \n");
        return s32Ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_sensor_standby(xmedia_u32 isp_pipe)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;

wait_fe_again:
    s32Ret = xmedia_isp_wait_state(isp_pipe, XMEDIA_ISP_WAIT_TYPE_FE_END, 2000);
    if (s32Ret == XMEDIA_SUCCESS) {
        s32Ret = xmedia_sensor_standby(isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("sensor standby set fail\n");
        }
    } else {
        MEDIA_ERR("wait isp fe state fail %#x\n",s32Ret);
        goto wait_fe_again;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_sensor_resume(xmedia_u32 isp_pipe)
{
    return xmedia_sensor_resume(isp_pipe);
}

static xmedia_s32 aov_media_svp_get_result(xmedia_s32 vpss_pipe, xmedia_s32 vpss_ochn, aov_svp_result* aov_result)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_video_frame_info video_frame = {0};
    xmedia_svp_input_image svp_src_img = {0};
    xmedia_svp_detect_result_info svp_result = {0};
    xmedia_s32 milli_sec = 20000;
    static xmedia_s32 svp_detect_fail_count = 0;

acquire_again:
    s32Ret = xmedia_vpss_acquire_ochn_frame(vpss_pipe, vpss_ochn, &video_frame, milli_sec);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("Warning, acquire vpss ochn frame fail, try again, ret = 0x%x\n", s32Ret);
        goto acquire_again;
    }

    svp_src_img.frame = &video_frame;
    s32Ret = xmedia_svp_process(g_svp_handle, &svp_src_img, &svp_result);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("xmedia_svp_process failed with %#x!\n", s32Ret);
        return XMEDIA_FAILURE;
    }

    s32Ret = xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_ochn, &video_frame);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("xmedia_vpss_release_ochn_frame failed with %#x!\n", s32Ret);
        return XMEDIA_FAILURE;
    }

    if (svp_result.target_num > 0) {
        svp_detect_fail_count = 0;
        aov_result->cur_detect_result = XMEDIA_TRUE;
        aov_result->mpl_detect_fail = XMEDIA_FALSE;
    } else {
        svp_detect_fail_count ++;
        aov_result->cur_detect_result = XMEDIA_FALSE;
        if (svp_detect_fail_count >= NPU_NORMAL_STATE_CONTINUE_COUNT) {
            aov_result->mpl_detect_fail = XMEDIA_TRUE;
        } else {
            aov_result->mpl_detect_fail = XMEDIA_FALSE;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_state_aov_run(venc_aov_chn_param *aov_chn_param)
{
    xmedia_s32 s32Ret = XMEDIA_FALSE;
    xmedia_bool buf_full = XMEDIA_FALSE;
    xmedia_bool en_aov_chn = XMEDIA_TRUE;

    s32Ret = aov_venc_get_buf_full(aov_chn_param,&buf_full);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("state aov get venc chn state fail\n");
        return XMEDIA_SUCCESS;
    }

    if (buf_full != XMEDIA_TRUE) {
        aov_suspend();
    }

    if (buf_full == XMEDIA_TRUE) {
        if (!g_transfer_drv_already_load)
        {
            aov_drv_sdcard_load();
        }

        aov_media_set_aov_chn_state(en_aov_chn);
        while(1)
        {
            aov_media_get_aov_chn_state(&en_aov_chn);
            if (en_aov_chn == XMEDIA_FALSE) {
                break;
            } else {
                usleep(2000);
            }
        }

        if (g_transfer_drv_already_load)
        {
            aov_drv_sdcard_unload();
        }

        aov_suspend();
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 aov_media_state_normal_run(aov_media_param *media_param, xmedia_bool first_start)
{
    xmedia_s32 s32Ret = XMEDIA_FALSE;
    aov_svp_result aov_result = {0};
    xmedia_bool en_normal_chn = XMEDIA_TRUE;
    xmedia_s32 i = 0;

    if (!first_start) {
        s32Ret = aov_media_sensor_resume(media_param->isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("aov sensor resume fail \n");
            return s32Ret;
        }
    }

    aov_media_set_normal_chn_state(en_normal_chn);

    if (!g_transfer_drv_already_load)
    {
        aov_drv_sdcard_load();
    }

    while(1)
    {
        s32Ret = aov_media_svp_get_result(media_param->vpss_pipe, media_param->svp_vpss_ochn, &aov_result);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("aov get svp result fail\n");
            return s32Ret;
        }

        if (aov_result.mpl_detect_fail == XMEDIA_TRUE && aov_result.cur_detect_result == XMEDIA_FALSE) {
            aov_media_set_normal_chn_state(XMEDIA_FALSE);
            break;
        }
    }

    if (g_transfer_drv_already_load)
    {
        aov_drv_sdcard_unload();
    }

    s32Ret = aov_media_sensor_standby(media_param->isp_pipe);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("aov sensor standby fail \n");
        return s32Ret;
    }

    for (i = 0; i < media_param->aov_chn_param.s32Cnt; i++) {
        s32Ret = aov_venc_clear_buf(media_param->aov_chn_param.venc_chn[i]);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("normal state clear aov chn buf fail \n");
        }
    }

    aov_suspend();

    return XMEDIA_SUCCESS;
}

static xmedia_void* aov_venc_stream_thread(xmedia_void* p)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_s32 i = 0;
    xmedia_u32 venc_aov_mask = 0;
    xmedia_u32 venc_normal_mask = 0;
    struct timeval time_out;
    xmedia_venc_chn_status stat = {0};
    aov_stream_thread_param *pst_param = NULL;
    xmedia_bool aov_chn_state = XMEDIA_FALSE;
    xmedia_bool normal_chn_state = XMEDIA_FALSE;
    xmedia_bool aov_chn_empty = XMEDIA_FALSE;

    pst_param = (aov_stream_thread_param*)p;

    /*set aov & normal venc mask*/
    for (i = 0; i < pst_param->aov_chn_param.s32Cnt; i++)
    {
        if (pst_param->aov_chn_param.venc_chn[i] < 0)
        {
            MEDIA_ERR("venc aov chn invaild \n");
            return NULL;
        }
        venc_aov_mask |= 1 << pst_param->aov_chn_param.venc_chn[i];
    }

    for (i = 0; i < pst_param->normal_chn_param.s32Cnt; i++)
    {
        if (pst_param->normal_chn_param.venc_chn[i] < 0)
        {
            MEDIA_ERR("venc normal chn invaild \n");
            return NULL;
        }
        venc_normal_mask |= 1 << pst_param->normal_chn_param.venc_chn[i];
    }

    while (g_stream_param.thread_start)
    {
        aov_media_get_aov_chn_state(&aov_chn_state);
        while (aov_chn_state)
        {
            s32Ret = aov_venc_get_buf_empty(&pst_param->aov_chn_param, &aov_chn_empty);
            if (s32Ret != XMEDIA_SUCCESS) {
                MEDIA_ERR("aov get venc buf state fail\n");
                return NULL;
            }

            if (aov_chn_empty == XMEDIA_TRUE) {
                aov_chn_state = XMEDIA_FALSE;
                aov_media_set_aov_chn_state(aov_chn_state);
                break;
            }

            time_out.tv_sec  = 2;
            time_out.tv_usec = 0;
            s32Ret = xmedia_venc_select(venc_aov_mask, &time_out);
            if (s32Ret == XMEDIA_ERRCODE_INVALID_PARAM || s32Ret == XMEDIA_FAILURE)
            {
                MEDIA_ERR("select err\n");
                break;
            } else if (s32Ret == XMEDIA_ERRCODE_TIMEOUT)
            {
                MEDIA_ERR("get venc aov stream time out, continue. \n");
                continue;
            }

            /*******************************************************************************
            ** step 2.1.1: save aov chn stream
            *******************************************************************************/
            for (i = 0; i < pst_param->aov_chn_param.s32Cnt; i++)
            {
                s32Ret = xmedia_venc_query_status(pst_param->aov_chn_param.venc_chn[i], &stat);
                if (XMEDIA_SUCCESS != s32Ret)
                {
                    MEDIA_ERR("xmedia_venc_query_status chn[%d] failed with %#x!\n", pst_param->aov_chn_param.venc_chn[i], s32Ret);
                    break;
                }

                if (stat.cur_packs == 0)
                {
                    continue;
                }

                s32Ret = aov_venc_save_stream(pst_param->aov_chn_param.venc_chn[i], stat.cur_packs);
                if (s32Ret != XMEDIA_SUCCESS)
                {
                    MEDIA_ERR("aov save stream fail \n");
                }
            }
        }

        aov_media_get_normal_chn_state(&normal_chn_state);
        while(normal_chn_state)
        {
            //normal state get svp results to stop venc
            aov_media_get_normal_chn_state(&normal_chn_state);
            if (normal_chn_state == XMEDIA_FALSE) {
                break;
            }

            time_out.tv_sec  = 2;
            time_out.tv_usec = 0;
            s32Ret = xmedia_venc_select(venc_normal_mask, &time_out);
            if (s32Ret == XMEDIA_ERRCODE_INVALID_PARAM || s32Ret == XMEDIA_FAILURE)
            {
                MEDIA_ERR("select err\n");
                break;
            } else if (s32Ret == XMEDIA_ERRCODE_TIMEOUT)
            {
                MEDIA_ERR("get venc aov stream time out, continue. \n");
                continue;
            }

            /*******************************************************************************
            ** step 2.1.1: save aov chn stream
            *******************************************************************************/
            for (i = 0; i < pst_param->normal_chn_param.s32Cnt; i++)
            {
                s32Ret = xmedia_venc_query_status(pst_param->normal_chn_param.venc_chn[i], &stat);
                if (XMEDIA_SUCCESS != s32Ret)
                {
                    MEDIA_ERR("xmedia_venc_query_status chn[%d] failed with %#x!\n", pst_param->normal_chn_param.venc_chn[i], s32Ret);
                    break;
                }

                if (stat.cur_packs == 0)
                {
                    continue;
                }

                s32Ret = aov_venc_save_stream(pst_param->normal_chn_param.venc_chn[i], stat.cur_packs);
                if (s32Ret != XMEDIA_SUCCESS)
                {
                    MEDIA_ERR("aov save stream fail \n");
                }
            }
        }

        usleep(2);
    }

    return NULL;
}

xmedia_s32 aov_media_venc_thread_create(venc_aov_chn_param* aov_chn_param, venc_normal_chn_param* normal_chn_param)
{
    if (g_stream_param.thread_start == XMEDIA_TRUE) {
        return XMEDIA_SUCCESS;
    }

    g_stream_param.thread_start = XMEDIA_TRUE;

    if (aov_chn_param != NULL) {
        memcpy(&g_stream_param.aov_chn_param, aov_chn_param, sizeof(venc_aov_chn_param));
    } else {
        g_stream_param.aov_chn_param.s32Cnt = 0;
    }

    if (normal_chn_param != NULL) {
        memcpy(&g_stream_param.normal_chn_param, normal_chn_param, sizeof(venc_normal_chn_param));
    } else {
        g_stream_param.normal_chn_param.s32Cnt = 0;
    }

    pthread_mutex_init(&g_sync_mutex, NULL);

    return pthread_create(&g_venc_thread_pid, 0, aov_venc_stream_thread, (xmedia_void*)&g_stream_param);
}

xmedia_s32 aov_media_venc_thread_destory()
{
    if (XMEDIA_TRUE == g_stream_param.thread_start) {
        g_stream_param.thread_start = XMEDIA_FALSE;
        if (g_venc_thread_pid > 0) {
            pthread_join(g_venc_thread_pid, 0);
        }
    }

    pthread_mutex_lock(&g_sync_mutex);
    pthread_mutex_unlock(&g_sync_mutex);
    pthread_mutex_destroy(&g_sync_mutex);

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_media_npu_init()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    xmedia_svp_model model = {0};
    xmedia_svp_detect_base_attr p_d_cfg = {0};
    xmedia_svp_bytetracker_attr svp_bytetracker_attr_single = {0};
    xmedia_svp_motion_detect_attr motion_detect_attr_single = {0};

    s32Ret = xmedia_tde_init();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("tde init fail");
        return s32Ret;
    }

    s32Ret = xmedia_svp_init();
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp init fail");
        return s32Ret;
    }

    model.model_info.file.pathname = "/usr/bin/gnn_person_detect_640x360_rgb888hwc_v0101_20241124.bin";
    model.alg_type = XMEDIA_SVP_ALG_TYPE_PERSON;
    model.model_type = XMEDIA_SVP_MODEL_FILE;
    model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    model.model_layer_num = LAYER_NUM_FOUR;
    s32Ret = xmedia_svp_create(&g_svp_handle, &model);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp create error.\n");
        xmedia_svp_uninit();
        return s32Ret;
    }

    p_d_cfg.detect_threshold = 0.5f;
    p_d_cfg.iou_threshold = 0.5f;
    p_d_cfg.max_target_num = 10;
    p_d_cfg.classifier_threshold = 0.01;
    s32Ret = xmedia_svp_set_base_attr(g_svp_handle, &p_d_cfg);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp set base attr error, use default.\n");
    }

    svp_bytetracker_attr_single.enable = XMEDIA_FALSE;
    svp_bytetracker_attr_single.high_score_thres = 0.5f;
    svp_bytetracker_attr_single.activated_tracker_thres = 0.1f;
    svp_bytetracker_attr_single.tracked_tracker_thres = 0.1f;
    svp_bytetracker_attr_single.unactivated_tracker_thres = 0.1f;
    svp_bytetracker_attr_single.track_age_thres = 5;
    s32Ret = xmedia_svp_set_bytetracker(g_svp_handle, &svp_bytetracker_attr_single);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp set bytetracker error, use default.\n");
    }

    motion_detect_attr_single.enable = XMEDIA_FALSE;
    motion_detect_attr_single.to_motion_thres = 0.5;
    motion_detect_attr_single.to_stillness_thres = 0.9;
    motion_detect_attr_single.motion_fps_thres = 10;
    s32Ret = xmedia_svp_set_motion_detect(g_svp_handle, &motion_detect_attr_single);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp set motion detect error, use default.\n");
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_media_npu_exit()
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;

    s32Ret = xmedia_svp_destroy(g_svp_handle);
    if (XMEDIA_SUCCESS != s32Ret) {
        MEDIA_ERR("svp destory error\n");
    }

    g_svp_handle = -1;
    xmedia_svp_uninit();
    xmedia_tde_exit();
    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_media_start(aov_media_param *media_param)
{
    xmedia_s32 s32Ret = XMEDIA_FAILURE;
    aov_svp_result aov_result = {0};

    /*normal start*/
    s32Ret = aov_media_state_normal_run(media_param, XMEDIA_TRUE);
    if (s32Ret != XMEDIA_SUCCESS) {
        MEDIA_ERR("media normal state fail\n");
        return s32Ret;
    }

    while (g_media_thread)
    {
        s32Ret = aov_media_sensor_standby(media_param->isp_pipe);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("aov media sensor standby fail\n");
            return s32Ret;
        }

#ifdef AOV_APP_TIMESTAMP
        timestamp[time_index.sensor_out].sensor_out = media_comm_get_cur_time();
        time_index.sensor_out++;
#endif

        s32Ret = aov_media_svp_get_result(media_param->vpss_pipe, media_param->svp_vpss_ochn, &aov_result);
        if (s32Ret != XMEDIA_SUCCESS) {
            MEDIA_ERR("aov media svp get result fail \n");
            return s32Ret;
        }

#ifdef AOV_APP_TIMESTAMP
        timestamp[time_index.npu_svp_end].npu_svp_end = media_comm_get_cur_time();
        time_index.npu_svp_end++;
#endif

        if (aov_result.cur_detect_result == XMEDIA_FALSE) {
            s32Ret = aov_media_state_aov_run(&media_param->aov_chn_param);
            if (s32Ret != XMEDIA_SUCCESS) {
                MEDIA_ERR("aov media aov state run fail \n");
                return s32Ret;
            }
        } else if (aov_result.cur_detect_result == XMEDIA_TRUE) {
            s32Ret = aov_media_state_normal_run(media_param, XMEDIA_FALSE);
            if (s32Ret != XMEDIA_SUCCESS) {
                MEDIA_ERR("media normal state fail\n");
                return s32Ret;
            }
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_media_stop()
{
    g_media_thread = XMEDIA_FALSE;
    return XMEDIA_SUCCESS;
}
