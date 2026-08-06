#ifndef __SVP_FACE_RECOGNITION__
#define __SVP_FACE_RECOGNITION__

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <memory.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp_quantize.h"
#include "svp_comm.h"
#include "persptrans.h"
#include "yolov5.h"
#include "svp_bytetracker.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 模型分辨率  */
#define FACE_ALIGN_OUTPUT_IMG_WIDE 112
#define FACE_ALIGN_OUTPUT_IMG_HIGH 112
#define FACE_ALIGN_INPUT_IMG_WIDE 1920
#define FACE_ALIGN_INPUT_IMG_HIGH 1080
#define FACE_REIZE_OUTPUT_IMG_WIDE 48
#define FACE_RESIZE_OUTUT_IMG_HIGH 48

#define FACE_RECOGN_RESULT_VECTOR_OS 512
#define FACE_RECOGN_RESULT_VECTOR_BZ 256

/** 默认人脸优选分数阈值*/
#define FACE_SELECT_THRES 13.0f
/** 人脸优选分数区间*/
#define XMEDIA_SVP_SELECT_MAX_SCORE 20
#define XMEDIA_SVP_SELECT_MIN_SCORE 9


/** 计算人脸亮度 人脸框最大个数 */
#define FR_MAX_CAL_LUMA_TECT_NUM 10
/** 人脸luma区间 */
#define FR_MIN_LUMA 20
#define FR_MAX_LUMA 200

/** fr face pose区间 */
#define FR_MIN_FACE_POSE 1.0f
#define FR_MAX_FACE_POSE 200.0f
#define FR_DEFAULT_FACE_POSE 120.0f

/** ive sobel区间 */
#define FR_MIN_IVE_SOBLE 0
#define FR_MAX_IVE_SOBLE 200

/** 最大人脸面积 */
#define FR_MAX_FACE  360 * 360

/** 人脸luma默认值 */
#define DEFAULT_FACE_LUMA  60

/** 输出debug信息每行大小 */
#define DEBUG_INFO_BUF_SIZE  128

/** 人脸缩放到没有背景、头发 */
#define FR_FACE_RECT_FD_X_COEF 4
#define FR_FACE_RECT_FD_Y_COEF 2
#define FR_FACE_RECT_FD_W_COEF 12
#define FR_FACE_RECT_FD_H_COEF 16
#define FR_FACE_RECT_BASE_COEF 20

/** 关键点默认阈值 */
#define FR_DEFAULT_KEYPOINT_THRES 0.8f

/** 关键点数量 */
#define FR_KEYPOINT_NUM 5

/** 人脸识别最大数量 */
#define FR_MAX_NUM 10

/** 人脸识别删除质量模型暂定3模型 */
#define FR_MODELS_NUM 3

typedef struct {
    xmedia_u32 image_width;
    xmedia_u32 image_height;
    xmedia_u32 image_stride;
    xmedia_u32 image_format;
    xmedia_char *image_buffer;
}alg_image_info;
/*
typedef enum{
    FACE_RECOGNITION,
    FACE_AGE_CLASSIFICATION,
    FACE_MASK_CLASSIFICATION,
    FACE_GLASSES_CLASSIFICATION,
    FACE_DENDER_CLASSIFICATION,
}face_attribute_type;
*/
typedef struct {
    xmedia_svp_point point_arry[FR_KEYPOINT_NUM];
} svp_keypoint_point;

typedef struct {
    detect_param     *fr_detect_attr;
    keypoint_attr    *fr_keypoint_attr;
    alignment_attr   *fr_alignment_attr;
    select_attr      *fr_select_attr;
    recognition_attr *fr_recognition_attr;
    xmedia_u64       luma_thres;
    ive_sobel_attr   *sobel_attr;
    face_pose_attr   pose_attr;
    xmedia_bool      debug_enable;
    face_attribute_type  face_attribute_type;
    FILE *           debug_file;
} xmedia_svp_fr_module;

typedef struct {
    detect_param     *fr_detect_attr;
    keypoint_attr    *fr_keypoint_attr;
    alignment_attr   *fr_alignment_attr;
    recognition_attr *fr_recognition_attr;
    xmedia_u64       luma_thres;
    ive_sobel_attr   *sobel_attr;
    face_pose_attr   pose_attr;
    xmedia_bool      debug_enable;
    FILE *           debug_file;
}
xmedia_svp_face_age_module;

typedef struct {
    detect_param     *fr_detect_attr;
    keypoint_attr    *fr_keypoint_attr;
    alignment_attr   *fr_alignment_attr;
    recognition_attr *fr_recognition_attr;
    emotion_attr     *fr_emotion_attr;
    xmedia_u64       luma_thres;
    ive_sobel_attr   *sobel_attr;
    face_pose_attr   pose_attr;
    xmedia_bool      debug_enable;
    FILE *           debug_file;
}
xmedia_svp_baby_emotion_module;
typedef struct {
    xmedia_u32 x1;
    xmedia_u32 y1;
    xmedia_u32 x2;
    xmedia_u32 y2;
} svp_detect_rect;

typedef struct {
    xmedia_svp_point keypoint_arry[FR_KEYPOINT_NUM];
    svp_detect_rect rect;
    xmedia_s32 tracker_id;
    xmedia_s32 tracker_age;
    xmedia_float score;
    xmedia_float roll;
    xmedia_float yaw;
    xmedia_float pitch;
    xmedia_bool is_pose_filter_out;
    xmedia_float pupil_distance_thre;
} svp_keypoint_targets;

typedef struct {
    svp_keypoint_targets keypoint_targets[FR_MAX_NUM];
    xmedia_u32 after_filter_num;
} svp_keypoint_result_info;


typedef struct {
    xmedia_float score;               // 目标的置信度
    xmedia_s32 tracker_id;
    xmedia_u32 tracker_age;
    svp_detect_rect rect;
} svp_detect_result;

typedef struct {
    xmedia_u32 num;
    svp_point_pairpack alignment_point[FR_MAX_NUM];
    svp_detect_result detect_targets[FR_MAX_NUM];
    svp_cv_image input_align_img;
} svp_alignment_input_data;

typedef struct {
    svp_cv_image align_result[FR_MAX_NUM];
    xmedia_u32 num;
} svp_alignment_output_data;

typedef struct {
    xmedia_float select_score;
    xmedia_s32 tracker_id;
    xmedia_svp_rect rect;
} svp_select_targets;

typedef struct {
    svp_select_targets targets[FR_MAX_NUM];
    xmedia_u32 num;
} svp_select_result_info;

typedef struct {
    xmedia_s32 tracker_id;
    xmedia_float max_score;
    xmedia_u32  count;
    svp_cv_image target_img;
} select_tracker_targets;

typedef struct {
    select_tracker_targets targets[FR_KEYPOINT_NUM * FR_MAX_NUM];
} select_tracker_result_info;

xmedia_s32 fr_module_init(xmedia_svp_fr_module *mod, const xmedia_svp_fr_model *model);
xmedia_s32 fr_module_uninit(xmedia_svp_fr_module *mod);
xmedia_s32 svp_fr_process(xmedia_svp_fr_module *mod, const xmedia_svp_input_image *input_img_small,
                        const xmedia_svp_input_image *input_img_big, xmedia_svp_fr_result_info *result);


#ifdef __cplusplus
}
#endif

#endif
