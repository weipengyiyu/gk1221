#ifndef __SVP_GESTURE_RECOGNITION__
#define __SVP_GESTURE_RECOGNITION__

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <memory.h>
#include <math.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp_quantize.h"
#include "svp_comm.h"
#include "persptrans.h"
#include "yolov8.h"
#include "svp_bytetracker.h"
#include "persptrans.h"
#include "libalg_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define XMEDIA_SVP_GESTURE_MODEL_NUM 2
#define GESTURE_THRES 0.85// 手势识别阈值
#define GESTURE_CLASS 18 // 手势类别数量

// 模型输出序号
#define GESTURE_OK 5
#define GESTURE_PALM 8
#define GESTURE_THUMB 14
#define GESTURE_V 17
#define GESTURE_RESIZE_OUTPUT_IMG_WIDE_1920 1920
#define GESTURE_RESIZE_OUTPUT_IMG_HIGH_1920 1920
#define GESTURE_RESIZE_OUTPUT_IMG_WIDE_192 192
#define GESTURE_RESIZE_OUTPUT_IMG_HIGH_192 192
#define GESTURE_BEST_OUTPUT_IMG_WIDE 96
#define GESTURE_BEST_OUTPUT_IMG_HIGH 96
#define PI 3.1415926
#define GESTURE_KEYPOINT_LEN 2
#define GESTURE_MAX_STORE_NUM 100

typedef struct {
    detect_param     *gesture_detect_attr;
    keypoint_attr    *gesture_keypoint_attr;
    recognition_attr *gesture_recognition_attr;
    xmedia_u64       luma_thres;
    ive_sobel_attr   *sobel_attr;
    face_pose_attr   pose_attr;
    xmedia_bool      debug_enable;
    FILE *           debug_file;
} xmedia_svp_gesture_module;

typedef struct {
    xmedia_s32 gesture_tracker_id;
    xmedia_svp_class_gesture_type gesture_class;
} xmedia_svp_gesture_alarm;

xmedia_s32 gesture_module_init(xmedia_svp_gesture_module *mod, const xmedia_svp_gesture_model *model);

xmedia_s32 gesture_module_uninit(xmedia_svp_gesture_module *mod);

xmedia_float calculate_angle(xmedia_s32 cx1, xmedia_s32 cy1, xmedia_s32 cx2, xmedia_s32 cy2);

xmedia_s32 svp_gesture_process(xmedia_svp_gesture_module *mod, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_gesture_result_info *result,
    xmedia_svp_detect_result_info *tracker_result);

xmedia_s32 alg_crop_gesture_fast(const xmedia_svp_input_image *input_img, xmedia_void *input_viraddr,
    xmedia_svp_rect *gesture_rect, xmedia_video_frame_info *output_frame, xmedia_float angle, xmedia_s32 index,
    xmedia_u32 target_num);

xmedia_void svp_gesture_store(xmedia_svp_gesture_result_info *result, xmedia_svp_detect_result_info *tracker_result);

#ifdef __cplusplus
}
#endif

#endif
