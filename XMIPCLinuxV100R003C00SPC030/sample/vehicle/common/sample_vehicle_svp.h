/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#ifndef __SAMPLE_VCL_SVP_H__
#define __SAMPLE_VCL_SVP_H__

#include "sample_comm.h"
#include "sample_vehicle_media.h"
#include "lvgl/lvgl.h"
#include "display/xcam_fbdev.h"
#include "xmedia_svp.h"

#define SAMPLE_VCL_SVP_WIDTH   (640)
#define SAMPLE_VCL_SVP_HEIGHT  (360)

#define VCL_SVP_PATH_MAX_LEN    (256)
#define VCL_MAX_PHY_VO_NUM 2
#define VCL_SVP_MAX_HANDLE_NUM 3

// yolov5输出层数
#define SAMPLE_LAYER_MIN_NUM  3
#define SAMPLE_LAYER_NUM_FOUR 4
#define SAMPLE_VCL_MAX_TARGET_NUM (15)

/*** draw rect ***/
typedef struct {
    lv_obj_t *obj;
    lv_point_t points[5];
} xcam_lvgl_rect_t;

typedef struct {
    xmedia_s32 fb_no;
    xmedia_bool enable;
    xmedia_float width_ratio;
    xmedia_float height_ratio;
    lv_disp_drv_t disp_drv;
    lv_disp_draw_buf_t disp_buf;
    lv_obj_t *cont;
    xcam_lvgl_rect_t *rect[VCL_SVP_MAX_HANDLE_NUM][SAMPLE_VCL_MAX_TARGET_NUM];
} sample_vcl_svp_vo_fb_config;

typedef struct {
    sample_vcl_media_cfg *media_cfg;
    char file_path_name[VCL_SVP_PATH_MAX_LEN];
    xmedia_float detect_threshold;
    sample_vcl_svp_vo_fb_config vo_fb_cfg[VCL_MAX_PHY_VO_NUM];
} sample_vcl_svp_config;

xmedia_s32 sample_vcl_svp_init(sample_vcl_media_cfg *media_cfg, char *mode_path_name, xmedia_float detect_threshold);

xmedia_void sample_vcl_svp_deinit(xmedia_void);

xmedia_s32 sample_vcl_svp_start();

xmedia_s32 sample_vcl_svp_stop(xmedia_void);

lv_obj_t *xcam_lvgl_draw_rect_init(xmedia_void);

xmedia_void xcam_lvgl_draw_rect_deinit(lv_obj_t *cont);

xcam_lvgl_rect_t *xcam_lvgl_draw_rect_new(lv_obj_t *cont, lv_palette_t color);

xmedia_void xcam_lvgl_draw_rect_delete(xcam_lvgl_rect_t *rect);

xmedia_void xcam_lvgl_draw_rect_set(xmedia_s32 svp_handle, sample_vcl_svp_vo_fb_config *vo_fb_cfg, xmedia_s32 rect_no, xmedia_s32 x, xmedia_s32 y, xmedia_s32 width, xmedia_s32 height);

xmedia_s32 sample_lvgl_init(sample_vcl_media_cfg *media_cfg);

xmedia_void sample_lvgl_deinit(xmedia_void);

xmedia_void start_loop_lvgl_timer_handler(xmedia_void);

#endif

