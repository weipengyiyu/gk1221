/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <math.h>
#include <semaphore.h>

#include <sys/prctl.h>

#include "sample_vehicle_svp.h"

#define SAMPLE_VCL_SAVE_YUV     (0)
#define VCL_SVP_TARGET_MAX_NUM  (10)
#define UPDATE_THRESHOLD        (3)

typedef struct {
    xmedia_handle vb_handle;           /* 用于 block free 释放使用 */
    xmedia_char *data_addr[2];         /* <data addr[0] is y_data's virt addr, addr[1] is c_data's virt addr */
    xmedia_u32 data_len[2];            /* <the data len of data */
    xmedia_video_frame_info frame;     /* <the frame data */
} sample_vcl_svp_buf_info;

static xmedia_bool g_svp_start_flag = XMEDIA_FALSE;
static xmedia_s32 g_svp_multi_handle[VCL_SVP_MAX_HANDLE_NUM] = {-1};
static pthread_t g_svp_thread;
static sample_vcl_svp_config g_svp_cfg;
static xmedia_s32 g_need_update = 0;

#if SAMPLE_VCL_SAVE_YUV
static xmedia_s32 sample_vcl_svp_save_frame(sample_vcl_svp_buf_info *buf_info, xmedia_u32 count)
{
    xmedia_char file_name[64] = {0};
    FILE *fp = XMEDIA_NULL;

    if (XMEDIA_NULL == buf_info) {
        printf("save yuv frame is NULL\n");
        return XMEDIA_FAILURE;
    }

    sprintf(file_name, "%d_%d_%d.yuv", buf_info->frame.frame.width, buf_info->frame.frame.height, count);
    fp = fopen(file_name, "wb");
    if (XMEDIA_NULL == fp) {
        printf("fopen[%s] failed\n", file_name);
        return XMEDIA_FAILURE;
    }

    fwrite(buf_info->data_addr[0], buf_info->data_len[0], 1, fp);
    fflush(fp);
    fwrite(buf_info->data_addr[1], buf_info->data_len[1], 1, fp);
    fflush(fp);

    fclose(fp);

    printf("save yuv frame %d_%d\n", buf_info->frame.frame.width, buf_info->frame.frame.height);

    return XMEDIA_SUCCESS;
}
#endif

static xmedia_s32 sample_vcl_svp_create_detect(xmedia_s32 g_svp_multi_handle[], sample_vcl_svp_config *svp_cfg)
{
    xmedia_s32 ret;
    xmedia_svp_model model = {0};
    xmedia_svp_detect_base_attr nmv_d_cfg  = {0};
    xmedia_svp_detect_base_attr p_d_cfg  = {0};
    xmedia_svp_detect_base_attr c_d_cfg  = {0};
    xmedia_svp_bytetracker_attr bytetracker = {0};
    xmedia_svp_motion_detect_attr motion_detect = {0};
    xmedia_u8 handle_num = 0;
    xmedia_char real_path[VCL_SVP_PATH_MAX_LEN * 2] = {0};

    // 非机动车检测
    snprintf(real_path, VCL_SVP_PATH_MAX_LEN * 2, "%s/gnn_non_motorized_vehicle_detect_640x360_rgb888hwc_v0101_202401205.bin", svp_cfg->file_path_name);
    model.model_info.file.pathname = real_path;
    model.alg_type = XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE;
    model.model_type = XMEDIA_SVP_MODEL_FILE;
    model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    model.model_layer_num = SAMPLE_LAYER_MIN_NUM;
    g_svp_multi_handle[handle_num] = XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE;
    ret = xmedia_svp_create(&g_svp_multi_handle[handle_num], &model);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_svp_create error\n");
        return XMEDIA_FAILURE;
    }

    nmv_d_cfg.iou_threshold = 0.45f;
    nmv_d_cfg.max_target_num = 10;
    nmv_d_cfg.classifier_threshold = 0.01;
    nmv_d_cfg.detect_threshold = svp_cfg->detect_threshold;

    ret = xmedia_svp_set_base_attr(g_svp_multi_handle[handle_num], &nmv_d_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_ai_set_attr set error, use default\n");
    }

    bytetracker.enable = XMEDIA_FALSE;
    bytetracker.high_score_thres = 0.85f;
    bytetracker.activated_tracker_thres = 0.1f;
    bytetracker.tracked_tracker_thres = 0.1f;
    bytetracker.unactivated_tracker_thres = 0.1f;
    bytetracker.track_age_thres = 3;

    ret = xmedia_svp_set_bytetracker(g_svp_multi_handle[handle_num], &bytetracker);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set bytetracker failed! \n");
    }

    motion_detect.enable = XMEDIA_FALSE;
    motion_detect.to_motion_thres = 0.6;
    motion_detect.to_stillness_thres = 0.9;
    motion_detect.motion_fps_thres = 6;

    ret = xmedia_svp_set_motion_detect(g_svp_multi_handle[handle_num], &motion_detect);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set motion detect failed! \n");
    }

    // 人形检测模型
    handle_num++;
    snprintf(real_path, VCL_SVP_PATH_MAX_LEN * 2, "%s/gnn_person_detect_640x360_rgb888hwc_v0101_20241124.bin", svp_cfg->file_path_name);
    model.model_info.file.pathname = real_path;
    model.alg_type = XMEDIA_SVP_ALG_TYPE_PERSON;
    model.model_type = XMEDIA_SVP_MODEL_FILE;
    model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    model.model_layer_num = SAMPLE_LAYER_NUM_FOUR;
    ret = xmedia_svp_create(&g_svp_multi_handle[handle_num], &model);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("svp alg create error.\n");
        return XMEDIA_FAILURE;
    }

    p_d_cfg.iou_threshold = 0.5f;
    p_d_cfg.max_target_num = 10;
    p_d_cfg.classifier_threshold =  0.01;
    p_d_cfg.detect_threshold = svp_cfg->detect_threshold;

    ret = xmedia_svp_set_base_attr(g_svp_multi_handle[handle_num], &p_d_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("svp alg set error, use default.\n");
    }

    bytetracker.enable = XMEDIA_FALSE;
    bytetracker.high_score_thres = 0.5f;
    bytetracker.activated_tracker_thres = 0.1f;
    bytetracker.tracked_tracker_thres = 0.1f;
    bytetracker.unactivated_tracker_thres = 0.1f;
    bytetracker.track_age_thres = 5;

    ret = xmedia_svp_set_bytetracker(g_svp_multi_handle[handle_num], &bytetracker);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set bytetracker failed! \n");
    }

    motion_detect.enable = XMEDIA_FALSE;
    motion_detect.to_motion_thres = 0.5;
    motion_detect.to_stillness_thres = 0.9;
    motion_detect.motion_fps_thres = 10;

    ret = xmedia_svp_set_motion_detect(g_svp_multi_handle[handle_num], &motion_detect);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set motion detect failed! \n");
    }

    // 车形检测模型
    handle_num++;
    snprintf(real_path, VCL_SVP_PATH_MAX_LEN * 2, "%s/gnn_car_detect_640x360_rgb888hwc_v0101_20241205.bin", svp_cfg->file_path_name);
    model.model_info.file.pathname = real_path;
    model.alg_type = XMEDIA_SVP_ALG_TYPE_CAR;
    model.model_type = XMEDIA_SVP_MODEL_FILE;
    model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    model.model_layer_num = SAMPLE_LAYER_NUM_FOUR;
    ret = xmedia_svp_create(&g_svp_multi_handle[handle_num], &model);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_svp_create error\n");
        return XMEDIA_FAILURE;
    }

    c_d_cfg.iou_threshold = 0.4f;
    c_d_cfg.max_target_num = 10;
    c_d_cfg.classifier_threshold =  0.01;
    c_d_cfg.detect_threshold = svp_cfg->detect_threshold;

    ret = xmedia_svp_set_base_attr(g_svp_multi_handle[handle_num], &c_d_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_ai_set_attr set error, use default\n");
    }

    bytetracker.enable = XMEDIA_FALSE;
    bytetracker.high_score_thres = 0.5f;
    bytetracker.activated_tracker_thres = 0.1f;
    bytetracker.tracked_tracker_thres = 0.1f;
    bytetracker.unactivated_tracker_thres = 0.1f;
    bytetracker.track_age_thres = 5;

    ret = xmedia_svp_set_bytetracker(g_svp_multi_handle[handle_num], &bytetracker);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set bytetracker failed! \n");
    }

    motion_detect.enable = XMEDIA_FALSE;
    motion_detect.to_motion_thres = 0.2;
    motion_detect.to_stillness_thres = 0.9;
    motion_detect.motion_fps_thres = 20;

    ret = xmedia_svp_set_motion_detect(g_svp_multi_handle[handle_num], &motion_detect);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("set motion detect failed! \n");
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_draw(xmedia_s32 svp_handle, sample_vcl_svp_config *svp_cfg, xmedia_video_rect target_rect[], xmedia_u32 update_num)
{
    xmedia_s32 i;
    xmedia_u32 screen_x, screen_y, screen_w ,screen_h;

    update_num = update_num > SAMPLE_VCL_MAX_TARGET_NUM ? SAMPLE_VCL_MAX_TARGET_NUM : update_num;

    for (i = 0; i < update_num; i++) {
        screen_x = target_rect[i].x * svp_cfg->vo_fb_cfg[0].width_ratio;
        screen_y = target_rect[i].y * svp_cfg->vo_fb_cfg[0].height_ratio;
        screen_w = target_rect[i].width * svp_cfg->vo_fb_cfg[0].width_ratio;
        screen_h = target_rect[i].height * svp_cfg->vo_fb_cfg[0].height_ratio;
        xcam_lvgl_draw_rect_set(svp_handle, &svp_cfg->vo_fb_cfg[0], i, screen_x, screen_y, screen_w, screen_h);
    }

    lv_timer_handler();

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_common_type_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img,
    sample_vcl_svp_config *svp_cfg, xmedia_s32 *pre_target_num)
{
    xmedia_s32 ret;
    xmedia_u32 w,h;
    xmedia_s32 x1, y1, x2, y2;
    xmedia_svp_detect_result_info svp_result;
    xmedia_video_rect target_rect[SAMPLE_VCL_MAX_TARGET_NUM] = {0};
    xmedia_s32 update_num;

    ret = xmedia_svp_process(svp_handle, svp_src_img, &svp_result);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_svp_process failed with %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    if (*pre_target_num && !svp_result.target_num) {
        g_need_update++;
        if (g_need_update < UPDATE_THRESHOLD) {
            return XMEDIA_SUCCESS;
        }
    } else if (!*pre_target_num && !svp_result.target_num) {
        return XMEDIA_SUCCESS;
    }

    g_need_update = 0;
    update_num = svp_result.target_num > *pre_target_num ? svp_result.target_num : *pre_target_num;

    if (update_num > 0) {
        for (xmedia_s32 i = 0; i < svp_result.target_num; i++) {
            x1 = (xmedia_s32)roundf(svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(svp_result.targets[i].rect.y2 / 2) * 2;
            w = ABS(x2 - x1);
            h = ABS(y2 - y1);
            target_rect[i].x = x1;
            target_rect[i].y = y1;
            target_rect[i].width = w;
            target_rect[i].height = h;
        }
        
        sample_vcl_svp_draw(svp_handle, svp_cfg, &target_rect[0], update_num);
    }

    *pre_target_num = svp_result.target_num;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_vgs_scale(const xmedia_video_frame_info *src_frame, xmedia_video_frame_info *dst_frame)
{
    xmedia_s32 ret;
    xmedia_s32 handle;
    xmedia_u32 timeout = 2000;
    xmedia_video_scale_mode scale_mode = XMEDIA_VIDEO_SCALE_MODE_NORMAL;
    xmedia_vgs_frame_info task = {0};

    ret = xmedia_vgs_create_job(&handle);
    CHECK_RET(ret, "xmedia_vgs_create_job failed!");

    memcpy(&task.img_in, src_frame, sizeof(xmedia_video_frame_info));
    memcpy(&task.img_out, dst_frame, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_add_task_scale(handle, &task, scale_mode);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia vgs handle[%d] scale failed, Error Code: [0x%08X]!\n", handle, ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(handle);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia vgs handle[%d] submit failed, Error Code: [0x%08X]!\n", handle, ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(handle, timeout);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia vgs handle[%d] wait failed, Error Code: [0x%08X]!\n", handle, ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_vcl_svp_fill_frame_info(const xmedia_video_frame_info *frame_data, xmedia_video_frame_info *frame_info)
{
    static xmedia_u32 last_index = 0;

    frame_info->frame.index = frame_data->frame.index;
    frame_info->frame.pts  = frame_data->frame.pts;
    frame_info->frame.dynamic_range = frame_data->frame.dynamic_range;
    frame_info->frame.color_info.color_gamut = frame_data->frame.color_info.color_gamut;

    if (last_index >= frame_info->frame.index) {
        frame_info->frame.index += 2;
        frame_info->frame.pts++;
    }

    last_index = frame_info->frame.index;

    return;
}

static xmedia_s32 sample_vcl_svp_get_block(xmedia_u32 pool_id, const xmedia_video_size *video_size, sample_vcl_svp_buf_info *buf_info)
{
    xmedia_s32 ret;
    xmedia_vb_base_info base_info = {0};
    xmedia_vb_cal_cfg vb_cal_cfg = {0};
    xmedia_video_frame_info *frame_info = &buf_info->frame;

    base_info.width = video_size->width;
    base_info.height = video_size->height;
    base_info.bit_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    base_info.align = 16;
    base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    base_info.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420;

    ret = xmedia_vb_get_buffer_config(&base_info, &vb_cal_cfg);
    CHECK_RET(ret, "xmedia_vb_get_buffer_config failed!");

    buf_info->data_len[0] = vb_cal_cfg.main_y_size;
    if (vb_cal_cfg.main_size > vb_cal_cfg.main_y_size) {
        buf_info->data_len[1] = vb_cal_cfg.main_size - vb_cal_cfg.main_y_size;
    } else {
        SAMPLE_PRT("xmedia vb get buffer main_size[%d] > main_y_size[%d] failed!\n", vb_cal_cfg.main_size, vb_cal_cfg.main_y_size);
        return XMEDIA_FAILURE;
    }

    buf_info->vb_handle = xmedia_vb_get_block(pool_id, vb_cal_cfg.vb_size, XMEDIA_NULL);
    if (VB_INVALID_HANDLE == buf_info->vb_handle) {
        SAMPLE_PRT("xmedia vb get block size[%d] failed!\n", vb_cal_cfg.vb_size);
        return XMEDIA_FAILURE;
    }

    frame_info->mod_id = MOD_ID_USER;
    frame_info->pool_id = xmedia_vb_handle_to_pool_id(buf_info->vb_handle);
    frame_info->frame.width = base_info.width;
    frame_info->frame.height = base_info.height;
    frame_info->frame.dynamic_range = XMEDIA_VIDEO_DYNAMIC_RANGE_SDR;
    frame_info->frame.color_info.color_gamut = XMEDIA_VIDEO_COLOR_GAMUT_BT709;
    frame_info->frame.color_info.color_space = XMEDIA_VIDEO_COLOR_SPACE_YUV;
    frame_info->frame.color_info.quantify_range = XMEDIA_VIDEO_COLOR_FULL_RANGE;
    frame_info->frame.pixel_fmt = base_info.pixel_fmt;
    frame_info->frame.compress_mode = base_info.cmp_mode;
    frame_info->frame.video_fmt  = base_info.video_fmt;
    frame_info->frame.bit_width = base_info.bit_width;
    frame_info->frame.addr.y_head_phy_addr = xmedia_vb_handle_to_phy_addr(buf_info->vb_handle);
    frame_info->frame.addr.c_head_phy_addr = frame_info->frame.addr.y_head_phy_addr + vb_cal_cfg.head_y_size;
    frame_info->frame.stride.y_head_stride = vb_cal_cfg.head_y_stride;
    frame_info->frame.stride.c_head_stride = vb_cal_cfg.head_c_stride;
    frame_info->frame.addr.y_phy_addr = frame_info->frame.addr.y_head_phy_addr + vb_cal_cfg.head_size;
    frame_info->frame.addr.c_phy_addr = frame_info->frame.addr.y_phy_addr + vb_cal_cfg.main_y_size;
    frame_info->frame.stride.y_stride = vb_cal_cfg.main_stride;
    frame_info->frame.stride.c_stride = vb_cal_cfg.main_stride;
    frame_info->frame.pts = 0;
    frame_info->frame.index = 0;

    (xmedia_void)xmedia_vb_get_supplement_info(buf_info->vb_handle, &frame_info->frame.priv_info);

    buf_info->data_addr[0] = (xmedia_char *)xmedia_mmz_map(frame_info->frame.addr.y_phy_addr, buf_info->data_len[0], XMEDIA_FALSE);
    buf_info->data_addr[1] = (xmedia_char *)xmedia_mmz_map(frame_info->frame.addr.c_phy_addr, buf_info->data_len[1], XMEDIA_FALSE);

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_release_block(sample_vcl_svp_buf_info *buf_info)
{
    (xmedia_void)xmedia_mmz_unmap((xmedia_void *)buf_info->data_addr[0]);
    (xmedia_void)xmedia_mmz_unmap((xmedia_void *)buf_info->data_addr[1]);

    if (VB_INVALID_HANDLE != buf_info->vb_handle) {
        (xmedia_void)xmedia_vb_release_block(buf_info->vb_handle);
        buf_info->vb_handle = VB_INVALID_HANDLE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_create_pool(const xmedia_video_size *video_size, xmedia_u32 *pool_id)
{
    xmedia_s32 ret;
    xmedia_vb_base_info base_info = {0};
    xmedia_vb_cal_cfg vb_cal_cfg = {0};
    xmedia_vb_pool_config pool_config = {0};

    base_info.width = video_size->width;
    base_info.height = video_size->height;
    base_info.bit_width = XMEDIA_VIDEO_DATA_WIDTH_8;
    base_info.cmp_mode = XMEDIA_VIDEO_COMPRESS_MODE_NONE;
    base_info.align = 16;
    base_info.video_fmt = XMEDIA_VIDEO_FMT_LINEAR;
    base_info.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YUV_SEMIPLANAR_420;

    ret = xmedia_vb_get_buffer_config(&base_info, &vb_cal_cfg);
    CHECK_RET(ret, "xmedia_vb_get_buffer_config failed!");

    pool_config.block_size = vb_cal_cfg.vb_size;
    pool_config.block_cnt = 1;
    pool_config.map_mode = XMEDIA_VB_MAP_MODE_NONE;

    *pool_id = xmedia_vb_create_pool(&pool_config);
    if (VB_INVALID_POOLID == *pool_id) {
        SAMPLE_PRT("xmedia vb create pool size[%d] failed!\n", vb_cal_cfg.vb_size);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_svp_destroy_pool(xmedia_u32 pool_id)
{
    if (VB_INVALID_POOLID != pool_id) {
        (xmedia_void)xmedia_vb_destroy_pool(pool_id);
    }

    return XMEDIA_SUCCESS;
}

xmedia_void *sample_vcl_svp_proc(xmedia_void* p)
{
    xmedia_s32 ret;
    xmedia_s32 vpss_pipe = 0;
    xmedia_s32 vpss_chn = 1;
    xmedia_s32 milli_sec = 2000;
    xmedia_u32 pool_id = VB_INVALID_POOLID;
    xmedia_s32 pre_target_num[VCL_SVP_MAX_HANDLE_NUM] = {0};
    xmedia_char thread_name[64] = {0};
    xmedia_video_size video_size;
    xmedia_svp_input_image svp_src_img;
    xmedia_video_frame_info video_frame;
    sample_vcl_svp_buf_info buf_info;
    sample_vcl_svp_config *svp_cfg = (sample_vcl_svp_config *)p;

    snprintf(thread_name, sizeof(thread_name) - 1, "vcl_svp_proc");
    prctl(PR_SET_NAME, (xmedia_ulong)(uintptr_t)thread_name, 0, 0, 0);

    video_size.width  = SAMPLE_VCL_SVP_WIDTH;
    video_size.height = SAMPLE_VCL_SVP_HEIGHT;
    ret = sample_vcl_svp_create_pool(&video_size, &pool_id);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("sample_vcl_svp_create_pool failed!\n");
        return NULL;
    }

    while (g_svp_start_flag == XMEDIA_TRUE) {
        ret = xmedia_vpss_acquire_ochn_frame(vpss_pipe, vpss_chn, &video_frame, milli_sec);
        if (XMEDIA_SUCCESS != ret) {
            usleep(50 * 1000);
            continue;
        }

        ret = sample_vcl_svp_get_block(pool_id, &video_size, &buf_info);
        if (XMEDIA_SUCCESS != ret) {
            (xmedia_void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
            continue;
        }

        sample_vcl_svp_fill_frame_info(&video_frame, &buf_info.frame);

        ret = sample_vcl_svp_vgs_scale(&video_frame, &buf_info.frame);
        if (XMEDIA_SUCCESS != ret) {
            (xmedia_void)sample_vcl_svp_release_block(&buf_info);
            (xmedia_void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);
            continue;
        }

        #if SAMPLE_VCL_SAVE_YUV
        static xmedia_u32 count = 0;

        if (count < 10) {
            (xmedia_void)sample_vcl_svp_save_frame(&buf_info, count);
            count++;
        }
        #endif

        svp_src_img.frame = &buf_info.frame;
        for (xmedia_u8 i = 0; i < VCL_SVP_MAX_HANDLE_NUM; i++) {
            if (g_svp_multi_handle[i] != -1) {
                ret = sample_vcl_svp_common_type_process(g_svp_multi_handle[i], &svp_src_img, svp_cfg, &pre_target_num[i]);
                if (ret != XMEDIA_SUCCESS) {
                    SAMPLE_PRT("sample process svp handle[%d] failed with %#x!\n", g_svp_multi_handle[i], ret);
                }
            }
        }

        (xmedia_void)sample_vcl_svp_release_block(&buf_info);
        (xmedia_void)xmedia_vpss_release_ochn_frame(vpss_pipe, vpss_chn, &video_frame);

        usleep(50 * 1000);
    }

    (xmedia_void)sample_vcl_svp_destroy_pool(pool_id);

    SAMPLE_PRT("exit svp thread........\n");
    return NULL;
}

xmedia_s32 sample_vcl_svp_start()
{
    xmedia_s32 ret;
    pthread_attr_t attr;
    sample_vcl_svp_config *svp_cfg = &g_svp_cfg;

    memset(g_svp_multi_handle, -1, sizeof(g_svp_multi_handle));
    ret = sample_vcl_svp_create_detect(g_svp_multi_handle, svp_cfg);
    CHECK_RET(ret, "sample_vcl_svp_create_detect failed!");

    g_svp_start_flag = XMEDIA_TRUE;

    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    pthread_attr_setstacksize(&attr, 0x10000);
    pthread_create(&g_svp_thread, &attr, sample_vcl_svp_proc, svp_cfg);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_svp_stop()
{
    g_svp_start_flag = XMEDIA_FALSE;
    usleep(200000);

    for (xmedia_u8 i = 0; i < VCL_SVP_MAX_HANDLE_NUM; i++) {
        if (g_svp_multi_handle[i] != -1) {
            xmedia_svp_destroy(g_svp_multi_handle[i]);
            g_svp_multi_handle[i] = -1;
        }
    }

    return XMEDIA_SUCCESS;
}


xmedia_s32 sample_vcl_svp_init(sample_vcl_media_cfg *media_cfg, char *mode_path_name, xmedia_float detect_threshold)
{
    xmedia_s32 ret;

    ret = xmedia_svp_init();
    CHECK_RET(ret, "sample vcl svp init failed!");

    g_svp_cfg.media_cfg = media_cfg;
    g_svp_cfg.detect_threshold = detect_threshold;
    strncpy(g_svp_cfg.file_path_name, mode_path_name, VCL_SVP_PATH_MAX_LEN - 1);

    ret = sample_lvgl_init(media_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sample_lvgl_init faild\n");
        goto err;
    }

    return XMEDIA_SUCCESS;

err:
    xmedia_svp_uninit();
    return XMEDIA_FAILURE;
}

xmedia_void sample_vcl_svp_deinit()
{
    xmedia_svp_uninit();
    sample_lvgl_deinit();
}

static xmedia_void rounder_cb(struct _lv_disp_drv_t *disp_drv, lv_area_t *area)
{
    if (area->x2 % 2 == 0 && area->x2 > 0) {
        area->x2++;
    }

    if (area->x1 % 2 != 0 && area->x1 > 0) {
        area->x1--;
    }

    return;
}

lv_obj_t *xcam_lvgl_draw_rect_init()
{
    lv_obj_t *cont;

    cont = lv_obj_create(lv_scr_act());
    if (!cont) {
        SAMPLE_PRT("cont lv_obj_create error\n");
        return NULL;
    }

    lv_obj_set_size(cont, lv_disp_get_hor_res(NULL), lv_disp_get_ver_res(NULL));

    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_opa(cont, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_all(cont, 0, LV_PART_MAIN);
    lv_obj_center(cont);
    lv_obj_update_layout(cont);

    return cont;
}

xmedia_void xcam_lvgl_draw_rect_deinit(lv_obj_t *cont)
{
    if (cont) {
        lv_obj_del(cont);
        cont = NULL;
    } else {
        SAMPLE_PRT("cont not inited\n");
    }
}

xcam_lvgl_rect_t *xcam_lvgl_draw_rect_new(lv_obj_t *cont, lv_palette_t color)
{
    if (!cont) {
        SAMPLE_PRT("Not init rect, call xcam_lvgl_draw_rect_init() first\n");
        return NULL;
    }

    xcam_lvgl_rect_t *rect = (xcam_lvgl_rect_t *)malloc(sizeof(xcam_lvgl_rect_t));
    memset(rect, 0, sizeof(xcam_lvgl_rect_t));

    rect->obj = lv_line_create(cont);
    if (!rect->obj) {
        SAMPLE_PRT("Init rect obj failed\n");
        free(rect);
        rect = NULL;
        return NULL;
    }

    lv_obj_set_style_line_width(rect->obj, 2, 0);
    lv_obj_set_style_line_color(rect->obj, lv_palette_main(color), 0);
    lv_obj_set_style_line_rounded(rect->obj, false, 0);
    lv_obj_set_style_line_opa(rect->obj, 252, 0);

    return rect;
}

xmedia_void xcam_lvgl_draw_rect_delete(xcam_lvgl_rect_t *rect)
{
    if (!rect || !rect->obj) {
        SAMPLE_PRT("Input params[rect] is NULL!!!\n");
        return;
    }

    lv_obj_del(rect->obj);
    free(rect);
    rect = NULL;
}

xmedia_void xcam_lvgl_draw_rect_set(xmedia_s32 svp_handle, sample_vcl_svp_vo_fb_config *vo_fb_cfg, xmedia_s32 rect_no, xmedia_s32 x, xmedia_s32 y, xmedia_s32 width, xmedia_s32 height)
{
    xcam_lvgl_rect_t *rect = vo_fb_cfg->rect[svp_handle][rect_no];

    if (!vo_fb_cfg->cont || !rect || !rect->obj) {
        SAMPLE_PRT("Null Param, check please\n");
        return;
    }

    if (x + width >= lv_disp_get_hor_res(NULL) - 2) {
        width = lv_disp_get_hor_res(NULL) - x - 2;
    }

    if (y + height >= lv_disp_get_ver_res(NULL) - 2) {
        height = lv_disp_get_ver_res(NULL) - y - 2;
    }

    rect->points[0].x = 0;
    rect->points[0].y = 0;
    rect->points[1].x = 0;
    rect->points[1].y = height;
    rect->points[2].x = width;
    rect->points[2].y = height;
    rect->points[3].x = width;
    rect->points[3].y = 0;
    rect->points[4].x = 0;
    rect->points[4].y = 0;

    lv_line_set_points(rect->obj, rect->points, 5);
    lv_obj_set_pos(rect->obj, x, y);
}

xmedia_void* lv_timer_handler_loop(xmedia_void *arg)
{
    SAMPLE_PRT("lv_timer_handler_loop thread pid(%d), tid(%d) \n", getpid(), gettid());

    while(lv_is_initialized()) {
        lv_timer_handler_run_in_period(20);
        usleep(20 * 1000);
    }

    SAMPLE_PRT("exit lv_timer_handler_loop thread........\n");

    return NULL;
}

xmedia_s32 sample_lvgl_init(sample_vcl_media_cfg *media_cfg)
{
    xmedia_s32 i, j, k;
    xmedia_u32 screen_width = 0, screen_height = 0;
    sample_vcl_vo_dev_cfg *vo_dev_cfg = NULL;
    lv_disp_draw_buf_t *disp_buf = NULL;
    sample_vcl_svp_config *svp_cfg = &g_svp_cfg;
    lv_disp_drv_t *disp_drv = NULL;
    lv_disp_t *disp = NULL;
    xcam_lvgl_rect_t *rect;

    /* LittlevGL init */
    lv_init();

    for (i = 0; i < VCL_MAX_PHY_VO_NUM; i++) {
        vo_dev_cfg = &media_cfg->vo_dev_cfg[i];

        if (vo_dev_cfg->vo_en == XMEDIA_FALSE) {
            continue;
        }

        screen_width = vo_dev_cfg->vo_config.layer_config.img_size.width;
        screen_height = vo_dev_cfg->vo_config.layer_config.img_size.height;
        svp_cfg->vo_fb_cfg[i].fb_no = vo_dev_cfg->vo_dev;
        svp_cfg->vo_fb_cfg[i].enable = XMEDIA_TRUE;
        svp_cfg->vo_fb_cfg[i].width_ratio = (xmedia_float)screen_width / SAMPLE_VCL_SVP_WIDTH;
        svp_cfg->vo_fb_cfg[i].height_ratio = (xmedia_float)screen_height / SAMPLE_VCL_SVP_HEIGHT;

        SAMPLE_PRT("vo dev[%d] W(%u) H(%u)!\n", i, screen_width, screen_height);

        /* Linux frame buffer device init */
        xcam_fbdev_init(i, screen_width, screen_height);

        /* Initialize a descriptor for the buffer */
        if (!xcam_fbdev_get_disp_buf1(i)) {
            SAMPLE_PRT("get fb dev display buf failed\n");
            goto err;
        }
        
        disp_buf = &svp_cfg->vo_fb_cfg[i].disp_buf;
        lv_disp_draw_buf_init(disp_buf, (lv_color_t *)xcam_fbdev_get_disp_buf1(i),
            (lv_color_t *)xcam_fbdev_get_disp_buf2(i), xcam_fbdev_get_disp_buf_size(i));

        /* Initialize and register a display driver */
        disp_drv = &svp_cfg->vo_fb_cfg[i].disp_drv;
        lv_disp_drv_init(disp_drv);
        disp_drv->draw_buf = disp_buf;
        if (i == 0) {
            disp_drv->flush_cb = xcam_fbdev_flush_fb0;
        } else if (i == 1) {
            disp_drv->flush_cb = xcam_fbdev_flush_fb1;
        }

        disp_drv->rounder_cb = rounder_cb;
        disp_drv->hor_res = screen_width;
        disp_drv->ver_res = screen_height;
        disp_drv->full_refresh = 1;
        disp = lv_disp_drv_register(disp_drv);

        lv_disp_set_default(disp);
        SAMPLE_PRT("fb[%d] W(%d) H(%d)!\n", i, lv_obj_get_width(lv_scr_act()), lv_obj_get_height(lv_scr_act()));

        /* 设置背景透明 */
        lv_obj_set_style_bg_opa(lv_scr_act(), LV_OPA_TRANSP, LV_PART_MAIN);
        lv_timer_handler();

        svp_cfg->vo_fb_cfg[i].cont = xcam_lvgl_draw_rect_init();
        if (!svp_cfg->vo_fb_cfg[i].cont) {
            SAMPLE_PRT("xcam_lvgl_draw_rect_init error.\n");
            goto err;
        }

        for (j = 0; j < VCL_SVP_MAX_HANDLE_NUM; j++) {
            for (k = 0; k < SAMPLE_VCL_MAX_TARGET_NUM; k++) {
                rect = xcam_lvgl_draw_rect_new(svp_cfg->vo_fb_cfg[i].cont, LV_PALETTE_RED);
                if (!rect) {
                    SAMPLE_PRT("xcam_lvgl_draw_rect_new error.\n");
                    goto err;
                }

                svp_cfg->vo_fb_cfg[i].rect[j][k] = rect;
            }
        }
    }

    return XMEDIA_SUCCESS;

err:
    sample_lvgl_deinit();
    return XMEDIA_FAILURE;
}

xmedia_void sample_lvgl_deinit(xmedia_void)
{
    xmedia_s32 i, j, k;

    /* Linux frame buffer device exit */
    for (i = 0; i < VCL_MAX_PHY_VO_NUM; i++) {
        if (g_svp_cfg.vo_fb_cfg[i].enable == XMEDIA_FALSE) {
            continue;
        }

        for (j = 0; j < VCL_SVP_MAX_HANDLE_NUM; j++) {
            for (k = 0; k < SAMPLE_VCL_MAX_TARGET_NUM; k++) {
                xcam_lvgl_draw_rect_delete(g_svp_cfg.vo_fb_cfg[i].rect[j][k]);
            }
        }

        xcam_lvgl_draw_rect_deinit(g_svp_cfg.vo_fb_cfg[i].cont);
        xcam_fbdev_exit(g_svp_cfg.vo_fb_cfg[i].fb_no);
    }

    /* LittlevGL deinit */
    lv_deinit();

    return;
}

xmedia_void start_loop_lvgl_timer_handler()
{
    pthread_t tid;

    pthread_create(&tid, NULL, lv_timer_handler_loop, NULL);

    return;
}

