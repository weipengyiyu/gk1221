#ifndef __VIDEO_ATTRIBUTE_NN__
#define __VIDEO_ATTRIBUTE_NN__

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp.h"
#include "xmedia_svp_quantize.h"
#include "svp_comm.h"

#include "xmedia_venc.h"
#include "xmedia_sys.h"
#include "xmedia_vgs.h"
#include "xmedia_tde.h"
#include "xmedia_isp.h"
#include "yolov5.h"
#include "svp_bytetracker.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 检测模型输入默认分辨率  */
#define INPUT_DEFAULT_WIDE 640
#define INPUT_DEFAULT_HIGH 360

/** 人脸属性结构化清理时间  */
#define FVA_TIMEOUT_RECONFIRM 4000LLU
/** 人脸属性结构化追踪阈值  */
#define HEAD_TRACKER_AGE_IN 2
/** 人脸属性年龄分类  */
#define FVA_AGE_CLASS_TYPE 4

typedef struct {
    xmedia_npu_model                npu_model;
    xmedia_svp_cpxmode_single_type  cpxmode_single_type;
    xmedia_float                    thres;
} common_model_param;


typedef struct {
    xmedia_bool used_flag;
    xmedia_u32 tracker_age;
    xmedia_s8 wear_mask;
    xmedia_s8 wear_glasses;
    xmedia_s8 woman_class;
    xmedia_u8 age_class_cnt[FVA_AGE_CLASS_TYPE];  // 老人、成人、青少年、小孩顺序计数
    xmedia_u32  lost_num;  
    xmedia_u64  retime;
    xmedia_float face_score;
} face_history_result;

typedef struct {

    face_history_result vaf_history_arry[SVP_MAX_LOST_COUNT * XMEDIA_SVP_MAX_TARGET_NUM];
} video_attribute_face;


typedef struct {
    xmedia_s32 sobel_thres;
} va_ive_sobel_attr;

typedef struct {
    xmedia_float clockwise_thres;
    xmedia_float anticlockwise_thres;
    xmedia_float left_thres;
    xmedia_float right_thres;
    xmedia_float upward_thres;
    xmedia_float downward_thres;
} va_face_pose_attr;

typedef struct {
    xmedia_u8 face_attr_cnt_thd;
    va_face_pose_attr   pose_attr;
    va_ive_sobel_attr      sobel_attr;
    video_attribute_face face_attr;             //人脸属性历史数组
    xmedia_u32 luma_thres;                      // 人脸亮度阈值
    xmedia_svp_alg_type alg_type;               // 视频结构检测类别
    xmedia_u32          model_num;              // 模型数量
    detect_param        *person_detect_attr;
    detect_param        *face_detect_attr;
    common_model_param  *common_model_attr[10];
    xmedia_u8 tracker_age_in;
    xmedia_u64 fva_timeout_reconfirm;
    xmedia_void         *private;               // 实例私有数据
    FILE *              debug_file;             // 运行期间保存中间信息
} video_attribute_param;




xmedia_s32 common_model_init(common_model_param *attr, const xmedia_svp_modules *common_model);
xmedia_s32 video_attribute_nn_process(video_attribute_param *param , const xmedia_svp_complex_input *image,
                                        xmedia_svp_fva_result_info *result);


#ifdef __cplusplus
}
#endif

#endif
