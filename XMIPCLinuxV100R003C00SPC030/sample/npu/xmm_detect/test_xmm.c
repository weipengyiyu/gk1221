#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <sys/time.h>
#include <math.h>
#include "opencv2/opencv.hpp"
#include <vector>
#include <sys/stat.h>
#include <ctype.h>
#include <cmath>

#include "xmedia_cl.h"
#include "xmedia_mmz.h"
#include "xmedia_sys.h"


// yolov5输出层数
#define LAYER_MAX_NUM  10
#define LAYER_MIN_NUM  3

// bytetracker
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
#define INPUT_DEFAULT_HIGH 640

// 图片大小
#define INPUT_INPUT_WIDE 3840
#define INPUT_INPUT_HIGH 2160

// 模型检测类型数量
#define DETECTION_MODEL_DOUBLE 2
#define DETECTION_MODEL_MAX  300

// 默认检测阈值
#define DEFAULT_DETECT_THRESHOLD 0.25f
// 默认IOU阈值
#define DEFAULT_IOU_THRESHOLD 0.45f
// 分类器默认阈值
#define DEFAULT_CLASSIFIER_THRESHOLD 0.01f

#define XMEDIA_SVP_MAX_VENC_CHN_NUM 16
#define XMEDIA_SVP_MAX_VI_PIPE_NUM 8
#define XMEDIA_SVP_MAX_TARGET_NUM (50u)         // 单帧最多输出的目标个数
#define XMEDIA_SVP_MAX_ROI_NUM 8                // 单帧最多报警区域个数
#define MAX_DETECT_KEYPOINT_NUM (68u)

// 限制目标框最大范围
#define MAX_BOX_LIMIT_AREA (640.0f * 360.0f)

// 静态目标过滤
#define SVP_TO_MOTION_THRES       0.5f
#define SVP_TO_STILLNESS_THRES    0.9f
#define SVP_MOVEMENT_FPS_THRES    6

#define OBJ_CLASS_NUM 17
#define PROP_BOX_SIZE (5 + OBJ_CLASS_NUM)
#define OBJ_NUMB_MAX_SIZE 500

typedef struct {
    xmedia_float x;
    xmedia_float y;
} xmedia_svp_point;

typedef struct {
    xmedia_svp_point anchors[LAYER_MAX_NUM][ANCHOR_NUM];   // 锚点值
    xmedia_s32 layer_num;                                 // 锚点层数
} xmedia_svp_detect_anchors;

static xmedia_svp_detect_anchors yolov5_anchors_three = {
    .anchors = {{{3.43944f, 9.06248f}, {7.82032f, 7.19144f}, {6.98832f, 16.18752f}},
                {{14.90624f, 12.27344f}, {17.28128f, 30.21872f}, {26.45312f, 19.90624f}},
                {{42.03136f, 32.81248f}, {76.87488f, 56.68736f}, {151.62495f, 133.12512f}}},
    .layer_num = LAYER_MIN_NUM,
};

// 每层feature_map的下采样倍数
static const xmedia_s32 k_strides_3layer[LAYER_MIN_NUM] = {8, 16, 32};

// XMIPCLinuxV100R003C00SPC030/source/gmp/usr/svp/include/xmedia_hal/svp_core.h
typedef struct _xmedia_npu_model {
    xmedia_cl_graph graph;
    xmedia_cl_device_id *devices;
    xmedia_cl_context context;
    xmedia_cl_s32 *output_size;
    xmedia_cl_tensor_info_inout output;       // 模型输出相关数据信息
    xmedia_cl_tensor_info_inout input;        // 模型输入相关数据信息
    xmedia_cl_u64 weight_u64phyaddr;
    xmedia_cl_u64 *weight_u64viraddr;
    xmedia_cl_u64 rgb_u64phyaddr;
    xmedia_cl_u64 *rgb_u64viraddr;
    xmedia_s32 *user_count;
    xmedia_cl_u64 output_u64phyaddr;
    xmedia_cl_u64 *output_u64viraddr;
} xmedia_npu_model;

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
    xmedia_float scale;
    xmedia_s32 zp;
} quanlize_param;

// 设置算法类别
typedef enum {
    XMEDIA_SVP_ALG_TYPE_PERSON,                 // 人形检测
    XMEDIA_SVP_ALG_TYPE_FACE,                   // 人脸检测
    XMEDIA_SVP_ALG_TYPE_CAR,                    // 车形检测
    XMEDIA_SVP_ALG_TYPE_PET,                    // 宠物检测
    XMEDIA_SVP_ALG_TYPE_HEAD,                   // 人头检测
    XMEDIA_SVP_ALG_TYPE_ELECTRIC_BICYCLE,       // 电瓶车检测
    XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE,  // 非机动车检测
    XMEDIA_SVP_ALG_TYPE_FACE_RECOGNITION,       // 人脸识别
    XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT,        // 人体关键点检测
    XMEDIA_SVP_ALG_TYPE_FACE_ATTRIBUTE,         // 人脸属性
    XMEDIA_SVP_ALG_TYPE_GESTURE,                // 手势识别
    XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON,        // 周界检测(人)
    XMEDIA_SVP_ALG_TYPE_BOUNDARY_CAR,           // 周界检测(车)
    XMEDIA_SVP_ALG_TYPE_OFF_DUTY,               // 离岗检测
    XMEDIA_SVP_ALG_TYPE_PFS,                    // 客流量检测
    XMEDIA_SVP_ALG_TYPE_FIREWORKS,              // 烟火检测
    XMEDIA_SVP_ALG_TYPE_DMS,                    // DMS检测
    XMEDIA_SVP_ALG_TYPE_PACK,                   // 包裹检测
    XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE,            // 开源模型检测(80类)
    XMEDIA_SVP_ALG_TYPE_LICENSE_PLATE,          // 车牌检测
    XMEDIA_SVP_ALG_TYPE_PERSON_NMV,             // 人非检测
    XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P,        // 人非检测720P
    XMEDIA_SVP_ALG_TYPE_SECOND_STAGE,           // 检测二阶段
    XMEDIA_SVP_ALG_TYPE_MAX,
} xmedia_svp_alg_type;

typedef enum {
    XMEDIA_SVP_CLASS_TYPE_PERSON,               // 人形类别
    XMEDIA_SVP_CLASS_TYPE_FACE,                 // 人脸类别
    XMEDIA_SVP_CLASS_TYPE_CAR,                  // 车形类别
    XMEDIA_SVP_CLASS_TYPE_PET,                  // 宠物类别
    XMEDIA_SVP_CLASS_TYPE_HEAD,                 // 人头类别
    XMEDIA_SVP_CLASS_TYPE_ELECTRIC_BICYCLE,     // 电瓶车类别
    XMEDIA_SVP_CLASS_TYPE_MASK,                 // 口罩类别
    XMEDIA_SVP_CLASS_TYPE_PERSON_KEYPOINT,      // 人体关键点类别
    XMEDIA_SVP_CLASS_TYPE_BIKE,                 // 自行车
    XMEDIA_SVP_CLASS_TYPE_BIKER,                // 骑自行车车的人
    XMEDIA_SVP_CLASS_TYPE_MOTOR,                // 摩托车
    XMEDIA_SVP_CLASS_TYPE_MOTORER,              // 骑摩托车的人
    XMEDIA_SVP_CLASS_TYPE_TRICYCLE,             // 三轮车
    XMEDIA_SVP_CLASS_TYPE_TRICYCLER,            // 骑三轮车的人
    XMEDIA_SVP_CLASS_TYPE_FIREWORKS_FIRE,       // 火
    XMEDIA_SVP_CLASS_TYPE_FIREWORKS_SMOKE,      // 烟
    XMEDIA_SVP_CLASS_TYPE_PACK,                 // 包裹
    XMEDIA_SVP_CLASS_TYPE_LICENSE_PLATE,        // 车牌
    XMEDIA_SVP_CLASS_TYPE_MAX,
} xmedia_svp_class_type;

typedef struct {
    xmedia_float detect_threshold;           // 置信度阈值，建议值0.65f
    xmedia_float classifier_threshold;       // 分类器阈值，建议值0.8f
    xmedia_float iou_threshold;              // iou相交比阈值，建议值0.5f
    xmedia_u32 max_target_num;               // 最大目标数，最大值10
} xmedia_svp_detect_base_attr;

typedef struct {
    xmedia_float x1;
    xmedia_float y1;
    xmedia_float x2;
    xmedia_float y2;
} xmedia_svp_rect;

typedef struct {
    xmedia_svp_rect rect;
    xmedia_svp_class_type class_type;
} svp_stable_rect;

typedef struct {
    svp_stable_rect stable_targets[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_u32 num;
} svp_stable_box;

typedef enum {
    SVP_TRACKER_STATE_NEW = 0,     // 新轨迹
    SVP_TRACKER_STATE_TRACKED,     // 跟踪成功
    SVP_TRACKER_STATE_LOST,        // 未跟踪成功
    SVP_TRACKER_STATE_REMOVED,
    SVP_TRACKER_STATE_UNDEFINED
} svp_tracker_state;

typedef struct {
    xmedia_float state[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_STATE];
    xmedia_float R[SVP_KALMAN_FILTER_Y][SVP_KALMAN_FILTER_Y]; // 测量噪声矩阵 不需要保存
    xmedia_float K[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_Y]; // 卡尔曼增益
    xmedia_float H[SVP_KALMAN_FILTER_Y][SVP_KALMAN_FILTER_X]; // 观测矩阵
    xmedia_float P[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 协方差矩阵
    xmedia_float F[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 状态转移矩阵
    xmedia_float Q[SVP_KALMAN_FILTER_X][SVP_KALMAN_FILTER_X]; // 运动噪声矩阵 不需要保存
} svp_kalman_filter;

typedef struct {
    xmedia_float x;
    xmedia_float y;
    xmedia_float score;
} xmedia_svp_keypoint;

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
    xmedia_bool svp_movement_enable;
    xmedia_float to_motion_thres;
    xmedia_float to_stillness_thres;
    xmedia_s32 movement_fps_thres;
    svp_movement_box movement_targets[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT];
    xmedia_u32 num;
} svp_movement_result;

typedef struct {
    xmedia_bool enable;
    xmedia_float roi_thres;
    xmedia_u32 region_num;
    xmedia_svp_rect region_rect[XMEDIA_SVP_MAX_ROI_NUM];
} xmedia_svp_roi;

typedef enum {
    XMEDIA_SVP_SENSETIVE_NONE,
    XMEDIA_SVP_SENSETIVE_HIGH,
    XMEDIA_SVP_SENSETIVE_LOW,
} xmedia_svp_sensitive_mode;

typedef enum {
    XMEDIA_SVP_MODEL_FILE,                    // 模型文件输入
    XMEDIA_SVP_MODEL_MEM                      // 模型内存输入
} xmedia_svp_model_type;

typedef enum {
    XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP,      // 输入图像格式YUV420SP
    XMEDIA_SVP_INPUTDATA_FORMAT_RGB888,        // 输入图像格式RGB888
    XMEDIA_SVP_INPUTDATA_FORMAT_MAX,
} xmedia_svp_inputdata_format;

typedef struct {
    xmedia_svp_model_type load_mode;                 // 模型加载模式
    xmedia_svp_inputdata_format format;              // 模型输入图像格式
    xmedia_char *pathname;                           // 模型文件
    xmedia_u8 *buf;                                  // 模型存放的内存
    xmedia_u32 len;                                  // 模型的长度
    xmedia_svp_alg_type alg_type;                    // 模型检测类别
    xmedia_void *priv;                               // 模型私有数据
} xmedia_svp_modules;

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

typedef struct {
    xmedia_u32 focal_length_px;
    xmedia_u32 car_limit_angle;
    xmedia_float camera_height;
    xmedia_u32 plate_width;
} xmedia_svp_adas_distance_attr;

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

typedef enum {
    XMEDIA_SVP_TASK_TYPE_UAV,
    XMEDIA_SVP_TASK_TYPE_DMS,
    XMEDIA_SVP_TASK_TYPE_AOV,
    XMEDIA_SVP_TASK_TYPE_ADAS,
    XMEDIA_SVP_TASK_TYPE_AI_ISP,
    XMEDIA_SVP_TASK_TYPE_ENET_LANE,
    XMEDIA_SVP_TASK_TYPE_RCNN,
    XMEDIA_SVP_TASK_TYPE_RCNN_720P,
    XMEDIA_SVP_TASK_TYPE_MAX,
} xmedia_svp_task_type;

typedef struct {
    xmedia_svp_task_type task_type;                  // 任务类型
    xmedia_svp_modules *modules;                     // 模型数据
    xmedia_u8 module_num;                            // 模型数量
    xmedia_void *priv;                               // 私有数据
} xmedia_svp_task_cfg;

typedef struct {
    xmedia_svp_task_cfg cfg;
    xmedia_svp_adas_information info;
    xmedia_void *priv;
} xmedia_svp_adas_context;

typedef struct {
    xmedia_svp_alg_type alg_type;            // 检测类别
    xmedia_svp_class_type class_type;        // 检测结果类别
    xmedia_float detect_score;               // 检测模型结果置信度
    xmedia_float classfier_score;            // 分类器结果置信度
    xmedia_s32 tracker_id;                   // 检测结果追踪id
    xmedia_u32 tracker_age;                  // 检测结果追踪age
    xmedia_float tracker_iou;                // 检测结果追踪iou
    xmedia_svp_rect rect;                    // 检测结果目标框
    xmedia_u32 track_idx_wrap;               // 追踪结果轮数
    xmedia_bool in_or_out;                   // 客流检测时使用，判断点是否在四边形内部
    xmedia_bool special_target;              // 特殊目标
    xmedia_float distance;                   // 检测目标距离
} xmedia_svp_detect_result;

typedef struct {
    xmedia_u32 detect_kpt_num;
    xmedia_svp_keypoint kpt[XMEDIA_SVP_MAX_TARGET_NUM][MAX_DETECT_KEYPOINT_NUM];
} xmedia_svp_detect_keypoint_result_info;

typedef struct {
    xmedia_u32 target_num;                                          // 检测结果数量
    xmedia_svp_detect_result targets[XMEDIA_SVP_MAX_TARGET_NUM*3];  // 检测结果
    xmedia_svp_detect_keypoint_result_info keypoints_result;        // 关键点结果yolov8使用
} xmedia_svp_detect_result_info;

// 定义一个结构体来模拟std::vector的功能
typedef struct {
    float *data;
    int size;
    int capacity;
} FloatVector;

typedef struct {
    int *data;
    int size;
    int capacity;
} IntVector;

// 初始化FloatVector
void initFloatVector(FloatVector *vec) {
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 初始化IntVector
void initIntVector(IntVector *vec) {
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 向FloatVector中添加元素
void pushFloat(FloatVector *vec, float value) {
    if (vec->size == vec->capacity) {
        if (vec->capacity == 0) {
            vec->capacity = 1;
        } else {
            vec->capacity *= 2;
        }
        vec->data = (float *)realloc(vec->data, vec->capacity * sizeof(float));
    }
    vec->data[vec->size++] = value;
}

// 向IntVector中添加元素
void pushInt(IntVector *vec, int value) {
    if (vec->size == vec->capacity) {
        if (vec->capacity == 0) {
            vec->capacity = 1;
        } else {
            vec->capacity *= 2;
        }
        vec->data = (int *)realloc(vec->data, vec->capacity * sizeof(int));
    }
    vec->data[vec->size++] = value;
}

// 释放FloatVector的内存
void freeFloatVector(FloatVector *vec) {
    free(vec->data);
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 释放IntVector的内存
void freeIntVector(IntVector *vec) {
    free(vec->data);
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 检查元素是否在集合中
int isInSet(IntVector *set, int value) {
    for (int i = 0; i < set->size; i++) {
        if (set->data[i] == value) {
            return 1;
        }
    }
    return 0;
}

// 向集合中添加元素
void addToSet(IntVector *set, int value) {
    if (!isInSet(set, value)) {
        pushInt(set, value);
    }
}


#define STD_MAX(a, b) ((a) > (b) ? (a) : (b))
#define STD_MIN(a, b) ((a) > (b) ? (b) : (a))



#define CFREE(a)  \
    if (a) {      \
        free(a);  \
        a = NULL; \
    }


#define ALIGN_BYTE 16
#define DEFAULT_INOUT_NUM 16
#define ALIGN_FUNC(A, ALIGN) \
    ((((A) % (ALIGN)) == 0) ? (A) : ((A) + (ALIGN) - ((A) % (ALIGN))))


// sigmoid 查表法
#define TABLE_SIZE 100000
#define TABLE_MIN   (-100.0f)
#define TABLE_MAX   (100.0f)
#define TABLE_200   (200.0f)
#define UNSIGNED_8_BIT_NUM 256

inline static float __clip(float val, float min, float max)
{
    float f = val <= min ? min : (val >= max ? max : val);
    return f;
}

static float deqnt_affine_to_f32(xmedia_u8 qnt, int32_t zp, float scale)
{
    return (((float)qnt - (float)zp) * scale);
}

static inline xmedia_float desigmoid(xmedia_float x)
{
    return (-log((1.f / (x + 1e-8)) - 1.f));
}

static float CalculateOverlap(float xmin0, float ymin0, float xmax0, float ymax0, float xmin1, float ymin1, float xmax1,
                              float ymax1)
{
    float w = fmax(0.f, fmin(xmax0, xmax1) - fmax(xmin0, xmin1) + 1.0);
    float h = fmax(0.f, fmin(ymax0, ymax1) - fmax(ymin0, ymin1) + 1.0);
    float i = w * h;
    float u = (xmax0 - xmin0 + 1.0) * (ymax0 - ymin0 + 1.0) + (xmax1 - xmin1 + 1.0) * (ymax1 - ymin1 + 1.0) - i;
    return u <= 0.f ? 0.f : (i / u);
}

static int nms(int validCount, FloatVector *outputLocations, IntVector *classIds, IntVector *order, int filterId, float threshold)
{
    for (int i = 0; i < validCount; ++i)
    {
        int n = order->data[i];
        if (n == -1 || classIds->data[n] != filterId)
        {
            continue;
        }
        for (int j = i + 1; j < validCount; ++j)
        {
            int m = order->data[j];
            if (m == -1 || classIds->data[m] != filterId)
            {
                continue;
            }
            float xmin0 = outputLocations->data[n * 4 + 0];
            float ymin0 = outputLocations->data[n * 4 + 1];
            float xmax0 = outputLocations->data[n * 4 + 0] + outputLocations->data[n * 4 + 2];
            float ymax0 = outputLocations->data[n * 4 + 1] + outputLocations->data[n * 4 + 3];

            float xmin1 = outputLocations->data[m * 4 + 0];
            float ymin1 = outputLocations->data[m * 4 + 1];
            float xmax1 = outputLocations->data[m * 4 + 0] + outputLocations->data[m * 4 + 2];
            float ymax1 = outputLocations->data[m * 4 + 1] + outputLocations->data[m * 4 + 3];

            float iou = CalculateOverlap(xmin0, ymin0, xmax0, ymax0, xmin1, ymin1, xmax1, ymax1);

            if (iou > threshold)
            {
                order->data[j] = -1;
            }
        }
    }
    return 0;
}

static int quick_sort_indice_inverse(FloatVector *input, int left, int right, IntVector *indices)
{
    float key;
    int key_index;
    int low = left;
    int high = right;
    if (left < right)
    {
        key_index = indices->data[left];
        key = input->data[left];
        while (low < high)
        {
            while (low < high && input->data[high] <= key)
            {
                high--;
            }
            input->data[low] = input->data[high];
            indices->data[low] = indices->data[high];
            while (low < high && input->data[low] >= key)
            {
                low++;
            }
            input->data[high] = input->data[low];
            indices->data[high] = indices->data[low];
        }
        input->data[low] = key;
        indices->data[low] = key_index;
        quick_sort_indice_inverse(input, left, low - 1, indices);
        quick_sort_indice_inverse(input, low + 1, right, indices);
    }
    return low;
}

xmedia_void set_default_detect_param(detect_param *param)
{
    xmedia_u32 i;

    if (param) {
        param->w = INPUT_DEFAULT_WIDE;
        param->h = INPUT_DEFAULT_HIGH;
        param->num = DETECTION_MODEL_MAX;
        param->attr.detect_threshold = DEFAULT_DETECT_THRESHOLD;
        param->attr.iou_threshold = DEFAULT_IOU_THRESHOLD;
        param->attr.max_target_num = XMEDIA_SVP_MAX_TARGET_NUM;
        param->attr.classifier_threshold = DEFAULT_CLASSIFIER_THRESHOLD;
        param->thres_desig = desigmoid(param->attr.detect_threshold);
        param->dup_flag = XMEDIA_FALSE;
        param->aov_flag = XMEDIA_FALSE;
        param->aov_only_target = XMEDIA_FALSE;
        param->box_area_limit.enable = XMEDIA_FALSE;
        param->box_area_limit.max_area = MAX_BOX_LIMIT_AREA;
        param->box_area_limit.min_area = 0;
        param->box_edge_limit.enable = XMEDIA_FALSE;
        param->box_edge_limit.w_edge = 0;
        param->box_edge_limit.h_edge = 0;
        memset(&param->tracklet, 0, sizeof(svp_tracklet));
        param->tracklet.enable = XMEDIA_TRUE;
        param->tracklet.high_score_thres = SVP_TRACKER_HIGH_SCORE_THRESHOLD;
        param->tracklet.activated_tracker_thres = SVP_ACTIVATED_TRACKER_THRESHOLD;
        param->tracklet.tracked_tracker_thres = SVP_TRACKED_TRACKER_THRESHOLD;
        param->tracklet.unactivated_tracker_thres = SVP_UNACTIVATED_TRACKER_THRESHOLD;
        param->tracklet.track_age_thres = SVP_TRACK_AGE_THRESHOLD;
        memset(&param->movement_result, 0, sizeof(svp_movement_result));
        param->movement_result.svp_movement_enable = XMEDIA_FALSE;
        param->movement_result.to_motion_thres = SVP_TO_MOTION_THRES;
        param->movement_result.to_stillness_thres = SVP_TO_STILLNESS_THRES;
        param->movement_result.movement_fps_thres = SVP_MOVEMENT_FPS_THRES;
        param->movement_result.num = (XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);
        param->roi.enable = XMEDIA_FALSE;
        for (i = 0; i < XMEDIA_SVP_MAX_VENC_CHN_NUM; i++) {
            param->low_bitrate_enable[i] = XMEDIA_FALSE;
        }
        for (i = 0; i < XMEDIA_SVP_MAX_VI_PIPE_NUM; i++) {
            param->smart_ae_enable[i] = XMEDIA_FALSE;
        }
        for (i = 0;i < XMEDIA_SVP_MAX_TARGET_NUM; i++) {
            memset(&param->record_result.stable_targets[i].rect, 0,
                            sizeof(param->record_result.stable_targets[i].rect));
        }
    }
}


xmedia_s32 init_sigmoid_table(detect_param* param)
{
    xmedia_float step = TABLE_200 / TABLE_SIZE;
    xmedia_float x = TABLE_MIN;
    xmedia_u32 i;
    param->sigmoid_table = (xmedia_float *)calloc(TABLE_SIZE, sizeof(xmedia_float));
    // CHECK_CALLOC_RETURN_ERROR(param->sigmoid_table);

    for (i = 0; i < TABLE_SIZE; i++) {
        *(param->sigmoid_table + i) = 1.0f / (1.0f + exp(-x));
        x += step;
    }

    return XMEDIA_SUCCESS;
}

static inline xmedia_float sigmoid(xmedia_float* sigmoid_table, xmedia_float x)
{
    xmedia_u32 lower_index;
    xmedia_float index, fraction, lower_result, result;

    if ((x >= TABLE_MIN) && (x <= TABLE_MAX)) {
        index = (x + TABLE_MAX) * TABLE_SIZE / TABLE_200;
        lower_index = (xmedia_u32)index;
        fraction = index - lower_index;
        lower_result = *(sigmoid_table + lower_index);
        result = *(sigmoid_table + lower_index + 1);

        return (lower_result + fraction * (result - lower_result));
    }

    return (1.f / (1.f + exp(-x)));
}

static inline xmedia_float inv_sigmoid(xmedia_float x)
{
    return log(1.f / x - 1);
}

// XMIPCLinuxV100R003C00SPC030/source/gmp/usr/svp/include/common/xmedia_svp_quantize.h
/**
 * @brief 量化(浮点到定点)
 *
 * @param data
 * @param scale
 * @param zp
 * @return xmedia_u8
 */
static inline xmedia_u8 quantize(xmedia_float data, xmedia_float scale, xmedia_s32 zp)
{
    return STD_MIN(255, STD_MAX(0, round(data / scale + zp)));
}

/**
 * @brief 反量化(定点到浮点)
 *
 * @param data
 * @param scale
 * @param zp
 * @return xmedia_float
 */
static inline xmedia_float dequantize(xmedia_u8 data, xmedia_float scale, xmedia_s32 zp)
{
    return (xmedia_float)(scale * (data - zp));
}


// XMIPCLinuxV100R003C00SPC030/source/gmp/usr/svp/src/common/svp_comm.c
xmedia_void softmax(xmedia_float *arr, xmedia_s32 size, xmedia_float *result_arr)
{

    xmedia_double sum = 0.0;

    for (xmedia_s32 i = 0; i < size; i++) {
        sum += exp(arr[i]);
    }

    for (xmedia_s32 i = 0; i < size; i++) {
        result_arr[i] = exp(arr[i]) / sum;
    }
}

xmedia_s32 svp_get_detect_result_yolov5_open(detect_param *param, xmedia_svp_detect_result_info *result, const xmedia_svp_detect_anchors anchors_yaml)
{
    xmedia_s32 i, j, k, l, validCount = 0;
    xmedia_u32 offset;
    xmedia_u8 *addr, conf_u8;
    xmedia_float box_x, box_y, box_w, box_h;
    /*
    std::vector<float> filterBoxes;
    std::vector<float> objProbs;
    std::vector<int> classId;
    */
    FloatVector filterBoxes;
    FloatVector objProbs;
    IntVector classId;

    initFloatVector(&filterBoxes);
    initFloatVector(&objProbs);
    initIntVector(&classId);
   // object_detect_result_list *od_results;
    xmedia_s32 zp;
    xmedia_float scale;

    int grid_h, grid_w,stride;
    int grid_len;
    for (i = 0; i < 3; i++) {
        addr = (xmedia_u8 *)param->model.output.tensor[i].addr;
        grid_h = param->model.output.tensor[i].shape.dims[2];
        grid_w = param->model.output.tensor[i].shape.dims[3];
        stride = param->h / grid_h;
        grid_len = grid_h * grid_w;
        zp = param->quanlize[i].zp;
        scale = param->quanlize[i].scale;
        //param->thres_desig

        for (j = 0; j < 3; j ++) {
            for (k = 0; k < grid_h; k ++) {
                for (l = 0; l < grid_w; l ++) {
                    conf_u8 = addr[(PROP_BOX_SIZE * j + 4) * grid_len + k * grid_w + l];
                    xmedia_float conf_float = sigmoid(param->sigmoid_table, (deqnt_affine_to_f32(conf_u8, zp, scale)));
                    if (conf_float > param->attr.detect_threshold) {
                        offset = (PROP_BOX_SIZE * j) * grid_len + k * grid_w + l;
                        xmedia_u8 *in_ptr = addr + offset;
                        box_x = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(*in_ptr, zp, scale))) * 2.0 - 0.5;
                        box_y = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[grid_len], zp, scale))) * 2.0 - 0.5;
                        box_w = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[2 * grid_len], zp, scale))) * 2.0;
                        box_h = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[3 * grid_len], zp, scale))) * 2.0;

                        box_x = (box_x + l) * (float)stride;
                        box_y = (box_y + k) * (float)stride;
                        box_w = box_w * box_w * (float)anchors_yaml.anchors[i][j].x;
                        box_h = box_h * box_h * (float)anchors_yaml.anchors[i][j].y;
                        box_x -= (box_w / 2.0);
                        box_y -= (box_h / 2.0);

                        xmedia_u8 maxClassProbs = in_ptr[5 * grid_len];
                        int maxClassId = 0;

                        for (int cla = 1; cla < OBJ_CLASS_NUM; ++cla) {
                            xmedia_u8 prob = in_ptr[(5 + cla) * grid_len];
                            if (prob > maxClassProbs)
                            {
                                maxClassId = cla;
                                maxClassProbs = prob;
                            }
                        }

                        xmedia_float final_conf = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(maxClassProbs, zp, scale))) * sigmoid(param->sigmoid_table, (deqnt_affine_to_f32(conf_u8, zp, scale)));

                        if (final_conf > param->attr.detect_threshold) {
                            /*
                            objProbs.push_back((deqnt_affine_to_f32(maxClassProbs, zp, scale)) *
                                (deqnt_affine_to_f32(conf_u8, zp, scale)));
                            classId.push_back(maxClassId);
                            validCount++;
                            filterBoxes.push_back(box_x);
                            filterBoxes.push_back(box_y);
                            filterBoxes.push_back(box_w);
                            filterBoxes.push_back(box_h);
                            */
                            pushFloat(&objProbs, final_conf);
                            pushInt(&classId, maxClassId);
                            validCount++;
                            pushFloat(&filterBoxes, box_x);
                            pushFloat(&filterBoxes, box_y);
                            pushFloat(&filterBoxes, box_w);
                            pushFloat(&filterBoxes, box_h);
                        }
                    } else {
                    }
                }
            }
        }
    }

    if (validCount <= 0)
    {
        return 0;
    }

    IntVector indexArray;
    initIntVector(&indexArray);
    for (int i = 0; i < validCount; ++i)
    {

        pushInt(&indexArray, i);
    }
    quick_sort_indice_inverse(&objProbs, 0, validCount - 1, &indexArray);

    IntVector class_set;
    initIntVector(&class_set);

    for (int i =0; i < classId.size; i ++)
    {
        addToSet(&class_set, classId.data[i]);
    }

    for (int i = 0; i < class_set.size; i ++)
    {
        int c = class_set.data[i];
        nms(validCount, &filterBoxes, &classId, &indexArray, c, param->attr.iou_threshold);//对同一类别（c）的候选框进行重叠抑制, 去除高重叠的冗余框，保留置信度最高的框。
    }

    int last_count = 0;
    result->target_num = 0;

    /* box valid detect target */
    for (int i = 0; i < validCount; ++i)
    {
         if (indexArray.data[i] == -1 || last_count >= OBJ_NUMB_MAX_SIZE)
         {
             continue;
         }
        int n = indexArray.data[i];

        float x1 = filterBoxes.data[n * 4 + 0];//letter_box->x_pad=0,letter_box->y_pad=0，letter_box->scale=1，图片不需要调整
        float y1 = filterBoxes.data[n * 4 + 1];
        float x2 = x1 + filterBoxes.data[n * 4 + 2];
        float y2 = y1 + filterBoxes.data[n * 4 + 3];
        int id = classId.data[n];
        float obj_conf = objProbs.data[i];

        result->targets[last_count].rect.x1 = __clip(x1, 0, param->w);
        result->targets[last_count].rect.y1 = __clip(y1, 0, param->h);
        result->targets[last_count].rect.x2 = __clip(x2, 0, param->w);
        result->targets[last_count].rect.y2 = __clip(y2, 0, param->h);
        result->targets[last_count].classfier_score = obj_conf;
        result->targets[last_count].class_type = (xmedia_svp_class_type)id;
        last_count++;
    }
    result->target_num = last_count;
    freeFloatVector(&filterBoxes);
    freeFloatVector(&objProbs);
    freeIntVector(&classId);
    freeIntVector(&indexArray);
    freeIntVector(&class_set);

    return XMEDIA_SUCCESS;
}


// 下面是xmm相关的内存分配和后处理函数
int abs(int num)
{
    return num < 0 ? -num : num;
}

static xmedia_cl_s32 malloc_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout)
{
    inout->tensor = (xmedia_cl_tensor*)malloc(sizeof(xmedia_cl_tensor) * inout->num);
    inout->current_batch = (xmedia_cl_u32*)malloc(sizeof(xmedia_cl_u32) * inout->num);
    inout->tensor_batch = (xmedia_cl_tensor_batch*)malloc(sizeof(xmedia_cl_tensor_batch) * inout->num);

    if (inout->tensor == NULL || inout->current_batch == NULL ||
        inout->tensor_batch == NULL) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    return XMEDIA_CL_SUCCESS;
}

static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout inout)
{
    if (inout.tensor != NULL) {
        free(inout.tensor);
    }
    if (inout.current_batch != NULL) {
        free(inout.current_batch);
    }
    if (inout.tensor_batch != NULL) {
        free(inout.tensor_batch);
    }
}

xmedia_s32 XMEDIA_API_SYS_MmzAlloc_Cached(xmedia_u64 *pu64PhyAddr,
                                          xmedia_void **ppVirAddr,
                                          const xmedia_char *strMmb,
                                          const xmedia_char *strZone,
                                          xmedia_u32 u32Len)
{
    *pu64PhyAddr = xmedia_mmz_alloc(strZone, strMmb, u32Len);
    if (*pu64PhyAddr == 0) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    *ppVirAddr = xmedia_mmz_map(*pu64PhyAddr, u32Len, XMEDIA_TRUE);
    if (*ppVirAddr == NULL) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    return XMEDIA_CL_SUCCESS;
}

xmedia_s32 XMEDIA_API_SYS_MmzFlushCache(xmedia_u64 u64PhyAddr,
                                        xmedia_void *pVirAddr,
                                        xmedia_u32 u32Size)
{
    return xmedia_mmz_flush_cache(u64PhyAddr, pVirAddr, u32Size);
}

xmedia_s32 XMEDIA_API_SYS_MmzFree(xmedia_u64 u64PhyAddr, xmedia_void *pVirAddr)
{
    xmedia_cl_s32 ret;

    ret = xmedia_mmz_unmap(pVirAddr);
    if (ret != XMEDIA_CL_SUCCESS) {
        return -1;
    }

    return xmedia_mmz_free(u64PhyAddr);
}

int main()
{
    void *buff[DEFAULT_INOUT_NUM] = { 0 };
    xmedia_cl_s8 name[64] = { 0 };
    xmedia_cl_u64 u64SrcPhyAddr[4] = { 0 };
    xmedia_char *nocache_buffer_start[4] = { 0 };
    xmedia_cl_s32 output_size[DEFAULT_INOUT_NUM] = { 0 };

    const xmedia_cl_s8 *model = "model/gnn_opensource_yolov5_detect_640x640_rgb888hwc_v0101_20250519.bin";

    xmedia_cl_s32 i = 0, size = 0, ret, err;
    xmedia_cl_graph graph = XMEDIA_NULL;
    xmedia_cl_u32 num_devices = 0, input_num = 0, output_num = 0;
    xmedia_cl_tensor_info_inout input = { 0 }, output = { 0 };
    xmedia_cl_s32 err_code = 0;
    xmedia_cl_context context = XMEDIA_NULL;
    xmedia_cl_device_id *devices = XMEDIA_NULL;
    xmedia_cl_u32 worksize, weightsize, inputsize = 0, outputsize = 0;

    xmedia_npu_model npu_model = { 0 };

    // 读取图片 画点 画线 画文字 保存图片的变量
    cv::Mat src, resize_src;
    std::vector<cv::Mat> channels;
    cv::Mat dst_chw; 
    int8_t* chw_data = NULL;
    std::vector<cv::String> imagePaths;
    std::string original_path;
    size_t last_slash;
    std::string filename;
    std::string save_path;
    std::string result_dir = "result";
    mkdir(result_dir.c_str(), 0777);

    // 画点和线
    cv::Scalar point_color(0, 0, 255);     // 红色点
    cv::Scalar line_color(0, 255, 0);      // 绿色线

    cv::Scalar text_color(0, 0, 255);      // 文本颜色
    char print_text[200];                  // 显示文本 

    detect_param param = {0};

    //公共模块初始化
    ret = xmedia_sys_init(XMEDIA_NULL);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_sys_init err, errno %d\n", ret);
        return ret;
    }
    //运行时初始化
    ret = xmedia_cl_init();
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_init err, errno %d\n", ret);
        goto SYS_EXIT;
    }
    //第一次调用该接口获取设备数量
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, NULL, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        goto ERROR;
    }
    devices =
        (xmedia_cl_device_id *)calloc(num_devices, sizeof(xmedia_cl_device_id));
    if (devices == NULL) {
        printf("calloc err\n");
        ret = XMEDIA_CL_OUT_OF_HOST_MEMORY;
        goto ERROR;
    }
    //第二次调用该接口传递获取到的设备数量申请设备资源
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, devices, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        free(devices);
        xmedia_cl_uninit();
        return ret;
    }
    //创建资源管理的对象
    context = xmedia_cl_create_context(num_devices, devices, &err_code);
    if (err_code != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_create_context err, errno %d\n", ret);
        goto ERROR;
    }

    //从模型文件中查询work和weight的大小
    ret = xmedia_cl_graph_querysize_from_file(model, &worksize, &weightsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        printf("xmedia_cl_graph_querysize_from_file, errno %d\n", ret);
        goto ERROR;
    }
    if (worksize) {
        //根据查询到的大小申请work和weight的内存
        ret = XMEDIA_API_SYS_MmzAlloc_Cached(
            &u64SrcPhyAddr[0], (void **)(&nocache_buffer_start[0]),
            "npu_workspace", NULL, worksize);
        if (XMEDIA_CL_SUCCESS != ret) {
            goto ERROR;
        }
    } else {
        nocache_buffer_start[0] = NULL;
    }
    if (weightsize) {
        ret = XMEDIA_API_SYS_MmzAlloc_Cached(
            &u64SrcPhyAddr[1], (void **)(&nocache_buffer_start[1]),
            "npu_weight", NULL, weightsize);
        if (XMEDIA_CL_SUCCESS != ret) {
            goto ERROR;
        }
    } else {
        nocache_buffer_start[1] = NULL;
    }
    //加载解析模型文件，若是从文件中加载，则model为文件路径，若从内存中加载，则model为内存地址
    ret = xmedia_cl_graph_loadmodel_from_file_withmem(
        &context, model, nocache_buffer_start[0], worksize,
        nocache_buffer_start[1], weightsize, &graph);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_loadmodel err, errno %d\n", ret);
        goto ERROR;
    }

    //第一次调用该接口获取输入数量
    ret = xmedia_cl_graph_get_input(graph, input_num, &input);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_input, errno %d\n", ret);
        goto ERROR;
    }
    if (input.num > DEFAULT_INOUT_NUM) {
        printf("model input num is greater than default value!\n");
        goto ERROR;
    }
    //根据输入数量申请内存
    malloc_inout_tensor_mem(&input);
    input_num = input.num;
    //第二次调用该接口获取输入信息
    ret = xmedia_cl_graph_get_input(graph, input_num, &input);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_input, errno %d\n", ret);
        goto ERROR;
    }
    for(unsigned int tmp_num=0; tmp_num<input_num; tmp_num++)
    {
        printf("input tensor %u:\n", tmp_num);
        printf("\t num: %u\n", input.num);
        printf("\t tensor_id: %u\n", input.tensor[tmp_num].tensor_id);
        printf("\t name: %s\n", input.tensor[tmp_num].name);
        printf("\t size: %u\n", input.tensor[tmp_num].size);
        printf("\t shape: ndims %u[%u,%u,%u,%u], type %u\n", input.tensor[tmp_num].shape.ndims, input.tensor[tmp_num].shape.dims[0], input.tensor[tmp_num].shape.dims[1], input.tensor[tmp_num].shape.dims[2], input.tensor[tmp_num].shape.dims[3], input.tensor[tmp_num].shape.type);
    }

    //第一次调用该接口获取输出数量
    ret = xmedia_cl_graph_get_output(graph, output_num, &output);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_output, errno %d\n", ret);
        goto ERROR;
    }
    if (output.num > DEFAULT_INOUT_NUM) {
        printf("model output num is greater than default value!\n");
        goto ERROR;
    }
    //根据输出数量申请内存
    malloc_inout_tensor_mem(&output);
    output_num = output.num;
    //第二次调用该接口获取输出信息
    ret = xmedia_cl_graph_get_output(graph, output_num, &output);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_output, errno %d\n", ret);
        goto ERROR;
    }

    for(unsigned int tmp_num=0; tmp_num<output_num; tmp_num++)
    {
        printf("output tensor %u:\n", tmp_num);
        printf("\t num: %u\n", output.num);
        printf("\t tensor_id: %u\n", output.tensor[tmp_num].tensor_id);
        printf("\t name: %s\n", output.tensor[tmp_num].name);
        printf("\t size: %u\n", output.tensor[tmp_num].size);
        printf("\t shape: ndims %u[%u,%u,%u,%u], type %u\n", output.tensor[tmp_num].shape.ndims, output.tensor[tmp_num].shape.dims[0], output.tensor[tmp_num].shape.dims[1], output.tensor[tmp_num].shape.dims[2], output.tensor[tmp_num].shape.dims[3], output.tensor[tmp_num].shape.type);
    }

    //计算输入的大小并申请内存
    for (i = 0; i < (int)input.num; i++) {
        size = input.tensor[i].size;
        inputsize += ALIGN_FUNC(size, ALIGN_BYTE);
    }

    ret = XMEDIA_API_SYS_MmzAlloc_Cached(&u64SrcPhyAddr[2],
                                         (void **)(&nocache_buffer_start[2]),
                                         "npu_input", NULL, inputsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        goto ERROR;
    }

    //计算输出的大小并申请内存
    for (i = 0; i < (int)output.num; i++) {
        output_size[i] = output.tensor[i].size;
        outputsize += ALIGN_FUNC(output_size[i], ALIGN_BYTE);
    }
    ret = XMEDIA_API_SYS_MmzAlloc_Cached(&u64SrcPhyAddr[3],
                                         (void **)(&nocache_buffer_start[3]),
                                         "npu_output", NULL, outputsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        goto ERROR;
    }
    
    // 初始化param参数
    set_default_detect_param(&param);
    param.w = 640;
    param.h = 640;
    param.num = DETECTION_MODEL_DOUBLE;
    param.anchors = yolov5_anchors_three;
    for (i = 0; i < (int)output.num; i++) {
        param.quanlize[i].scale = output.tensor[i].quant.scale;
        param.quanlize[i].zp = output.tensor[i].quant.zp;
    }
    ret = init_sigmoid_table(&param);
    if (ret != XMEDIA_SUCCESS) {
        // SVP_TRACE(MODULE_DBG_ERR, "init_sigmoid_table failed \n");
        return XMEDIA_FAILURE;
    }
    param.type = XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE;
    param.thres_desig = desigmoid(param.attr.detect_threshold);
    param.output_num = 0;

    for (i = 0; i < LAYER_MIN_NUM; i++) {
        if (param.type == XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE) {
            param.feature[i] = (param.w / k_strides_3layer[i]) * ((param.h / k_strides_3layer[i]));
        } else {
            param.feature[i] = (param.w / k_strides_3layer[i]) * ((param.h / k_strides_3layer[i]) + 3 - i);
        }
        param.output_num += ANCHOR_NUM * param.feature[i];
    }

    cv::glob("data/*.jpg", imagePaths);
    if (imagePaths.empty()) {
        printf("No images found in data directory!\n");
        goto ERROR;
    }
    printf("Found %zu images to process\n", imagePaths.size());

    // 添加：遍历所有图片
    for (size_t imgIdx = 0; imgIdx < imagePaths.size(); imgIdx++) {
        printf("Processing image %zu/%zu: %s\n", imgIdx + 1, imagePaths.size(), imagePaths[imgIdx].c_str());
        
        // 从原始路径中提取文件名
        original_path = imagePaths[imgIdx];
        last_slash = original_path.find_last_of("/\\");
        filename = (last_slash != std::string::npos) ? 
                            original_path.substr(last_slash + 1) : 
                            original_path;

        // 构建保存路径
        save_path = result_dir + "/" + filename;

        if (access(save_path.c_str(), F_OK) == 0) {
            continue;
        }
        
        src = cv::imread(imagePaths[imgIdx]);
        if (src.empty()) {
            printf("read image failed: %s\n", imagePaths[imgIdx].c_str());
            continue;
        }

        // ============ letterbox 等比例缩放 + padding ============
        xmedia_s32 srcH = src.rows;
        xmedia_s32 srcW = src.cols;
        xmedia_float r = std::min((xmedia_float)INPUT_DEFAULT_HIGH / srcH, (xmedia_float)INPUT_DEFAULT_WIDE / srcW);

        xmedia_s32 newUnpadW = (xmedia_s32)std::round(srcW * r);
        xmedia_s32 newUnpadH = (xmedia_s32)std::round(srcH * r);

        xmedia_float dw = (INPUT_DEFAULT_WIDE - newUnpadW) / 2.0f;
        xmedia_float dh = (INPUT_DEFAULT_HIGH - newUnpadH) / 2.0f;

        // 等比例缩放
        if (srcW != newUnpadW || srcH != newUnpadH) {
            cv::resize(src, resize_src, cv::Size(newUnpadW, newUnpadH), 0, 0, cv::INTER_LINEAR);
        } else {
            resize_src = src.clone();
        }

        // padding
        xmedia_s32 top    = (xmedia_s32)std::round(dh - 0.1f);
        xmedia_s32 bottom = (xmedia_s32)std::round(dh + 0.1f);
        xmedia_s32 left   = (xmedia_s32)std::round(dw - 0.1f);
        xmedia_s32 right  = (xmedia_s32)std::round(dw + 0.1f);

        cv::copyMakeBorder(resize_src, resize_src, top, bottom, left, right, cv::BORDER_CONSTANT, cv::Scalar(114, 114, 114));

        // ============ BGR → RGB ============
        cv::cvtColor(resize_src, resize_src, cv::COLOR_BGR2RGB);

        // ============ HWC → CHW, float32, /255.0 ============
        cv::split(resize_src, channels); // 拆分为3个单通道图像

        dst_chw.create(3, resize_src.rows * resize_src.cols, CV_8S);
        chw_data = dst_chw.ptr<int8_t>();

        // 重新排列数据：CHW格式
        for (int c = 0; c < 3; ++c) {
            const uint8_t* channel_data = channels[c].ptr<uint8_t>();
            for (int i = 0; i < resize_src.rows * resize_src.cols; ++i) {
                chw_data[c * resize_src.rows * resize_src.cols + i] = static_cast<int8_t>(channel_data[i]);
            }
        }

        // 开始计时
        struct timeval t_start, t_end;
        gettimeofday(&t_start, NULL);

        //设置输入，把输入golden数据拷贝到输入地址,每个输入必须设置一次
        for (i = 0; i < (int)input.num; i++) {
            if (i > 0) {
                input.tensor[i].addr = (char*)input.tensor[i - 1].addr + ALIGN_FUNC(size, ALIGN_BYTE);
            } else {
                input.tensor[i].addr = nocache_buffer_start[2];
            }
            size = input.tensor[i].size;

            memset(input.tensor[i].addr, 0,size); //清0防止运行拷贝模式对非拷贝模式的影响

            memset(name, 0, sizeof(name));

            memcpy(input.tensor[i].addr, dst_chw.data, size);

            // printf("input.tensor[%d].addr = %p input size = 0x%x\n", i,
            //        input.tensor[i].addr, size);
        }

        //把输出的golden数据拷贝到内存
        for (i = 0; i < (int)output.num; i++) {
            if (i > 0) {
                output.tensor[i].addr = (char*)output.tensor[i - 1].addr + ALIGN_FUNC(output_size[i - 1], ALIGN_BYTE);
            } else {
                output.tensor[i].addr = nocache_buffer_start[3];
            }

            memset(name, 0, sizeof(name));

            output_size[i] = output.tensor[i].size;

            memset(output.tensor[i].addr, 0, output_size[i]);

            // printf("output.tensor[%d].addr = %p output size = 0x%x\n", i,
            //        output.tensor[i].addr, output_size[i]);
        }

        //在xmm2下，用户需要申请输入地址，输出地址可以动态改变，把输入与输出设置为推理的输入、输出
        ret = xmedia_cl_graph_set_inout(graph, &input, &output);
        if (ret != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_set_inout, errno %d\n", ret);
            goto ERROR_LOOP;
        }

        npu_model.graph = graph;
        npu_model.devices = devices;
        npu_model.context = context;
        npu_model.output_size = output_size;
        npu_model.output = output;

        xmedia_svp_detect_result_info result;

        // 执行推理
        ret = xmedia_cl_graph_process(graph);
        if (ret != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_process err, errno %d\n", ret);
            goto ERROR_LOOP;
        }

        memset(&result, 0, sizeof(result));
        param.model = npu_model;
        xmedia_svp_detect_anchors anchors_yaml;
        anchors_yaml = param.anchors;
        
        // 模型后处理
        ret = svp_get_detect_result_yolov5_open(&param, &result, anchors_yaml);

        // 坐标映射到原图
        for (i = 0; i < (xmedia_s32)result.target_num; ++i)
        {
            xmedia_float x1 = (xmedia_float)result.targets[i].rect.x1;
            xmedia_float y1 = (xmedia_float)result.targets[i].rect.y1;
            xmedia_float x2 = (xmedia_float)result.targets[i].rect.x2;
            xmedia_float y2 = (xmedia_float)result.targets[i].rect.y2;

            // 减去 padding 偏移
            x1 -= dw;
            x2 -= dw;
            y1 -= dh;
            y2 -= dh;

            // 除以缩放比例，映射回原图尺度
            x1 /= r;
            y1 /= r;
            x2 /= r;
            y2 /= r;

            result.targets[i].rect.x1 = __clip(x1, 0, INPUT_INPUT_WIDE);
            result.targets[i].rect.y1 = __clip(y1, 0, INPUT_INPUT_HIGH);
            result.targets[i].rect.x2 = __clip(x2, 0, INPUT_INPUT_WIDE);
            result.targets[i].rect.y2 = __clip(y2, 0, INPUT_INPUT_HIGH);
        }


        // 结束计时
        gettimeofday(&t_end, NULL);
        printf("xmedia_cl_graph_process timeval = [%ld]ms\n",((t_end.tv_sec - t_start.tv_sec) * 1000) + (t_end.tv_usec - t_start.tv_usec) / 1000);

        // 画框，写类型和分数
        cv::resize(src, src, cv::Size(INPUT_INPUT_WIDE, INPUT_INPUT_HIGH), 0, 0, cv::INTER_NEAREST);

        for (xmedia_u32 i1 = 0; i1 < result.target_num; i1++) {
            xmedia_float x1 = result.targets[i1].rect.x1;
            xmedia_float y1 = result.targets[i1].rect.y1;
            xmedia_float x2 = result.targets[i1].rect.x2;
            xmedia_float y2 = result.targets[i1].rect.y2;
            xmedia_float classfier_score = result.targets[i1].classfier_score;
            xmedia_float class_type = result.targets[i1].class_type;

            snprintf(print_text, sizeof(print_text), "%d: %.2f", (int)class_type, classfier_score);

            // 画框
            cv::rectangle(src, cv::Point(x1, y1), cv::Point(x2, y2), text_color, 2);

            int baseline = 0;
            cv::Size text_size = cv::getTextSize(print_text, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseline);

            // 文字起点：框内左上角，留一点边距
            int text_x = (int)x1 + 2;
            int text_y = (int)y1 + text_size.height + 4;  // +4 是上边距

            // 可选：画一个半透明背景让文字更清晰
            cv::rectangle(src, cv::Point(text_x - 1, (int)y1 + 1), cv::Point(text_x + text_size.width + 1, text_y + 2), text_color, cv::FILLED);

            // 写文字（用黑色或白色，与框颜色形成对比）
            cv::putText(src, print_text, cv::Point(text_x, text_y), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
        }

        // 保存处理后的图片
        if (cv::imwrite(save_path, src)) {
            printf("Successfully saved result to: %s\n", save_path.c_str());
        } else {
            printf("Failed to save result to: %s\n", save_path.c_str());
        }

        // 释放OpenCV Mat资源
        src.release();
        resize_src.release();
        for (auto& channel : channels) {
            channel.release();
        }
        dst_chw.release();
        channels.clear();

ERROR_LOOP:
    // 释放OpenCV Mat资源
    src.release();
    resize_src.release();
    for (auto& channel : channels) {
        channel.release();
    }
    dst_chw.release();
    channels.clear();

    continue;
    }

ERROR:
    //释放资源
    free_inout_tensor_mem(input);
    free_inout_tensor_mem(output);
    for (i = 0; i < 4; i++) {
        if (nocache_buffer_start[i] != NULL) {
            XMEDIA_API_SYS_MmzFree(u64SrcPhyAddr[i], nocache_buffer_start[i]);
        }
    }
    for (i = 0; i < (int)output.num; i++) {
        if (buff[i] != NULL) {
            free(buff[i]);
        }
    }
    if (graph != NULL) {
        err = xmedia_cl_graph_unload(graph);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_unload err, errno %d\n", err);
            return err;
        }
    }
    if (context != NULL) {
        err = xmedia_cl_release_context(context);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_context err, errno %d\n", err);
            return err;
        }
    }
    if (devices != NULL) {
        err = xmedia_cl_release_device_ids(devices, &num_devices);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_device_ids err, errno %d\n", err);
            return err;
        }
        free(devices);
    }

    err = xmedia_cl_uninit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_uninit err, errno %d\n", err);
        return err;
    }
SYS_EXIT:
    err = xmedia_sys_exit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_sys_exit err, errno %d\n", err);
        return err;
    }

    return ret;
}
