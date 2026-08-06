#ifndef __SVP_COMM__
#define __SVP_COMM__

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <pthread.h>

#include "svp_nms.h"
#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "xmedia_svp_quantize.h"
#include "svp_core.h"

#include "xmedia_venc.h"
#include "xmedia_sys.h"
#include "xmedia_vgs.h"
#include "xmedia_tde.h"
#include "xmedia_isp.h"
#include "xmedia_ive.h"

#ifdef __cplusplus
extern "C" {
#endif

// yolov5输出层数
#define LAYER_MAX_NUM  10
#define LAYER_MIN_NUM  3
#define LAYER_NUM_FOUR 4

// bytetracker
#define SVP_STD_POSITION                  (1.0f / 20.0f)
#define SVP_STD_VELOCITY                  (1.0f / 160.0f)
#define SVP_MAX_LOST_COUNT                10
#define SVP_TRACKER_HIGH_SCORE_THRESHOLD 0.5f
#define SVP_ACTIVATED_TRACKER_THRESHOLD   0.1f
#define SVP_TRACKED_TRACKER_THRESHOLD     0.1f
#define SVP_UNACTIVATED_TRACKER_THRESHOLD 0.1f
#define SVP_TRACK_AGE_THRESHOLD 3

// 卡尔曼滤波矩阵
#define SVP_KALMAN_FILTER_X 8
#define SVP_KALMAN_FILTER_Y 4
#define SVP_KALMAN_FILTER_STATE 1

// 每层feature_map对应的anchor
#define ANCHOR_NUM 3

// 模型输入默认分辨率
#define INPUT_DEFAULT_WIDE 640
#define INPUT_DEFAULT_HIGH 360
// 模型输入720P分辨率
#define INPUT_720P_WIDE 1280
#define INPUT_720P_HIGH 720

#define CLASSIFY_DEFAULT_THR 0.5f

// 模型检测类型数量
#define DETECTION_MODEL_SINGLE 1
#define DETECTION_MODEL_DOUBLE 2
#define DETECTION_MODEL_MULTI  3
#define DETECTION_MODEL_SIX 6
#define DETECTION_MODEL_MAX  300

// 默认检测阈值
#define DEFAULT_DETECT_THRESHOLD 0.25f
// 默认IOU阈值
#define DEFAULT_IOU_THRESHOLD 0.45f
// 分类器默认阈值
#define DEFAULT_CLASSIFIER_THRESHOLD 0.01f

#define SVP_MIN_RECT_WIDTH 16
#define SVP_MIN_RECT_HEIGHT 16
#define SVP_SKIN_COLOR_MIN_V_VALUE 131
#define SVP_SKIN_COLOR_MAX_V_VALUE 155
#define SVP_SKIN_COLOR_MIN_U_VALUE 107
#define SVP_SKIN_COLOR_MAX_U_VALUE 127

#define SVP_FACE_PIXEL_NUM 200

#define SVP_MAX_FRAME_WIDTH        4096 /* CNcomment: 输入图像最大宽 */
#define SVP_MIN_FRAME_WIDTH        8    /* CNcomment: 输入图像最小宽 */
#define SVP_MAX_FRAME_HEIGHT       2160 /* CNcomment: 输入图像最大高 */
#define SVP_MIN_FRAME_HEIGHT       8    /* CNcomment: 输入图像最小高 */

#define SVP_SMART_CLASS_MAX 2
#define SVP_MODEL_TYPE_PEOPLE 0
#define SVP_MODEL_TYPE_FACE 1

#define SVP_DIV_0_TO_1(a)   ((0 == (a)) ? 1 : (a))
#define SVP_PEOPLE_INDEX 0
#define SVP_FACE_INDEX 1
#define SVP_YUV_SIZE 3
#define SVP_MOV_ACCURACY_ONE 1
#define SVP_MAX_CAL_LUMA_RECT_NUM 5   /* 最大支持计算5个框的亮度信息 */
#define SVP_FACE_IN_PEO_ACCURACY 10

#define SVP_HW_RATIO_MIN 1500
#define SVP_HW_RATIO_MAX 4096
#define SVP_HEIGHT_WIDTH_RATIO_MIN 3072
#define SVP_HEIGHT_WIDTH_RATIO_MAX 4096

#define SVP_FACE_RECT_FD_X_COEF 4
#define SVP_FACE_RECT_FD_Y_COEF 2
#define SVP_FACE_RECT_FD_W_COEF 12
#define SVP_FACE_RECT_FD_H_COEF 16

#define SVP_FACE_RECT_PD_X_COEF 4
#define SVP_FACE_RECT_PD_Y_COEF 5
#define SVP_FACE_RECT_PD_W_COEF 12
#define SVP_FACE_RECT_PD_H_COEF 10

#define SVP_FACE_RECT_BASE_COEF 20

// 稳定框算法系数
#define SVP_IOU_STABLE_THRESH_UPPER   0.85f
#define SVP_IOU_STABLE_THRESH_MIDDLE  0.7f
#define SVP_STABLE_HORIZONTAL_FACTOR 6
#define SVP_STABLE_VERTICAL_FACTOR 5
#define SVP_UNIFORM_FACTOR_A 2
#define SVP_UNIFORM_FACTOR_B 3
#define SVP_STABLE_HISTORY_RATIO 0.8f
#define SVP_STABLE_CURRENT_RATIO 0.2f

// 限制目标框最大范围
#define MAX_BOX_LIMIT_AREA (640.0f * 360.0f)
// 人脸框宽高比限制
#define SVP_W_RATIO_H_LIMIT_HIGH    (3.0f / 2.0f)
#define SVP_W_RATIO_H_LIMIT_LOW     (2.0f / 3.0f)

// 静态目标过滤
#define SVP_TO_MOTION_THRES       0.5f
#define SVP_TO_STILLNESS_THRES    0.9f
#define SVP_MOVEMENT_FPS_THRES    6
#define SVP_MOVELESS_COUNT        20
#define SVP_MOTION_REFRESH_TIME   10000
#define SVP_S_TO_MS_UNIT          1000LLU
#define SVP_NS_TO_MS_UNIT         1000000LLU

// 区域报警
#define SVP_ROI_THRESHOLD 0.7f

#define FR_ADAPT_SOBEL_RESIZE 64
#define FR_ADAPT_SOBEL_INPUT 48
#define FR_IVE_SOBLE_DEFAULT 20

// sigmoid 查表法
#define TABLE_SIZE 100000
#define TABLE_MIN   (-100.0f)
#define TABLE_MAX   (100.0f)
#define TABLE_200   (200.0f)
#define UNSIGNED_8_BIT_NUM 256

// 口罩检测系数
#define SVP_MASK_INPUT_WIDE 48
#define SVP_MASK_INPUT_HIGH 48
#define SVP_MASK_INPUT_SIZE (48 * 48 * 3 / 2)

// 口罩阈值
#define SVP_MASK_DETECT_THRESHOLD 0.8f
#define SVP_MASK_MIN_SIDE 20

// VGS大小限制
#define VGS_LIMIT_MIN_INIMG_W 16
#define VGS_LIMIT_MIN_INIMG_H 16

typedef struct{
    xmedia_float x;
    xmedia_float y;
} xmedia_vector;

typedef struct {
    xmedia_float x1;
    xmedia_float y1;
    xmedia_float x2;
    xmedia_float y2;
} Line;

typedef struct {
    xmedia_svp_point anchors[LAYER_MAX_NUM][ANCHOR_NUM];   // 锚点值
    xmedia_s32 layer_num;                                 // 锚点层数
} xmedia_svp_detect_anchors;

typedef struct {
    xmedia_float x; /* 中心点坐标x */
    xmedia_float y; /* 中心点坐标y */
    xmedia_float a; /* 宽高比 */
    xmedia_float h; /* 高度 */
} svp_kalman_measure;

typedef struct {
    xmedia_float state[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_STATE];
    xmedia_float R[SVP_KALMAN_FILTER_Y][SVP_KALMAN_FILTER_Y]; // 测量噪声矩阵 不需要保存
    xmedia_float K[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_Y]; // 卡尔曼增益
    xmedia_float H[SVP_KALMAN_FILTER_Y][SVP_KALMAN_FILTER_X]; // 观测矩阵
    xmedia_float P[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 协方差矩阵
    xmedia_float F[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 状态转移矩阵
    xmedia_float Q[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 运动噪声矩阵 不需要保存
} svp_kalman_filter;

typedef enum {
    SVP_TRACKER_STATE_NEW = 0,     // 新轨迹
    SVP_TRACKER_STATE_TRACKED,     // 跟踪成功
    SVP_TRACKER_STATE_LOST,        // 未跟踪成功
    SVP_TRACKER_STATE_REMOVED,
    SVP_TRACKER_STATE_UNDEFINED
} svp_tracker_state;

typedef struct {
    svp_tracker_state state;
    xmedia_svp_alg_type alg_type;
    xmedia_svp_class_type class_type;
    xmedia_float score;
    xmedia_float classfier_score;
    xmedia_s32 id;
    xmedia_u32 age;
    xmedia_float iou;
    xmedia_u32 lost_count;
    xmedia_svp_rect rect;
    xmedia_svp_rect predicted_rect;
    svp_kalman_filter kalman_filter;
    xmedia_u32 id_wrap_idx;
    xmedia_svp_keypoint keypoint[MAX_DETECT_KEYPOINT_NUM];
} svp_tracker;

typedef struct {
    xmedia_bool enable;
    xmedia_float high_score_thres;
    xmedia_float activated_tracker_thres;
    xmedia_float tracked_tracker_thres;
    xmedia_float unactivated_tracker_thres;
    xmedia_u32 track_age_thres;
    xmedia_u32 num;
    svp_tracker tracker[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT];
} svp_tracklet;

typedef struct {
    xmedia_npu_model npu_model;
    xmedia_float recognition_thres;
} recognition_attr;

typedef struct {
    xmedia_npu_model npu_model;
} emotion_attr;

typedef struct {
    xmedia_float select_score;
    xmedia_npu_model npu_model;
} select_attr;

typedef struct {
    xmedia_npu_model npu_model;
    xmedia_float     keypoint_thres;
} keypoint_attr;

typedef struct {
    xmedia_u32 w;
} alignment_attr;

typedef struct {
    float targetpoints[XMEDIA_SVP_MAX_TARGET_NUM];
    float keypoints[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_char *warpaffine_output;
} svp_warpaffine_pairpack;

typedef struct {
    svp_warpaffine_pairpack warpaffine_pairpack[XMEDIA_SVP_MAX_TARGET_NUM];
} svp_warpaffine_info;

typedef struct {
    xmedia_u8 x_coef;
    xmedia_u8 y_coef;
    xmedia_u8 w_coef;
    xmedia_u8 h_coef;
}svp_rect_cut_coef;

typedef struct {
    xmedia_u32 left;
    xmedia_u32 top;
    xmedia_u32 right;
    xmedia_u32 bottom;
} svp_rect;

typedef struct {
    xmedia_char *img_buffer[2];           /* 帧存地址,img_buffer[0]:y,img_buffer[1]:uv*/
    xmedia_u32 width;                     /* 宽度 */
    xmedia_u32 hight;                     /* 长度 */
} svp_cv_image;

typedef struct {
    xmedia_svp_rect rect;
    xmedia_svp_class_type class_type;
} svp_stable_rect;

typedef struct {
    svp_stable_rect stable_targets[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_u32 num;
} svp_stable_box;

typedef struct {
    xmedia_bool enable;
    xmedia_float max_area;
    xmedia_float min_area;
} svp_box_area_limit;

typedef struct {
    xmedia_bool enable;
    xmedia_float w_edge;
    xmedia_float h_edge;
} svp_box_edge_limit;

typedef enum {
    SVP_MOTION_STATUS_UNKNOWN = 0,
    SVP_MOTION_STATUS_MOVELESS,
    SVP_MOTION_STATUS_MOVEING,
} svp_motion_status;

typedef struct {
    xmedia_svp_rect rect;
    xmedia_svp_class_type class_type;
    svp_motion_status status;
    xmedia_s32 count;
    xmedia_bool flag;
    xmedia_s32 tracker_id;
    xmedia_u64 last_time;
} svp_movement_box;

typedef struct {
    xmedia_s32 sobel_thres;
    xmedia_ive_sobel_ctrl_s stSobelCtrl;
    xmedia_ive_dst_image_s dst_img;
} ive_sobel_attr;

typedef struct {
    xmedia_bool svp_movement_enable;
    xmedia_float to_motion_thres;
    xmedia_float to_stillness_thres;
    xmedia_s32 movement_fps_thres;
    svp_movement_box movement_targets[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT];
    xmedia_u32 num;
} svp_movement_result;

typedef struct {
    xmedia_bool      is_init;
    xmedia_bool      mask_detect_enable;
    xmedia_float     mask_detect_thres;
    xmedia_u64       npu_in_phyaddr;
    svp_cv_image      crop_out_buf;
    svp_cv_image      resize_out_buf;
    xmedia_void     *npu_in_viraddr;
    xmedia_npu_model npu_model;  // npu参数
    xmedia_svp_modules  model;   // 口罩检测的模型信息
} mask_detect_param;

typedef struct {
    xmedia_bool enable;
    xmedia_float roi_thres;
    xmedia_u32 region_num;
    xmedia_svp_rect region_rect[XMEDIA_SVP_MAX_ROI_NUM];
} xmedia_svp_roi;

typedef struct {
    xmedia_u64 img_addr;             /* 物理地址*/
    xmedia_void *vir_addr;           /* 虚拟地址*/
    xmedia_u32 width;                /* 宽度 */
    xmedia_u32 hight;                /* 长度 */
} svp_ive_img;

typedef struct {
    xmedia_u32 w;                           // 模型支持的图像宽度
    xmedia_u32 h;                           // 模型支持的图像高度
    xmedia_u32 num;                         // 模型的检测类别数量
    xmedia_u32 feature[LAYER_MAX_NUM];      // 每个feature_map的大小
    xmedia_u32 output_num;                  // npu输出所有的特征数量
    xmedia_float thres_desig;               // 检测阈值的反sigmoid值
    quanlize_param quanlize[LAYER_MAX_NUM]; // 反量化需要的参数
    xmedia_npu_model model;                 // npu参数
    xmedia_svp_alg_type type;               // 算法类型
    xmedia_svp_detect_base_attr attr;       // 外部可设置及获取的参数
    xmedia_bool low_bitrate_enable[XMEDIA_SVP_MAX_VENC_CHN_NUM];
    xmedia_bool smart_ae_enable[XMEDIA_SVP_MAX_VI_PIPE_NUM];
    svp_stable_box record_result;           // 记录历史框,用于稳定算法
    svp_tracklet tracklet;                  // 用于追踪
    xmedia_svp_detect_anchors anchors;      // 锚点值
    svp_box_area_limit box_area_limit;      // 目标框范围
    svp_box_edge_limit box_edge_limit;
    svp_movement_result movement_result;    // 静态目标过滤
    xmedia_svp_roi roi;                     // 感兴趣区域
    xmedia_svp_sensitive_mode mode;         // 灵敏度模式
    xmedia_u64 cost_time;                   // process接口耗时

    xmedia_bool dup_flag;                   // 是否已加载完模型
    xmedia_svp_modules model_attr;          // 用来保存model的配置信息
    xmedia_bool aov_flag;                   // 是否为aov模型
    xmedia_bool aov_only_target;            // 是否仅判断有无目标
    xmedia_float *sigmoid_table;            // sigmoid查表
    xmedia_float *sigmoid_dequantize_table;
    xmedia_float *sigmoid_dequantize_table_x2;
    xmedia_float *sigmoid_dequantize_table_x6;
    xmedia_float *sigmoid_dequantize_table_x2_sq;
    xmedia_void *private_data;              // 实例私有数据
} detect_param;

#define RECO_FRAME_SIZE 128
#define CLASSIFY_COUNT 7

typedef enum {
    SVP_CLASS_RCNN_PERSON = 1,
    SVP_CLASS_RCNN_CAR = 2,
    SVP_CLASS_RCNN_PET = 3,
    SVP_CLASS_RCNN_BIKER = 4,
    SVP_CLASS_RCNN_MOTORER = 5,
    SVP_CLASS_RCNN_TRICYCLER = 6,
    SVP_CLASS_RCNN_MAX
} svp_class_RCNN_type;

xmedia_void softmax(xmedia_float *arr, xmedia_s32 size, xmedia_float *result_arr);

xmedia_void set_default_detect_param(detect_param *param);

xmedia_s32 mask_detect_init(mask_detect_param *param);

xmedia_s32 mask_detect_deinit(mask_detect_param *param);

xmedia_s32 mask_detect_process(mask_detect_param *param, const xmedia_svp_input_image *input_image,
                                        xmedia_svp_detect_result_info *result);

xmedia_s32 svp_send_info_to_venc(detect_param *param, xmedia_svp_detect_result_info *result,
                                const xmedia_svp_input_image *input_image);
xmedia_s32 svp_update_luma(detect_param *param, xmedia_svp_detect_result_info *result,
                                    const xmedia_svp_input_image *input_image);
xmedia_s32 svp_cal_luma_by_vgs(detect_param *param, const xmedia_svp_input_image *input_image,
                                    xmedia_video_rect *rect, xmedia_u32 rect_num, xmedia_u64 *luma_single);
xmedia_s32 svp_get_roi_result(detect_param *param, xmedia_svp_detect_result_info *result, xmedia_void *other_result);
xmedia_s32 svp_img_crop(const svp_cv_image *input_img, svp_cv_image *output_img, xmedia_u32 x1, xmedia_u32 y1,
                                xmedia_u32 x2, xmedia_u32 y2);
xmedia_s32 svp_img_resize(const svp_cv_image *input_img, svp_cv_image *output_img);
xmedia_s32 svp_vgs_resize(const xmedia_video_frame_info *input_frame, xmedia_video_frame_info *output_frame);
xmedia_s32 ive_sobel_uninit(ive_sobel_attr *sobel_attr);
xmedia_s32 ive_sobel_init(ive_sobel_attr *sobel_attr);
xmedia_s32 ive_sobel_proc(ive_sobel_attr *sobel_attr, svp_cv_image input_img,
                           xmedia_u64 src_phyaddr, xmedia_s32 *ave_gradient);
xmedia_s32 ive_crop(svp_ive_img src_img, svp_ive_img dst_img, xmedia_u32 w_offset, xmedia_u32 h_offset);
xmedia_s32 svp_ive_padding(svp_ive_img src_img, svp_ive_img dst_img, xmedia_u32 right, xmedia_u32 top);
// 判断两条线段是否相交
xmedia_s8 intersection(Line l1, Line l2);
//计算向量叉
xmedia_double cross_product(xmedia_vector v1,xmedia_vector v2);
//向量点乘
xmedia_float dot_product(xmedia_vector v1,xmedia_vector v2);
xmedia_s32 copy_result_data(xmedia_svp_detect_result_info* svp_result,xmedia_svp_detect_result_info copydata);
xmedia_float svp_iou_with_box1(xmedia_svp_detect_result *box1, xmedia_svp_detect_result *box2);

#ifdef __cplusplus
}
#endif

#endif

