#ifndef __ADAS_TASK_H__
#define __ADAS_TASK_H__

#include <stdio.h>
#include <string.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

// ADAS调试打印开关 - 设为1开启所有调试打印，设为0关闭
#ifndef SQ_ADAS_DEBUG_PRINT
#define SQ_ADAS_DEBUG_PRINT 0
#endif

#if SQ_ADAS_DEBUG_PRINT
#define SQ_ADAS_DBG_PRT(fmt...)   \
        do {\
            printf("[%s]-%d: ", __FUNCTION__, __LINE__);\
            printf(fmt);\
        } while(0)
#else
#define SQ_ADAS_DBG_PRT(fmt...)   do {} while(0)
#endif

#define SVP_LANE_ROW_SCORE_NUM 100
#define SVP_LANE_COL_SCORE_NUM 100
#define SVP_LANE_INPUT_IMG_WIDTH 640
#define SVP_LANE_INPUT_IMG_HIGHT 360
#define SVP_LANE_CROP_IMG_HIGHT 288
// SQ_ADAS专用尺寸定义（YOLOv5 + 车道线检测）
#define SVP_SQ_ADAS_LANE_INPUT_IMG_WIDTH 640
#define SVP_SQ_ADAS_LANE_INPUT_IMG_HIGHT 360
#define SVP_SQ_ADAS_LANE_CROP_IMG_HIGHT 360
#define SVP_PLATE_IMG_WIGTH 512
#define SVP_PLATE_IMG_HIGHT 288
#define SVP_FIT_MAX_RESIDUALS 15
#define SVP_FIT_MIN_NUM 7
#define SVP_LANE_LOCAL_WIDTH 5
#define SVP_ENET_INPUT_IMG_WIDTH 640
#define SVP_ENET_INPUT_IMG_HIGHT 360

typedef struct {
    xmedia_npu_model npu_model;
} svp_lane_info;

typedef struct {
    xmedia_npu_model npu_model;
} svp_enet_info;

typedef struct {
    xmedia_npu_model npu_model;
} svp_ai_isp_info;

typedef struct {
    svp_lane_info *lane_info;
    svp_enet_info *enet_info;
    svp_ai_isp_info *isp_info;
    detect_param *plate_detect_info;
    detect_param *car_detect_info;
    detect_param *person_detect_info;
    detect_param *nmv_detect_info;
    xmedia_svp_adas_distance_attr dist_attr;
} xmedia_svp_adas_information;

typedef struct {
    xmedia_svp_task_cfg cfg;
    xmedia_svp_adas_information info;
    xmedia_void *priv;
} xmedia_svp_adas_context;

xmedia_s32 adas_init(xmedia_void *context, const xmedia_svp_task_cfg cfg);

xmedia_s32 adas_uninit(xmedia_void *context);

xmedia_s32 adas_set_attr(xmedia_void *context, const xmedia_svp_adas_attr *task_attr);

xmedia_s32 adas_get_attr(xmedia_void *context, xmedia_svp_adas_attr *task_attr);

xmedia_s32 adas_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_adas_result *output);

#ifdef __cplusplus
}
#endif

#endif
