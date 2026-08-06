#ifndef __SVP_DEEPSORT__
#define __SVP_DEEPSORT__

#include "svp_comm.h"

#ifdef __cplusplus
extern "C" {
#endif

// deepsort 模型参数
#define DS_MODEL_FEATURE_NUM 128
#define DS_MODEL_INPUT_WIDTH 64
#define DS_MODEL_INPUT_HIGH 128
#define DS_MATCH_FEATURE_NUM 21
#define DS_MAX_TRACE_NUM 10
#define UNUSE_STATE -1
#define INFTY_COST 1e+5

typedef struct {
    xmedia_float state[8][1];
    xmedia_float R[4][4]; // 测量噪声矩阵 不需要保存
    xmedia_float K[8][4]; // 卡尔曼增益
    xmedia_float H[4][8]; // 观测矩阵
    xmedia_float P[8][8]; // 协方差矩阵
    xmedia_float F[8][8]; // 状态转移矩阵
    xmedia_float Q[8][8]; // 运动噪声矩阵 不需要保存
} deepsort_kalman_filter;

typedef enum {
    SVP_TRACKER_STATE_TENTATIVE = 0,    // 不确认状态
    SVP_TRACKER_STATE_CONFIRMED,        // 确认状态
    SVP_TRACKER_STATE_DELETED           // 删除状态
} deepsort_tracker_state;

typedef struct {
    xmedia_float vector[XMEDIA_SVP_MAX_TARGET_NUM][DS_MODEL_FEATURE_NUM];
    xmedia_u32 detection_num;
    xmedia_svp_rect rect[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_u32 unmatch_detection_num;
} deepsort_cur_features;

typedef struct {
    xmedia_float x; /* 中心点坐标x */
    xmedia_float y; /* 中心点坐标y */
    xmedia_float a; /* 宽高比 */
    xmedia_float h; /* 高度 */
} deepsort_kalman_measure;

typedef struct {
    deepsort_tracker_state state;
    xmedia_float track_feature[DS_MATCH_FEATURE_NUM][DS_MODEL_FEATURE_NUM];
    xmedia_float now_feature[DS_MODEL_FEATURE_NUM];
    xmedia_float min_distance_feature[DS_MODEL_FEATURE_NUM];
    xmedia_float score;
    xmedia_s32 id;
    xmedia_u32 age;
    xmedia_u32 time_since_update;
    xmedia_u32 hits;
    xmedia_float iou;
    xmedia_u32 lost_count;
    xmedia_svp_rect rect;
    xmedia_svp_rect predicted_rect;
    deepsort_kalman_filter kalman_filter;
    xmedia_float his_vector[DS_MODEL_FEATURE_NUM];
} xmedia_deepsort_track;

typedef struct {
    xmedia_bool enable;
    xmedia_npu_model  npu_model;        // REID模型
    xmedia_u32 detect_model_width;
    xmedia_u32 detect_model_height;
    xmedia_u32 deepsort_model_width;    // REID模型输入宽
    xmedia_u32 deepsort_model_height;   // REID模型输入高
    svp_cv_image input_ds_model_img;
    xmedia_u64 input_ds_model_img_phy;
    xmedia_deepsort_track* tracks[DS_MAX_TRACE_NUM];
    xmedia_bool track_id_arry[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT];
    xmedia_u32 track_id_idx;
    xmedia_u32 track_num;
    xmedia_u32 confirmed_track_num;
    xmedia_svp_deepsort_attr deepsort_attr;
    xmedia_u32 start_num;               // 刚开始更新特征计数器
    xmedia_float feature_distance;
} xmedia_svp_deepsort_context;

xmedia_s32 deepsort_init(xmedia_svp_deepsort_context *deepsort_context, const xmedia_svp_modules *model);

xmedia_s32 deepsort_deinit(xmedia_svp_deepsort_context *deepsort_context);

xmedia_s32 deepsort_run(xmedia_svp_deepsort_context *deepsort_context,
    xmedia_svp_detect_result_info *detect_targets, const xmedia_svp_input_image *input_img);

#ifdef __cplusplus
}
#endif

#endif
