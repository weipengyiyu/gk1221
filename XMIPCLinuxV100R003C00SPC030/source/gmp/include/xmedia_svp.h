#ifndef __XMEDIA_SVP_H__
#define __XMEDIA_SVP_H__

#include "xmedia_type.h"
#include "xmedia_video_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define XMEDIA_SVP_MAX_VENC_CHN_NUM 16
#define XMEDIA_SVP_MAX_VI_PIPE_NUM 8
#define XMEDIA_SVP_MAX_GROUP_NUM (16u)
#define XMEDIA_SVP_MAX_FR_GROUP_NUM (4u)
#define XMEDIA_SVP_MAX_GESTURE_GROUP_NUM (4u)
#define XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM (4u)
#define XMEDIA_SVP_MAX_LPR_GROUP_NUM (2u)
#define XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM (2u)
#define XMEDIA_SVP_MAX_FRAME_NUM 4
#define XMEDIA_SVP_MAX_TARGET_NUM (50u)         // 单帧最多输出的目标个数
#define XMEDIA_SVP_FEATURE_COL 512              // 人脸特征向量纬度
#define XMEDIA_SVP_MAX_ROI_NUM 8                // 单帧最多报警区域个数
#define MAX_DETECT_KEYPOINT_NUM (68u)
#define XMEDIA_SVP_LPR_ROI_POINT_NUM 8
#define XMEDIA_SVP_LPR_PLATE_LEN 16
#define XMEDIA_SVP_VEHICLE_ROI_POINT_NUM 20
#define XMEDIA_SVP_VEHICLE_MAX_ROI_NUM 5
#define MAX_LINE_NUM 3
#define MAX_REGION_NUM 3
#define XMEDIA_SVP_MAX_REGION_POINT_NUM (MAX_REGION_NUM * 6)
#define XMEDIA_SVP_MAX_LINE_POINT_NUM (MAX_LINE_NUM * 2)
#define XMEDIA_SVP_BOUNDARY_MAX_MODEL_NUM 3     // 模型最大数目
#define XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM 50      // 最大目标数量
#define XMEDIA_SVP_LANE_MAX_NUM 4
#define XMEDIA_SVP_LANE_AXIS_NUM 2
#define XMEDIA_SVP_LANE_MAX_ROW_POINT 58
#define XMEDIA_SVP_LANE_MAX_COL_POINT 33
#define XMEDIA_SVP_LANE_FIT_ORDER 3
#define XMEDIA_SVP_LANE_MAX_FITTED_POINT 200 // 延长线点最大数量
#define XMEDIA_SVP_LANE_LABEL_NUM 8 // 车道线类型数量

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

// 输出某个目标的类别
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

typedef enum {
    XMEDIA_SVP_CLASS_AGE_OLD,                   // 老人
    XMEDIA_SVP_CLASS_AGE_ADULT,                 // 成人
    XMEDIA_SVP_CLASS_AGE_TEEN,                  // 青少年
    XMEDIA_SVP_CLASS_AGE_CHILD,                 // 小孩
} xmedia_svp_class_age_type;

typedef enum {
    XMEDIA_SVP_CLASS_NON_MASK,                  // 不戴口罩
    XMEDIA_SVP_CLASS_MASK,                      // 戴口罩
} xmedia_svp_class_mask_type;

typedef enum {
    XMEDIA_SVP_CLASS_NON_GLASSES,
    XMEDIA_SVP_CLASS_GLASSES,
} xmedia_svp_class_glasses_type;

typedef enum {
    XMEDIA_SVP_CLASS_MAN,
    XMEDIA_SVP_CLASS_WOMAN,
} xmedia_svp_class_gender_type;

typedef enum {
    XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP,      // 输入图像格式YUV420SP
    XMEDIA_SVP_INPUTDATA_FORMAT_RGB888,        // 输入图像格式RGB888
    XMEDIA_SVP_INPUTDATA_FORMAT_MAX,
} xmedia_svp_inputdata_format;

typedef enum {
    XMEDIA_SVP_MODEL_FILE,                    // 模型文件输入
    XMEDIA_SVP_MODEL_MEM                      // 模型内存输入
} xmedia_svp_model_type;

typedef enum {
    XMEDIA_SVP_SENSETIVE_NONE,
    XMEDIA_SVP_SENSETIVE_HIGH,
    XMEDIA_SVP_SENSETIVE_LOW,
} xmedia_svp_sensitive_mode;

// 输入图像帧信息
typedef struct {
    xmedia_video_frame_info *frame;
} xmedia_svp_input_image;

typedef struct {
    xmedia_svp_alg_type alg_type;             // 检测类别
    xmedia_svp_inputdata_format format;       // 输入图像格式
    xmedia_svp_model_type model_type;         // 模型输入类别
    xmedia_s32 model_layer_num;               // 检测模型层数
    union {
        struct {
            xmedia_char *pathname;            // SVP模型文件
        } file;
        struct {
            xmedia_u8   *buf;                 // SVP模型存放的内存
            xmedia_u32  len;                  // SVP模型的长度
        } mem;
    } model_info;
} xmedia_svp_model;

typedef enum {
    XMEDIA_SVP_CPXMODE_PRESON_TYPE,
    XMEDIA_SVP_CPXMODE_FACE_TYPE,
    XMEDIA_SVP_CPXMODE_KEYPOINT_TYPE,
    XMEDIA_SVP_CPXMODE_MASK_TYPE,
    XMEDIA_SVP_CPXMODE_GLASSES_TYPE,
    XMEDIA_SVP_CPXMODE_AGE_TYPE,
    XMEDIA_SVP_CPXMODE_GENDER_TYPE,
    XMEDIA_SVP_CPXMODE_TYPE_MAX,
} xmedia_svp_cpxmode_single_type;

typedef struct {
    xmedia_u32 model_num;
    xmedia_svp_model_type model_type;
    union {
        struct {
            xmedia_char *pathname;           // SVP模型文件
        } file;
        struct {
            xmedia_u8   *buf;                // SVP模型存放的内存
            xmedia_u32  len;                 // SVP模型的长度
        } mem;
    } model_info[4];
} xmedia_svp_fr_model;

typedef struct {
    xmedia_float detect_threshold;           // 置信度阈值，建议值0.65f
    xmedia_float classifier_threshold;       // 分类器阈值，建议值0.8f
    xmedia_float iou_threshold;              // iou相交比阈值，建议值0.5f
    xmedia_u32 max_target_num;               // 最大目标数，最大值10
} xmedia_svp_detect_base_attr;

// 目标的矩阵坐标点(坐标原点为图像左上角)
typedef struct {
    xmedia_float x1;
    xmedia_float y1;
    xmedia_float x2;
    xmedia_float y2;
} xmedia_svp_rect;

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
    xmedia_float x;
    xmedia_float y;
} xmedia_svp_point;

typedef struct {
    xmedia_float vector[XMEDIA_SVP_FEATURE_COL];
    xmedia_svp_rect rect;
    xmedia_s32 fr_tracker_id;
    xmedia_float select_score;
    xmedia_svp_point keypoint_arry[5];
    xmedia_bool is_recognised;
} xmedia_svp_fr_result;

typedef struct {
    xmedia_float x;
    xmedia_float y;
    xmedia_float score;
} xmedia_svp_keypoint;

typedef struct {
    xmedia_u32 detect_kpt_num;
    xmedia_svp_keypoint kpt[XMEDIA_SVP_MAX_TARGET_NUM][MAX_DETECT_KEYPOINT_NUM];
} xmedia_svp_detect_keypoint_result_info;

typedef struct {
    xmedia_u32 target_num;                                          // 检测结果数量
    xmedia_svp_detect_result targets[XMEDIA_SVP_MAX_TARGET_NUM*3];  // 检测结果
    xmedia_svp_detect_keypoint_result_info keypoints_result;        // 关键点结果yolov8使用
} xmedia_svp_detect_result_info;

typedef enum {
    XMEDIA_SVP_FACEATTR_UNKNOWN_AGE,
    XMEDIA_SVP_FACEATTR_OLD,                  // 老人
    XMEDIA_SVP_FACEATTR_ADULT,                // 成人
    XMEDIA_SVP_FACEATTR_TEEN,                 // 青少年
    XMEDIA_SVP_FACEATTR_CHILDAGE,             // 小孩
} xmedia_svp_attribute_age;

typedef enum {
    XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER,
    XMEDIA_SVP_FACEATTR_MAN,
    XMEDIA_SVP_FACEATTR_WOMAN,
} xmedia_svp_attribute_gender;

typedef enum {
    XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES,
    XMEDIA_SVP_FACEATTR_GLASSES,
    XMEDIA_SVP_FACEATTR_NGLASSES,
} xmedia_svp_attribute_glasses;

typedef enum {
    XMEDIA_SVP_FACEATTR_UNKNOWN_MASK,
    XMEDIA_SVP_FACEATTR_MASK,
    XMEDIA_SVP_FACEATTR_NMASK,
} xmedia_svp_attribute_mask;

typedef struct {
    xmedia_svp_attribute_mask wear_mask;
    xmedia_svp_attribute_glasses wear_glasses;
    xmedia_svp_attribute_age age_class;
    xmedia_svp_attribute_gender gender_class;
} xmedia_svp_face_class;

typedef struct {
    xmedia_svp_rect person_rect;
    xmedia_svp_rect pface_rect;
    xmedia_bool    face_rect_exit;
    xmedia_s32 tracker_id;
    xmedia_u32 tracker_age;
    xmedia_svp_face_class class_type;
    xmedia_float face_quality;
} xmedia_svp_face_attribute;

typedef struct {
    xmedia_u8 target_num;                                          // 识别结果数量(人头)
    xmedia_u8 pface_num;                                           // 识别结果数量(人脸)
    xmedia_svp_face_attribute targets[XMEDIA_SVP_MAX_TARGET_NUM];  // 复合模型结果
} xmedia_svp_fva_result_info;

typedef struct {
    xmedia_video_frame_info *frame[XMEDIA_SVP_MAX_FRAME_NUM];
    xmedia_void *private_data;
} xmedia_svp_complex_input;

typedef struct {
    xmedia_u32 model_num;                     // 模型数量
    xmedia_svp_alg_type alg_type;             // 检测类别
    xmedia_svp_inputdata_format format;       // 输入图像格式
    xmedia_svp_model_type model_type;         // 模型输入类别
    xmedia_bool save_debug_file_enable;
    union {
        struct {
            xmedia_char *pathname;            // SVP模型文件
            xmedia_svp_cpxmode_single_type single_type;
        } file;
        struct {
            xmedia_u8   *buf;                 // SVP模型存放的内存
            xmedia_u32  len;                  // SVP模型的长度
            xmedia_svp_cpxmode_single_type single_type;
        } mem;
    } model_info[10];
    xmedia_void *private_data;
} xmedia_svp_fva_model;

typedef struct {
    xmedia_u8 fva_classify_cnt;
    xmedia_u8 fva_luma_thres;
    xmedia_u8 tracker_age_in;
    xmedia_u64 fva_timeout_reconfirm;
    xmedia_u32 max_detect_num;
} xmedia_svp_fva_attr;

typedef struct {
    xmedia_svp_rect face_rect;
    xmedia_s32 face_tracker_id;
    xmedia_svp_class_age_type age_calss;
    xmedia_float age_score[4];                // 保留原始分数,4种年龄分数
    xmedia_bool is_bool_child;                // 幼儿标记
} xmedia_svp_face_age_result;

typedef struct {
    xmedia_svp_rect face_rect;
    xmedia_s32 face_tracker_id;
    xmedia_svp_class_mask_type calss;
    xmedia_float score[2];                    // 不戴口罩和戴口罩分数
}xmedia_svp_twoclass_result;

typedef struct {
    xmedia_s32 face_num;
    xmedia_svp_fr_result fr_result[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_svp_face_age_result face_age_result[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_svp_twoclass_result face_twoclass_result[XMEDIA_SVP_MAX_TARGET_NUM];
} xmedia_svp_fr_result_info;

typedef struct {
    xmedia_bool enable;                       // 框面积大小限制是否使能
    xmedia_float min_area;                    // 最小框面积
    xmedia_float max_area;                    // 最大框面积
} xmedia_svp_area_limit_attr;

typedef struct {
    xmedia_bool enable;                       // 边缘过滤是否使能
    xmedia_float w_edge;                      // 宽度过滤距离(框中心点至左右两边距离)
    xmedia_float h_edge;                      // 高度过滤距离(框中心点至上下两边距离)
} xmedia_svp_edge_limit_attr;

typedef struct {
    xmedia_bool enable;                       // 追踪使能
    xmedia_float high_score_thres;            // 追踪高分组阈值
    xmedia_float activated_tracker_thres;     // 追踪activated状态轨迹阈值
    xmedia_float tracked_tracker_thres;       // 追踪tracked状态轨迹阈值
    xmedia_float unactivated_tracker_thres;   // 追踪unactivated状态轨迹阈值
    xmedia_u32 track_age_thres;               // 追踪age过滤阈值
} xmedia_svp_bytetracker_attr;

typedef struct {
    xmedia_bool enable;                                   // 追踪使能
    xmedia_float max_feature_distance;                    // 追踪特征匹配距离最大阈值
    xmedia_float min_feature_distance;                    // 追踪特征匹配距离最小阈值
    xmedia_float max_iou_distance;                        // 追踪iou匹配距离阈值
    xmedia_u32 iou2feature;                               // 追踪iou匹配变成确认态
    xmedia_u32 max_age;                                   // 追踪age阈值
} xmedia_svp_deepsort_attr;

typedef struct {
    xmedia_bool enable;
    xmedia_float to_motion_thres;             // 由静止转为运动状态的灵敏度阈值
    xmedia_float to_stillness_thres;          // 由运动转为静止状态的灵敏度阈值
    xmedia_s32 motion_fps_thres;              // 运动转静止状态连续帧阈值
} xmedia_svp_motion_detect_attr;

typedef struct {
    xmedia_bool enable;                                   // 感兴趣区域过滤使能
    xmedia_float roi_thres;                               // 感兴趣区域过滤阈值
    xmedia_u32 region_num;                                // 感兴趣区域数量
    xmedia_svp_rect region_rect[XMEDIA_SVP_MAX_ROI_NUM];  // 感兴趣区域框
} xmedia_svp_roi_attr;

typedef struct {
    xmedia_float clockwise_thres;
    xmedia_float anticlockwise_thres;
    xmedia_float left_thres;
    xmedia_float right_thres;
    xmedia_float upward_thres;
    xmedia_float downward_thres;
} face_pose_attr;

typedef enum{
    FACE_RECOGNITION,
    FACE_AGE_CLASSIFICATION,
    FACE_MASK_CLASSIFICATION,
    FACE_GLASSES_CLASSIFICATION,
    FACE_GENDER_CLASSIFICATION,
} face_attribute_type;

typedef struct {
    xmedia_svp_bytetracker_attr tracker_attr;
    xmedia_u64 luma_score;
    xmedia_s32 ive_sobel_score;
    face_pose_attr  fr_pose_attr;
    xmedia_bool fr_debug_enable;
    xmedia_float keypoint_score;
    face_attribute_type fr_attribute_type;
} xmedia_svp_fr_attr;

/*---------------------- 车牌识别 ----------------------------*/
typedef struct {
    xmedia_u32 model_num;
    xmedia_svp_model_type model_type;
    xmedia_svp_inputdata_format format;       // 输入图像格式
    union {
        struct {
            xmedia_char *pathname;            // 模型文件
        } file;
        struct {
            xmedia_u8   *buf;                 // 模型存放的内存
            xmedia_u32  len;                  // 模型的长度
        } mem;
    } model_info[4];
} xmedia_svp_lpr_model;

// 车牌颜色
typedef enum {
    XMEDIA_SVP_LPR_COLOR_BLACK,               // 黑牌
    XMEDIA_SVP_LPR_COLOR_BULK,                // 蓝牌
    XMEDIA_SVP_LPR_COLOR_GREEN,               // 绿牌
    XMEDIA_SVP_LPR_COLOR_RESERVE,             // 保留
    XMEDIA_SVP_LPR_COLOR_WHITE,               // 白色
    XMEDIA_SVP_LPR_COLOR_GREEN_BIG,           // 紫牌
    XMEDIA_SVP_LPR_COLOR_YELLOW,              // 黄色
    XMEDIA_SVP_LPR_COLOR_UNKOWN               // 未知车牌颜色
} xmedia_svp_lpr_color;

// 触发方向
typedef enum {
    XMEDIA_SVP_LPR_DIRECTION_UP,              // 向上
    XMEDIA_SVP_LPR_DIRECTION_DOWN             // 向下
} xmedia_svp_lpr_direction;

// 车牌类型
typedef enum {
    XMEDIA_SVP_LPR_TYPE_NORMAL,               // 普通小型车
    XMEDIA_SVP_LPR_TYPE_BIG,                  // 大型车
    XMEDIA_SVP_LPR_TYPE_YELL_COACH,           // 黄牌教练车
    XMEDIA_SVP_LPR_TYPE_YELL_TWO,             // 黄牌双层
    XMEDIA_SVP_LPR_TYPE_GREEN_TWO,            // 绿牌双层
    XMEDIA_SVP_LPR_TYPE_GREEN,                // 绿牌新能源
    XMEDIA_SVP_LPR_TYPE_GREEN_BIG,            // 绿牌新能源大型车
    XMEDIA_SVP_LPR_TYPE_GREEN_AIRPORT,        // 绿牌机场
    XMEDIA_SVP_LPR_TYPE_WHITE_POLICE,         // 警车
    XMEDIA_SVP_LPR_TYPE_WHITE_ARMY,           // 军车
    XMEDIA_SVP_LPR_TYPE_WHITE_FIRE,           // 应急救援
    XMEDIA_SVP_LPR_TYPE_BLACK_HK,             // 香港内地牌
    XMEDIA_SVP_LPR_TYPE_BLACK_MACAO,          // 澳门内地牌
    XMEDIA_SVP_LPR_TYPE_BLACK_EMBASSY,        // 使馆车
} xmedia_svp_lpr_type;

typedef enum {
      XMEDIA_SVP_LPR_SCENE_GATE,              // 闸机场景
      XMEDIA_SVP_LPR_SCENE_ROAD,              // 道路场景
} xmedia_svp_lpr_scene;

// 车牌算法配置参数
typedef struct {
    xmedia_s32 sensor_img_w;                  // 输入图像的宽
    xmedia_s32 sensor_img_h;                  // 输入图像的高
    xmedia_s32 min_width;                     // 车牌最小宽度
    xmedia_s32 max_num;                       // 图像中允许的识别最多车牌数量
    // 检测区域,长度为8，其内存排列为：xy xy xy xy（detect_roi[0]为第一个点的x，detect_roi[7]为第四个点的y）
    xmedia_float detect_roi[XMEDIA_SVP_LPR_ROI_POINT_NUM];
    // 触发区域,长度为8，其内存排列为：xy xy xy xy（trigger_roi[0]为第一个点的x，trigger_roi[7]为第四个点的y）
    xmedia_float trigger_roi[XMEDIA_SVP_LPR_ROI_POINT_NUM];
    xmedia_svp_lpr_scene scene;               // 应用场景
    xmedia_s32 min_matching_times;            // 同一车牌检出次数>=该次数直接上报(未达到上报阈值也上报)
    xmedia_float matching_min_threshold;      // 车牌得分满足最小阈值后才进行匹配(阈值范围：0~1)
    xmedia_float report_threshold;            // 车牌得分达到该上报阈值直接上报(阈值范围：0~1)
    xmedia_s32 plate_save_time_s;             // 上报车牌缓存时间（秒）,超时后清理
} xmedia_svp_lpr_attr;

typedef struct {
    xmedia_s32 left;
    xmedia_s32 top;
    xmedia_s32 right;
    xmedia_s32 bottom;
} xmedia_svp_lpr_rect;

typedef struct {
    xmedia_char plate_num[XMEDIA_SVP_LPR_PLATE_LEN];   // 车牌号码
    xmedia_svp_lpr_color plate_color;                  // 车牌颜色
    xmedia_svp_lpr_type plate_type;                    // 车牌类型
    xmedia_float plate_score;                          // 车牌识别置信度，范围0~1
    xmedia_svp_lpr_rect plate_rect;                    // 车牌区域坐标
    xmedia_svp_lpr_direction plate_direction;          // 车牌触发方向
} xmedia_svp_lpr_result;

typedef struct {
    xmedia_s32 lpr_num;
    xmedia_svp_lpr_result lpr_result[XMEDIA_SVP_MAX_TARGET_NUM];
} xmedia_svp_lpr_result_info;

/*---------------------- 车辆识别 ----------------------------*/
typedef struct {
    xmedia_u32 model_num;
    xmedia_svp_model_type model_type;
    xmedia_svp_inputdata_format format;       // 输入图像格式
    union {
        struct {
            xmedia_char *pathname;            // 模型文件
        } file;
        struct {
            xmedia_u8   *buf;                 // 模型存放的内存
            xmedia_u32  len;                  // 模型的长度
        } mem;
    } model_info[4];
} xmedia_svp_vehicle_model;

// 触发方向
typedef enum
{
    XMEDIA_SVP_VEHICLE_DIRECTION_UP,          // 向上
    XMEDIA_SVP_VEHICLE_DIRECTION_DOWN         // 向下
} xmedia_svp_vehicle_direction;

// 车辆类型
typedef enum
{
    XMEDIA_SVP_VEHICLE_TYPE_SEDAN,            // 小车
    XMEDIA_SVP_VEHICLE_TYPE_MINIVAN,          // 小型货车
    XMEDIA_SVP_VEHICLE_TYPE_TRUCK,            // 卡车
    XMEDIA_SVP_VEHICLE_TYPE_TANKER,           // 罐车
    XMEDIA_SVP_VEHICLE_TYPE_MINIBUS,          // 巴士
    XMEDIA_SVP_VEHICLE_TYPE_UNKNOWN = 99,     // 未知
} xmedia_svp_vehicle_type;

// 车辆颜色
typedef enum
{
    XMEDIA_SVP_VEHICLE_COLOR_WHITE,           // 白色
    XMEDIA_SVP_VEHICLE_COLOR_RED,             // 红色
    XMEDIA_SVP_VEHICLE_COLOR_YELLOW,          // 黄色
    XMEDIA_SVP_VEHICLE_COLOR_BLACK,           // 黑色
    XMEDIA_SVP_VEHICLE_COLOR_BLUE,            // 蓝色
    XMEDIA_SVP_VEHICLE_COLOR_GREEN,           // 绿色
    XMEDIA_SVP_VEHICLE_COLOR_UNKNOWN = 99,    // 未知
} xmedia_svp_vehicle_color;

typedef struct
{
    // 触发区域,长度为20，其内存排列为：xy xy xy xy（trigger_roi[0]为第1个点的x，trigger_roi[19]为第10个点的y）
    xmedia_float roi[XMEDIA_SVP_VEHICLE_ROI_POINT_NUM];
    // 触发区域的点的数量，最大10个
    xmedia_s32 point_num;
} xmedia_svp_trigger_roi;

// 车辆算法配置参数
typedef struct
{
    xmedia_s32 sensor_img_w;
    xmedia_s32 sensor_img_h;
    // 车辆最小宽度(推荐宽度300)
    xmedia_s32 min_width;
    // 车辆最小高度(推荐高度300)
    xmedia_s32 min_height;
    // 图像中允许的识别最多车辆数量
    xmedia_s32 max_num;
    // 检测区域,长度为20，其内存排列为：xy xy xy xy（detect_roi[0]为第1个点的x，detect_roi[19]为第10个点的y）
    xmedia_float detect_roi[XMEDIA_SVP_VEHICLE_ROI_POINT_NUM];
    // 检测区域的点的数量，最大10个
    xmedia_s32 detect_point_num;
    // 触发区域，可以设置多个
    xmedia_svp_trigger_roi trigger_rois[XMEDIA_SVP_VEHICLE_MAX_ROI_NUM];
    // 触发区域数量，最大5个
    xmedia_s32 trigger_roi_num;
} xmedia_svp_vehicle_attr;

typedef struct
{
    xmedia_s32 left;
    xmedia_s32 top;
    xmedia_s32 right;
    xmedia_s32 bottom;
} xmedia_svp_vehicle_rect;

typedef struct
{
    xmedia_svp_vehicle_color vehicle_color;         // 车辆颜色
    xmedia_svp_vehicle_type vehicle_type;           // 车辆类型
    xmedia_float color_score;                       // 车辆颜色置信度，范围0~1
    xmedia_float type_score;                        // 车辆类型置信度，范围0~1
    xmedia_svp_vehicle_rect vehicle_rect;           // 车辆坐标
    xmedia_svp_vehicle_direction vehicle_direction; // 车辆触发方向
} xmedia_svp_vehicle_result;

typedef struct {
    xmedia_s32 vehicle_num;
    xmedia_svp_vehicle_result vehicle_result[XMEDIA_SVP_MAX_TARGET_NUM];
} xmedia_svp_vehicle_result_info;

/*---------------------客流量统计-----------------------------*/
// 区域越界 信息外部输入
typedef struct {
    // 边界线的设置
    xmedia_u32 line_x[XMEDIA_SVP_MAX_LINE_POINT_NUM];
    xmedia_u32 line_y[XMEDIA_SVP_MAX_LINE_POINT_NUM];
    // 越界方向定义   配置后单边是 不配置 双边是
    xmedia_u32 line_direction_x[XMEDIA_SVP_MAX_LINE_POINT_NUM];
    xmedia_u32 line_direction_y[XMEDIA_SVP_MAX_LINE_POINT_NUM];
    xmedia_u32 line_num;
} xmedia_svp_draw_line;

// roi区域设置及存储结果
typedef struct {
    // 区域的坐标 支持任意四边形
    xmedia_u32 rect_x[XMEDIA_SVP_MAX_REGION_POINT_NUM];
    xmedia_u32 rect_y[XMEDIA_SVP_MAX_REGION_POINT_NUM];
    // 区域的边数
    xmedia_u32 region_edge_num[MAX_REGION_NUM];
    xmedia_u32 rect_num;
} xmedia_svp_draw_rect_region;

// 统计进入离开的目标数目,用于流量统计
typedef struct {
    xmedia_u32 enter_region_num_count;
    xmedia_u32 leave_region_num_count;
} xmedia_svp_track_pass_flow_stat_info;

typedef struct{
    xmedia_svp_draw_line svp_draw_line;             // 通过两条线来进行流量统计
    xmedia_svp_draw_rect_region svp_rect_region;    // 区域信息 四边形的
    xmedia_bool svp_cloud_flag;                     // 判断调用的是云化客流量还是非云化，false非云化
    xmedia_s32 report_interval;
} xmedia_svp_pass_flow_stat_input_info;

typedef struct {
    xmedia_s32 x;                                   // 中心x坐标
    xmedia_s32 y;                                   // 中心y坐标
} xmedia_svp_center_rect;

typedef struct{
    xmedia_svp_detect_result_info svp_result;                       // 原有的svp结果
    xmedia_svp_track_pass_flow_stat_info svp_pass_flow_stat_result; // pass_flow_stat的结果
} xmedia_svp_pass_flow_stat_output_info;

/*----------------------离岗检测---------------------------*/
typedef struct{
    // 区域信息 四边形的
    xmedia_svp_draw_rect_region svp_rect_region;
    // 区域标准人数数组
    xmedia_s32 off_duty_region_standard_person_num[MAX_REGION_NUM];
    // 离岗报警的时间阈值(秒)
    xmedia_s32 off_duty_report_time;
} xmedia_svp_off_duty_input_info;

typedef struct {
    xmedia_s32 region_target_num;                   // 当前区域内目标数量
} xmedia_svp_off_duty_region_info;

typedef struct {
    // 统计区域内的人数
    xmedia_svp_off_duty_region_info svp_region[MAX_REGION_NUM];
} xmedia_svp_track_off_duty_info;

typedef struct{
    // 原有的svp结果
    xmedia_svp_detect_result_info svp_result;
    // pass_flow_stat的结果
    xmedia_svp_track_off_duty_info svp_off_duty_result;
} xmedia_svp_off_duty_output_info;

/*----------------------周界/越界检测---------------------------*/
// 打开的类别
typedef enum {
    XMEDIA_SVP_CLASS_TYPE_PERSON_ONLY,              // 人形类别
    XMEDIA_SVP_CLASS_TYPE_CAR_ONLY,                 // 车形类别
    XMEDIA_SVP_CLASS_TYPE_PERSON_CAR_AND,           // 人 + 车
} xmedia_svp_boundary_detect_type;

// 运行的模式
typedef enum {
    XMEDIA_BOUNDARY_RECT_ONLY_TYPE,                 // 周界检测
    XMEDIA_BOUNDARY_LINE_TYPE,                      // 越界侦测
    XMEDIA_BOUNDARY_RECT_AND_LINE,                  // 周界检测 + 越界侦测
} xmedia_svp_boundary_run_type;

// 越界侦测记录上帧信息 可扩充
typedef struct{
    // 过往的坐标
    xmedia_float last_x;
    xmedia_float last_y;
} xmedia_svp_pass_point_info;

// 越界侦测结构体 存储跨越该线内对应的目标id
typedef struct{
    xmedia_u32 id_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    xmedia_u32 id_person_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    xmedia_u32 id_car_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    xmedia_u32 person_num;                          // 跨越该线的人数目
    xmedia_u32 car_num;                             // 跨越该线的车数目
    xmedia_u32 pass_event;                          // 只要有一个跨越 就跨越
    xmedia_u32 warn_status;                         // 只要有一个跨越 就告警
    xmedia_u8 size;                                 // 实际数组长度
}xmedia_svp_line_aim_info;

typedef struct {
    xmedia_u8 id_status_vec[MAX_LINE_NUM];
} xmedia_svp_line_pass;

// 越界侦测
typedef struct {
    // 记录目标过往的坐标  越界侦测用，存储上一帧坐标
    xmedia_svp_pass_point_info pass_boundary_point_vec[MAX_LINE_NUM];
    // 检测结果追踪id
    xmedia_s32 track_id_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录数目
    xmedia_u32 track_num_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录数组使用情况   0可使用 1不可使用 能否拿去存储信息
    xmedia_u32 track_use_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录当前帧有没有参与更新
    xmedia_u32 track_use_now_pixel_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录多久没有更新的时间间隔
    xmedia_u32 track_num_loss_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 检测目标类型
    xmedia_svp_class_type class_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录跨越
    xmedia_u32 pass_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录方向 1 正方向 2 逆方向
    xmedia_u32 pass_vec_direction[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录告警
    xmedia_u8 instrusion_warn_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录line_id号 一个对象 对应三个line_id
    xmedia_svp_line_pass pass_line_id_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
} xmedia_svp_pass_boundary_info;

//区域结构体  存储区域内的对应id
typedef struct {
    xmedia_u32 id_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];    // 该id是对应xmedia_svp_track_boundary_info中各个数组id
    xmedia_u32 id_person_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    xmedia_u32 id_car_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    xmedia_u32 person_num;                                 // 区域内人的数目 用于统计人员聚集
    xmedia_u32 car_num;                                    // 区域内车的数目
    xmedia_u32 enter_region;                               // 进入区域  需求i)
    xmedia_u32 leave_region;                               // 离开区域  需求j)
    xmedia_u8 instrusion_event;                            // 区域入侵  只要有一个目标满足 就是区域入侵  需求b）
    xmedia_u8 car_legal_parking;                           // 只要有一个车非法停车 就区域非法停车 需求f）
    xmedia_u8 warn_status;                                 // 只要有一个告警  就区域告警
    xmedia_u8 person_gathering;                            // 人员聚集
    xmedia_u8 wandering_status;                            // 徘徊检测结果
    xmedia_u8 stay_detection_status;                       // 逗留检测结果
    xmedia_u8 size;                                        // 实际数组长度
} xmedia_svp_region_aim_info;

// 周界检测相关信息
typedef struct {
    // 检测结果追踪id
    xmedia_s32 track_id_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录数目
    xmedia_u32 track_num_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录的时间 s
    xmedia_double track_time_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录多久没有更新的时间间隔
    xmedia_u32 track_num_loss_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录数组使用情况   0可使用 1不可使用 能否拿去存储信息
    xmedia_u32 track_use_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录当前帧有没有参与更新
    xmedia_u32 track_use_now_pixel_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录当前对象所归属的区域id
    xmedia_u8 boundary_region_id[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 检测目标类型
    xmedia_svp_class_type class_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 检测结果类型
    xmedia_svp_alg_type aim_tupe_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 存储区域入侵事件 0是没入侵 1是入侵
    xmedia_u8 instrusion_event_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 告警标记 0是不告警 1是告警   入侵不一定告警  告警一定入侵
    xmedia_u8 instrusion_warn_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录当前区域是进入去还是离开区域 1是进入区域  2是离开区域 0说明没有进入过 没有状态更替
    xmedia_u8 enter_or_leave_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 徘徊检测
    xmedia_u8 wandering_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 逗留检测
    xmedia_u8 stay_detection_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 记录是否非法停车状态   0是合法 1是不合法
    xmedia_u8 car_legal_parking_vec[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
    // 统计进入的目标数目 用于流量统计
    xmedia_u32 enter_region_num_count;
    // 统计离开的目标数目 用于流量统计
    xmedia_u32 leave_region_num_count;
} xmedia_svp_track_boundary_info;

// 周界检测的输出结果
typedef struct {
    xmedia_svp_track_boundary_info svp_boundary_info[MAX_REGION_NUM];
    // 记录当前各个区域的状态信息
    xmedia_svp_region_aim_info region_aim_info_vec[MAX_REGION_NUM];
    // 越界侦测类型
    xmedia_svp_pass_boundary_info svp_pass_boundary_info;
    xmedia_svp_line_aim_info line_aim_info_vec[MAX_REGION_NUM];
} xmedia_svp_boundary_result_info;

typedef struct {
    // 目标停留时间 大于该值触发告警 默认0s(区域入侵后立马报警)  可以配置1-240s
    xmedia_u8 stay_time[MAX_REGION_NUM];
    // 徘徊时间阈值
    xmedia_u8 wandering_time[MAX_REGION_NUM];
    // 逗留时间阈值
    xmedia_u8 stay_detection_time[MAX_REGION_NUM];
    // 触发时间间隔 一次告警触发后，在告警结束前,不会再触发下一次告警 应该客户处理
    xmedia_u8 warn_delt_time;
    // 非法停车时间设置
    xmedia_u8 stay_car_time[MAX_REGION_NUM];
    // 人员聚集阈值  单个区域内大于多少 属于聚集 大于属于聚集
    xmedia_u8 person_num[MAX_REGION_NUM];
    // 设置方法 默认0 启动人底部 车中心检测 1 人中心 车底部 2 都用中心 3都用底部中心 4边框检测
    xmedia_u8 process_method;
    // 允许丢帧数量
    xmedia_u8 loss_count;
} xmedia_svp_boundary_thresh;

typedef struct {
    // 0 两种方向都算越界 1 与设置方向一致为越界 2 与设置方向相反为越界
    xmedia_u8 direction_vec[MAX_LINE_NUM];
    // 设置方法 默认0 启动边框检测 1中心检测
    xmedia_u8 process_method;
} xmedia_svp_line_thresh;

// 输入配置信息 面向客户 包括region/line设置
typedef struct {
    // 检测类型 只检测人 只检测车 人车都检测
    xmedia_svp_boundary_detect_type detect_type;
    // 打开的类型 只打开周界入侵检测 只打开越界检测  二者都打开
    xmedia_svp_boundary_run_type run_type;
    // 区域信息 四边形的
    xmedia_svp_draw_rect_region svp_rect_region;
    xmedia_svp_boundary_thresh svp_boundary_thresh;
    // 越界 界限信息
    xmedia_svp_draw_line svp_draw_line;
    xmedia_svp_line_thresh svp_line_thresh;
    // 视频的帧率 默认30
    xmedia_u8 frame_rate;
} xmedia_svp_boundary_input_info;

// 输出结果信息  面向客户
typedef struct{
    xmedia_svp_detect_result_info svp_result;        // 原有的svp结果
    xmedia_svp_boundary_result_info boundary_result; // boundary的结果
} xmedia_svp_boundary_output_info;

typedef struct {
    xmedia_s32 g_aisdk_handle_vec[XMEDIA_SVP_BOUNDARY_MAX_MODEL_NUM];
} xmedia_svp_handle_info;

typedef enum {
    XMEDIA_SVP_CLASS_GESTURE_V,                      // 比划V
    XMEDIA_SVP_CLASS_GESTURE_THUMB,                  // 大拇指
    XMEDIA_SVP_CLASS_GESTURE_OK,                     // 比划OK
    XMEDIA_SVP_CLASS_GESTURE_PALM,                   // 手掌
    XMEDIA_SVP_CLASS_GESTURE_NoGesture,              // 无手势
} xmedia_svp_class_gesture_type;

typedef struct {
     xmedia_u32 model_num;
     xmedia_svp_model_type model_type;
     xmedia_svp_alg_type detect_type;                // 检测类别
     union {
         struct {
             xmedia_char *pathname;                  // 模型文件
         } file;
         struct {
             xmedia_u8   *buf;                       // 模型存放的内存
             xmedia_u32  len;                        // 模型的长度
         } mem;
     } model_info[4];
} xmedia_svp_gesture_model;

typedef struct {
     xmedia_svp_detect_base_attr detect_attr;
     xmedia_svp_bytetracker_attr tracker_attr;
     xmedia_bool gesture_debug_enable;
     xmedia_float keypoint_score;
} xmedia_svp_gesture_attr;

typedef struct {
     xmedia_svp_rect gesture_rect;
     xmedia_s32 gesture_tracker_id;
     xmedia_float select_score;
     xmedia_svp_class_gesture_type gesture_class;
     xmedia_s32 alarm_status;
} xmedia_svp_gesture_result;

 typedef struct {
     xmedia_s32 hand_num;
     xmedia_svp_gesture_result gesture_result[XMEDIA_SVP_MAX_TARGET_NUM];
} xmedia_svp_gesture_result_info;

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
    xmedia_video_frame_info *frame;
    xmedia_u8 frame_num;
} xmedia_svp_task_input;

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
    xmedia_svp_task_type task_type;                  // 任务类型
    xmedia_svp_modules *modules;                     // 模型数据
    xmedia_u8 module_num;                            // 模型数量
    xmedia_void *priv;                               // 私有数据
} xmedia_svp_task_cfg;

typedef struct {
    xmedia_svp_detect_base_attr person_attr;
    xmedia_svp_detect_base_attr head_attr;
    xmedia_svp_detect_base_attr gesture_attr;
    xmedia_svp_deepsort_attr deepsort_attr;
    xmedia_u32 focal_length_px;
    xmedia_u32 head_width_cm;
    xmedia_u32 palm_width_cm;
} xmedia_svp_uav_attr;

typedef struct {
    xmedia_svp_detect_result track_result;
    xmedia_svp_detect_result head_result;
    xmedia_svp_detect_result gesture_result;
    xmedia_float head_distance;
    xmedia_bool is_hover;
    xmedia_float gesture_distance;
} xmedia_svp_uav_result;

typedef struct {
    xmedia_svp_detect_base_attr detect_attr;
    xmedia_svp_bytetracker_attr bytetracker_attr;
    xmedia_svp_area_limit_attr area_attr;
    xmedia_svp_edge_limit_attr edge_attr;
    xmedia_svp_motion_detect_attr motion_attr;
    xmedia_u32 warn_time;                            // 告警时间(秒)
} xmedia_svp_dms_attr;

typedef struct {
    xmedia_float left_ear;                           // 左眼宽高比
    xmedia_float right_ear;                          // 右眼宽高比
    xmedia_float out_mar;                            // 外嘴宽高比
    xmedia_float in_mar;                             // 内嘴宽高比
    xmedia_float pitch;                              // 俯仰角
    xmedia_float yaw;                                // 偏航角
    xmedia_float roll;                               // 翻滚角
    xmedia_bool fatigue;                             // 疲劳状态
    xmedia_bool distract;                            // 分心状态
    xmedia_bool phone;                               // 打电话状态
    xmedia_bool smoke;                               // 抽烟状态
} xmedia_svp_dms_state;

typedef struct {
    xmedia_svp_detect_result_info detect_result;
    xmedia_svp_dms_state state_result[XMEDIA_SVP_MAX_TARGET_NUM];
} xmedia_svp_dms_face_result_info;

typedef struct {
    xmedia_svp_detect_result_info phone_result;
    xmedia_svp_detect_result_info cigar_result;
    xmedia_svp_dms_face_result_info face_result;
} xmedia_svp_dms_result;

typedef struct {
    xmedia_svp_detect_base_attr detect_attr; // 检测参数
    xmedia_bool motionless_filter_enable;    // 静止过滤开关
    xmedia_bool aov_only_target;             // 只获取目标有无
} xmedia_svp_aov_attr;

typedef struct {
    xmedia_bool is_exist;
    xmedia_svp_detect_result_info detect_output;
} xmedia_svp_aov_detect_output;

typedef struct {
    xmedia_u32 focal_length_px;
    xmedia_u32 car_limit_angle;
    xmedia_float camera_height;
    xmedia_u32 plate_width;
} xmedia_svp_adas_distance_attr;

typedef struct {
    xmedia_bool is_exist;   // 标记是否有检测结果
    xmedia_s32 target_num;  // 检测到的目标数量
    xmedia_svp_detect_result_info result;  // 详细的检测结果（框、类别、置信度）
} xmedia_svp_ai_isp_attr;

typedef struct {
    xmedia_svp_detect_base_attr car_attr;
    xmedia_svp_detect_base_attr plate_attr;
    xmedia_svp_detect_base_attr person_attr;
    xmedia_svp_detect_base_attr nmv_attr;
    xmedia_svp_bytetracker_attr bytetracker_attr;
    xmedia_svp_adas_distance_attr distance_attr;
} xmedia_svp_adas_attr;

typedef struct {
    xmedia_s32 lane_point_num[XMEDIA_SVP_LANE_MAX_NUM];
    xmedia_s32 lane_fitted_point_num[XMEDIA_SVP_LANE_MAX_NUM];
    xmedia_svp_keypoint row_result[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_ROW_POINT];
    xmedia_svp_keypoint col_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_COL_POINT];
    xmedia_svp_keypoint row_fitted_result[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_svp_keypoint col_fitted_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_svp_detect_result_info car_result;
    xmedia_svp_detect_result_info plate_result;
    xmedia_svp_detect_result_info person_result;
    xmedia_svp_detect_result_info nmv_result;
    xmedia_float coeffs[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_FIT_ORDER];
    xmedia_s32 seg_mask_width;
    xmedia_s32 seg_mask_height;
    xmedia_u64 seg_mask_addr;
    xmedia_s32 lane_label_result[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_LABEL_NUM];
} xmedia_svp_adas_result;

typedef struct {
    xmedia_svp_detect_base_attr base_attr;
    xmedia_svp_bytetracker_attr bytetracker_attr;
} xmedia_svp_rcnn_attr;

/*
 *  函数功能：初始化SVP
 *  函数参数：
 *      无
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_init(xmedia_void);

/*
 *  函数功能：去初始化SVP
 *  函数参数：
 *      无
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_uninit(xmedia_void);

/*
 *  函数功能：创建一路SVP处理流程
 *  函数参数：
 *      handle  - 输出参数，创建成功返回SVP句柄
 *      model   - 输入参数，SVP模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      每个句柄对应一路SVP处理流程
 */
xmedia_s32 xmedia_svp_create(xmedia_s32 *handle, const xmedia_svp_model *model);

/*
 *  函数功能：销毁一路SVP处理流程
 *  函数参数：
 *      handle  - 输入参数，SVP处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_destroy(xmedia_s32 handle);

/*
 *  函数功能：重定向handle
 *  函数参数：
 *      old_handle  - 输入参数，旧的SVP处理流程句柄
 *      new_handle  - 输出参数，重定向后得到的SVP处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_dup_handle(xmedia_s32 old_handle, xmedia_s32 *new_handle);

/*
 *  函数功能：设置SVP处理流程的基础属性
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      attr     - 输入参数，设置SVP属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      创建后，销毁前的任意时间均可调用
 */
xmedia_s32 xmedia_svp_set_base_attr(xmedia_s32 handle, const xmedia_svp_detect_base_attr *attr);

/*
 *  函数功能：获取SVP处理流程的基础属性
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      attr     - 输出参数，获取的SVP属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_base_attr(xmedia_s32 handle, xmedia_svp_detect_base_attr *attr);

/*
 *  函数功能：设置低比特率使能
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      venc_chn - 输入参数，venc通道号
 *      enable   - 输入参数，低比特率使能
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_venc_low_bitrate(xmedia_s32 handle, xmedia_s32 venc_chn, xmedia_bool enable);

/*
 *  函数功能：获取低比特率使能
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      venc_chn - 输入参数，venc通道号
 *      enable   - 输出参数，低比特率使能
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_venc_low_bitrate(xmedia_s32 handle, xmedia_s32 venc_chn, xmedia_bool *enable);

/*
 *  函数功能：设置智能曝光使能
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      vi_pipe  - 输入参数，vi通道号
 *      enable   - 输入参数，智能曝光使能
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_smart_ae(xmedia_s32 handle, xmedia_s32 vi_pipe, xmedia_bool enable);

/*
 *  函数功能：获取智能曝光使能
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      vi_pipe  - 输入参数，vi通道号
 *      enable   - 输出参数，智能曝光使能
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_smart_ae(xmedia_s32 handle, xmedia_s32 vi_pipe, xmedia_bool *enable);

/*
 *  函数功能：开始SVP处理流程
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      input_img  - 输入参数，输入图像帧信息
 *      result     - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      创建后，销毁前的任意时间均可调用
 */
xmedia_s32 xmedia_svp_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img,
    xmedia_svp_detect_result_info *result);

/*
 *  函数功能：设置目标框面积限制
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      attr       - 输入参数，目标框面积限制属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      结构体中面积上限需大于下限
 */
xmedia_s32 xmedia_svp_set_area_limit(xmedia_s32 handle, const xmedia_svp_area_limit_attr *attr);

/*
 *  函数功能：获取目标框面积限制
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      attr       - 输出参数，目标框面积限制属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_area_limit(xmedia_s32 handle, xmedia_svp_area_limit_attr *attr);

/*
 *  函数功能：设置目标框边缘限制
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      attr       - 输入参数，目标框边缘限制属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_edge_limit(xmedia_s32 handle, const xmedia_svp_edge_limit_attr *attr);

/*
 *  函数功能：获取目标框边缘限制
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      attr       - 输出参数，目标框边缘限制属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_edge_limit(xmedia_s32 handle, xmedia_svp_edge_limit_attr *attr);

/*
 *  函数功能：设置bytetracker的属性
 *  函数参数：
 *      handle       - 输入参数，SVP处理流程句柄
 *      attr         - 输入参数，设置bytetracker属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_bytetracker(xmedia_s32 handle, const xmedia_svp_bytetracker_attr *attr);

/*
 *  函数功能：获取当前bytetracker的属性
 *  函数参数：
 *      handle       - 输入参数，SVP处理流程句柄
 *      attr         - 输出参数，获取的bytetracker属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_bytetracker(xmedia_s32 handle, xmedia_svp_bytetracker_attr *attr);

/*
 *  函数功能：设置移动目标侦测的属性
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      attr       - 输入参数，设置是否使能及相关属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_motion_detect(xmedia_s32 handle, const xmedia_svp_motion_detect_attr *attr);

/*
 *  函数功能：获取移动目标侦测的属性
 *  函数参数：
 *      handle    - 输入参数，SVP处理流程句柄
 *      attr      - 输入参数，获取是否使能及相关属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_motion_detect(xmedia_s32 handle, xmedia_svp_motion_detect_attr *attr);

/*
 *  函数功能：设置感兴趣区域的属性
 *  函数参数：
 *      handle    - 输入参数，SVP处理流程句柄
 *      attr      - 输入参数，设置感兴趣区域属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_roi(xmedia_s32 handle, const xmedia_svp_roi_attr *attr);

/*
 *  函数功能：获取感兴趣区域的属性
 *  函数参数：
 *      handle    - 输入参数，SVP处理流程句柄
 *      attr      - 输出参数，获取的感兴趣区域属性结构体
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_roi(xmedia_s32 handle, xmedia_svp_roi_attr *attr);

/*
 *  函数功能：设置SVP的灵敏度模式
 *  函数参数：
 *      handle    - 输入参数，SVP处理流程句柄
 *      mode      - 输入参数，设置SVP灵敏度模式
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_sensitive_mode(xmedia_s32 handle, xmedia_svp_sensitive_mode mode);

/*
 *  函数功能：获取SVP的灵敏度模式
 *  函数参数：
 *      handle    - 输入参数，SVP处理流程句柄
 *      mode      - 输出参数，获取SVP灵敏度模式
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_sensitive_mode(xmedia_s32 handle, xmedia_svp_sensitive_mode* mode);

/*
 *  函数功能：创建一路人脸识别处理流程
 *  函数参数：
 *      handle        - 输出参数，创建成功返回人脸识别句柄
 *      model         - 输入参数，人脸识别模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fr_create(xmedia_s32 *handle, const xmedia_svp_fr_model *model);

/*
 *  函数功能：销毁一路人脸识别处理流程
 *  函数参数：
 *      handle        - 输入参数，人脸识别处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fr_destroy(xmedia_s32 handle);

/*
 *  函数功能: 设置人脸识别的属性
 *  函数参数:
 *      handle   - 输入参数, 人脸识别处理流程句柄
 *      attr     - 输入参数, 人脸识别追踪器的属性
 *  返回值:
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_fr_set_attr(xmedia_s32 handle, const xmedia_svp_fr_attr *attr);

/*
 *  函数功能：获取人脸识别的属性
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      attr     - 输出参数，当前设置的人脸识别的属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fr_get_attr(xmedia_s32 handle, xmedia_svp_fr_attr *attr);

/*
 *  函数功能：开始人脸识别处理流程
 *  函数参数：
 *      handle           - 输入参数，人脸识别处理流程句柄
 *      input_img_small  - 输入参数，输入640x360图像帧信息
 *      input_img_big    - 输入参数，输入1920x1080图像帧信息
 *      result           - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fr_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_fr_result_info *result);
/*
 *  函数功能：获取当前SVP版本信息
 *  函数参数：
 *      version   - 输出参数，用于保存SVP版本信息
 *      len       - 输入参数，version的长度
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_version(xmedia_char *version, const xmedia_s32 len);

/*
 *  函数功能：开始人体关键点检测处理流程
 *  函数参数：
 *      handle     - 输入参数，人体关键点检测处理流程句柄
 *      input_img  - 输入参数，输入图像帧信息
 *      result     - 输出参数，处理结果信息
 *      keypoints  - 输出参数，关键点结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      创建后，销毁前的任意时间均可调用
 */
xmedia_s32 xmedia_svp_detect_keypoint_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img,
    xmedia_svp_detect_result_info *result, xmedia_svp_detect_keypoint_result_info *keypoints);

/*
 *  函数功能：创建一路人脸属性识别处理流程, 属性包括：是否戴口罩、是否戴眼镜、年龄段、性别
 *  函数参数：
 *      handle        - 输出参数，创建成功返回人脸属性识别句柄
 *      model         - 输入参数，人脸属性识别模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fva_create(xmedia_s32 *handle, const xmedia_svp_fva_model *model);

/*
 *  函数功能：销毁一路人脸属性识别处理流程
 *  函数参数：
 *      handle        - 输入参数，人脸属性识别处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fva_destroy(xmedia_s32 handle);

/*
 *  函数功能：开始人脸属性识别处理流程
 *  函数参数：
 *      handle           - 输入参数，人脸属性识别处理流程句柄
 *      input_img_small  - 输入参数，输入640x360图像帧信息
 *      input_img_big    - 输入参数，输入1920x1080图像帧信息
 *      result           - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fva_process(xmedia_s32 handle, const xmedia_svp_complex_input input_img,
    xmedia_svp_fva_result_info *result);

/*
 *  函数功能: 设置人脸属性识别的属性
 *  函数参数:
 *      handle   - 输入参数, 人脸属性识别处理流程句柄
 *      attr     - 输入参数, 人脸属性识别追踪器的属性
 *  返回值:
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_fva_set_attr(xmedia_s32 handle, const  xmedia_svp_fva_attr *attr);

/*
 *  函数功能：获取人脸属性识别的属性
 *  函数参数：
 *      handle   - 输入参数，SVP处理流程句柄
 *      attr     - 输出参数，当前设置的人脸属性识别的属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_fva_get_attr(xmedia_s32 handle, xmedia_svp_fva_attr *attr);

/*
 *  函数功能：创建一路车牌识别处理流程
 *  函数参数：
 *      handle        - 输出参数，创建成功返回车牌识别句柄
 *      model         - 输入参数，车牌识别模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_lpr_create(xmedia_s32 *handle, const xmedia_svp_lpr_model *model);

/*
 *  函数功能：销毁一路车牌识别处理流程
 *  函数参数：
 *      handle        - 输入参数，车牌识别处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_lpr_destroy(xmedia_s32 handle);

/*
 *  函数功能: 设置车牌识别的属性
 *  函数参数:
 *      handle          - 输入参数, 车牌识别处理流程句柄
 *      fr_attr         - 输入参数, 车牌识别追踪器的属性
 *  返回值:
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_lpr_set_attr(xmedia_s32 handle, const xmedia_svp_lpr_attr *lpr_attr);

/*
 *  函数功能：获取车牌识别的属性
 *  函数参数：
 *      handle   - 输入参数，车辆识别处理流程句柄
 *      fr_attr  - 输出参数，当前设置的车牌识别的属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_lpr_get_attr(xmedia_s32 handle, xmedia_svp_lpr_attr *lpr_attr);

/*
 *  函数功能：开始车牌识别处理流程
 *  函数参数：
 *      handle           - 输入参数，车牌识别处理流程句柄
 *      input_img_samall - 输入参数，输入640x360图像帧信息
 *      input_img_big    - 输入参数，输入1920x1080图像帧信息
 *      result           - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_lpr_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_lpr_result_info *result);

/*
 *  函数功能：创建一路车辆识别处理流程
 *  函数参数：
 *      handle        - 输出参数，创建成功返回车辆识别句柄
 *      model         - 输入参数，车辆识别模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_vehicle_create(xmedia_s32 *handle, const xmedia_svp_vehicle_model *model);

/*
 *  函数功能：销毁一路车辆识别处理流程
 *  函数参数：
 *      handle        - 输入参数，车辆识别处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_vehicle_destroy(xmedia_s32 handle);

/*
 *  函数功能: 设置车辆识别的属性
 *  函数参数:
 *      handle          - 输入参数, 车辆识别处理流程句柄
 *      fr_attr         - 输入参数, 车辆识别追踪器的属性
 *  返回值:
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_vehicle_set_attr(xmedia_s32 handle, const xmedia_svp_vehicle_attr *vehicle_attr);

/*
 *  函数功能：获取车辆识别的属性
 *  函数参数：
 *      handle   - 输入参数，车辆识别处理流程句柄
 *      fr_attr  - 输出参数，当前设置的车辆识别的属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_vehicle_get_attr(xmedia_s32 handle, xmedia_svp_vehicle_attr *vehicle_attr);

/*
 *  函数功能：开始车辆识别处理流程
 *  函数参数：
 *      handle           - 输入参数，车辆识别处理流程句柄
 *      input_img_samall - 输入参数，输入640x360图像帧信息
 *      input_img_big    - 输入参数，输入1920x1080图像帧信息
 *      result           - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_vehicle_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_vehicle_result_info *result);

/*
 *  函数功能：创建一路手势识别处理流程
 *  函数参数：
 *      handle           - 输入参数，人脸识别处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_gesture_create(xmedia_s32 *handle, const xmedia_svp_gesture_model *model);

/*
*  函数功能：销毁手势识别处理流程
*  函数参数：
*      handle        - 输入参数，手势识别处理流程句柄
*  返回值：
*      XMEDIA_SUCCESS - 函数执行成功
*      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_gesture_destroy(xmedia_s32 handle);

/*
*  函数功能: 设置手势识别的属性
*  函数参数:
*      handle           - 输入参数, 手势识别处理流程句柄
*      fr_attr          - 输入参数, 手势识别追踪器的属性
*  返回值:
*      XMEDIA_SUCCESS - 函数执行成功
*/
xmedia_s32 xmedia_svp_gesture_set_attr(xmedia_s32 handle, const xmedia_svp_gesture_attr *gesture_attr);

/*
*  函数功能：获取手势识别的属性
*  函数参数：
*      handle   - 输入参数，AI处理流程句柄
*      fr_attr  - 输出参数，当前设置的手势识别的属性
*  返回值：
*      XMEDIA_SUCCESS - 函数执行成功
*      XMEDIA_FAILURE - 函数执行失败
*/
xmedia_s32 xmedia_svp_gesture_get_attr(xmedia_s32 handle, xmedia_svp_gesture_attr *gesture_attr);

/*
*  函数功能：手势开始处理流程
*  函数参数：
*      handle           - 输入参数，手势识别处理流程句柄
*      input_img_samall - 输入参数，输入640x360图像帧信息
*      input_img_big    - 输入参数，输入大于1920x1080图像帧信息
*      result           - 输出参数，处理结果信息
*  返回值：
*      XMEDIA_SUCCESS - 函数执行成功
*      XMEDIA_FAILURE - 函数执行失败
*/

xmedia_s32 xmedia_svp_gesture_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_gesture_result_info *result,
    xmedia_svp_detect_result_info *tracker_result);

/*
 *  函数功能：客流量统计 计算进入和离开人数
 *  函数参数：
 *      handle      - 输入参数，SVP处理流程句柄
 *      svp_src_img - 输入参数，输入640x360图像帧信息
 *      input_info  - 输入参数，定义检测区域和两条跨越线来对进入离开进行统计、定义进入离开方向等信息
 *      output_info - 输出参数，目标检测及客流量相关结果
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_passenger_flow_statistics_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info);

/*
 *  函数功能：离岗检测
 *  函数参数：
 *      handle      - 输入参数，SVP处理流程句柄
 *      svp_src_img - 输入参数，输入640x360图像帧信息
 *      input_info  - 输入参数，定义检测区域
 *      output_info - 输出参数，目标检测和区域统计结果
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_off_duty_detect_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_off_duty_input_info *input_info, xmedia_svp_off_duty_output_info *output_info);

/*
 *  函数功能：AI周界检测  包含周界入侵+周界检测+非法停车+人员聚集+进入区域+离开区域
 *  函数参数：
 *      handle_info - 输入参数，AI处理流程句柄集合,根据需要设置1-2个  人 车 模型
 *      svp_src_img  - 输入参数，输入640x360图像帧信息
 *      input_info  - 输入参数，相关的区域坐标、界限坐标以及阈值等信息
 *      output_info - 输出参数，目标识别及周界检测相关结果，包括过程中的记录信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_boundary_detect_process(xmedia_svp_handle_info* handle_info,xmedia_svp_input_image *svp_src_img,
    xmedia_svp_boundary_input_info *input_info, xmedia_svp_boundary_output_info *output_info);

/*
 *  函数功能：创建一路deepsort处理流程
 *  函数参数：
 *      handle  - 输出参数，创建成功返回SVP句柄
 *      model   - 输入参数，SVP模型信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_deepsort_create(xmedia_s32 *handle, xmedia_svp_modules *model);

/*
 *  函数功能：销毁一路deepsort处理流程
 *  函数参数：
 *      handle  - 输入参数，SVP处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_deepsort_destroy(xmedia_s32 handle);

/*
 *  函数功能：开始deepsort处理流程
 *  函数参数：
 *      handle           - 输入参数，处理流程句柄
 *      input_img        - 输入参数，输入640x360图像帧信息
 *      targets          - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_deepsort_run(xmedia_s32 handle, xmedia_svp_detect_result_info *targets, const xmedia_svp_input_image *input_img);

/*
 *  函数功能：设置deepsort的属性
 *  函数参数：
 *      handle       - 输入参数，SVP处理流程句柄
 *      attr         - 输入参数，设置bytetracker属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_set_deepsort(xmedia_s32 handle, const xmedia_svp_deepsort_attr *attr);

/*
 *  函数功能：获取当前deepsort的属性
 *  函数参数：
 *      handle       - 输入参数，SVP处理流程句柄
 *      attr         - 输出参数，获取的bytetracker属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_get_deepsort(xmedia_s32 handle, xmedia_svp_deepsort_attr *attr);

/*
 *  函数功能：创建一路svp_task处理流程
 *  函数参数：
 *      handle  - 输出参数，创建成功返回SVP句柄
 *      cfg     - 输入参数，svp_task配置信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      每个句柄对应一路svp_task处理流程
 */
xmedia_s32 xmedia_svp_task_create(xmedia_s32 *handle, const xmedia_svp_task_cfg cfg);

/*
 *  函数功能：设置svp_task处理流程的基础属性
 *  函数参数：
 *      handle    - 输入参数，svp_task处理流程句柄
 *      task_attr - 输入参数，设置svp_task属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      创建后，销毁前的任意时间均可调用
 */
xmedia_s32 xmedia_svp_task_set_attr(xmedia_s32 handle, const xmedia_void *task_attr);

/*
 *  函数功能：获取svp_task处理流程的基础属性
 *  函数参数：
 *      handle    - 输入参数，svp_task处理流程句柄
 *      task_attr - 输出参数，获取的svp_task属性
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_task_get_attr(xmedia_s32 handle, xmedia_void *task_attr);

/*
 *  函数功能：开始svp_task处理流程
 *  函数参数：
 *      handle     - 输入参数，SVP处理流程句柄
 *      input      - 输入参数，输入图像帧信息
 *      output     - 输出参数，处理结果信息
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 *  注意：
 *      创建后，销毁前的任意时间均可调用
 */
xmedia_s32 xmedia_svp_task_process(xmedia_s32 handle, const xmedia_svp_task_input *input, xmedia_void *output);

/*
 *  函数功能：销毁一路svp_task处理流程
 *  函数参数：
 *      handle  - 输入参数，SVP处理流程句柄
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_svp_task_destroy(xmedia_s32 handle);

#ifdef __cplusplus
}
#endif

#endif
