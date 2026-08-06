#ifndef __DEMO_NPU_H
#define __DEMO_NPU_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <math.h>
#include <dirent.h>

#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vi.h"
#include "sample_comm_vpss.h"
#include "sample_comm_venc.h"
#include "sample_comm_isp.h"
#include "sample_comm_livestream.h"

#include "xmedia_svp.h"
#include "xmedia_mmz.h"
#include "xmedia_vgs.h"
#include "xmedia_tde.h"

#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libavutil/mem.h"
#include "libswscale/swscale.h"
#include "libavutil/file.h"
#include "libavutil/imgutils.h"
#include "libavutil/pixfmt.h"
#include "xmedia_ive_common.h"
#include "xmedia_ive.h"


#include "common.h"
#include "data_base.h"
#include "common/cJSON.h"

#include "canvas.h"
#include "canvas_font.h"
#include "svp_opencv.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

// 每层feature_map对应三个尺度的anchor
#define ANCHOR_NUM 3
#define NPU_TARGET_MAX 64

#define VENC_MAX_CHN_CNT 3
#define INBUF_SIZE (4096)

#define APP_LISTEN_PORT  554
#define APP_MAX_CONN_NUM 4
#define APP_PATTERN_NAME "livestream"

#define SCORE_LEN   (128)
#define CONVERT_TO_32BIT_ADDR(Addr) (void*)(xmedia_ulong)(Addr)
#define CONVERT_TO_64BIT_ADDR(Addr) (xmedia_u64)(xmedia_ulong)(Addr)

#define SAMPLE_MAX_STRING_NUM 64
#define MAX_EDGE_NUM 6
#define FOUR_SIDE 4
#define MAX_LEN_SAVE_NAME 256
#define MAX_HANDLE_NUM 3
// yolov5输出层数
#define SAMPLE_LAYER_MIN_NUM  3
#define SAMPLE_LAYER_NUM_FOUR 4

#define HEAD_WIDTH_CM 15
#define PALM_WIDTH_CM 9
#define FOCAL_LENGTH_PX 500 // (4 * 640)/5.12
#define SVP_SMALL_STREAM_W 640
#define SVP_SMALL_STREAM_H 360
#define SVP_BIG_STREAM_W 1920
#define SVP_BIG_STREAM_H 1080

// adas中的显示
#define USE_OSD 1

// 调试打印开关 - 设为1开启所有调试打印，设为0关闭
#define SQ_ADAS_DEBUG_PRINT 0

#if SQ_ADAS_DEBUG_PRINT
#define SQ_ADAS_PRT(fmt...)   \
        do {\
            printf("[%s]-%d: ", __FUNCTION__, __LINE__);\
            printf(fmt);\
        } while(0)
#else
#define SQ_ADAS_PRT(fmt...)   do {} while(0)
#endif

#ifdef DEBUG_TIME
#include <sys/time.h>

__attribute__((unused))static struct timeval g_stTimeCostStart;
__attribute__((unused))static struct timeval g_stTimeCostEnd;

#define TIME_COST_START()   do {    \
    gettimeofday(&g_stTimeCostStart,NULL); \
} while(0)

#define TIME_COST_END()   do {    \
        gettimeofday(&g_stTimeCostEnd,NULL); \
} while(0)

#define TIME_COST_PRINT(info)   do { \
    xmedia_u64 u64TimeUseMs = (g_stTimeCostEnd.tv_sec - g_stTimeCostStart.tv_sec) * 1000 \
                      + (g_stTimeCostEnd.tv_usec - g_stTimeCostStart.tv_usec) / 1000;   \
    printf("%s cost time:%llu ms\n",info,u64TimeUseMs);  \
} while(0)
#endif

typedef struct {
    xmedia_s32 target_num;
    xmedia_char save_name[MAX_LEN_SAVE_NAME];
} save_picture_name;

typedef struct {
    time_t pass_flow_report_time;
    xmedia_u32 total_enter_num;
    xmedia_u32 total_leave_num;
} PASS_FLOW_STAT_DATA;

typedef struct {
    time_t first_alarm_time;
    xmedia_bool flag_used;
} sample_repeated_off_duty_attr;

typedef struct{
    xmedia_u32 width;
    xmedia_u32 height;
} rect_size;

typedef struct RECT_S
{
    xmedia_s32 s32X;
    xmedia_s32 s32Y;
    xmedia_u32 u32Width;
    xmedia_u32 u32Height;
} RECT_S;

typedef struct POINT_S
{
    xmedia_s32 s32X;
    xmedia_s32 s32Y;
} POINT_S;


typedef enum PIXEL_FORMAT_E
{
    PIXEL_FORMAT_RGB_444 = 0,
    PIXEL_FORMAT_RGB_555,
    PIXEL_FORMAT_RGB_565,
    PIXEL_FORMAT_RGB_888,

    PIXEL_FORMAT_BGR_444,
    PIXEL_FORMAT_BGR_555,
    PIXEL_FORMAT_BGR_565,
    PIXEL_FORMAT_BGR_888,

    PIXEL_FORMAT_ARGB_1555,
    PIXEL_FORMAT_ARGB_4444,
    PIXEL_FORMAT_ARGB_8565,
    PIXEL_FORMAT_ARGB_8888,
    PIXEL_FORMAT_ARGB_2BPP,

    PIXEL_FORMAT_ABGR_1555,
    PIXEL_FORMAT_ABGR_4444,
    PIXEL_FORMAT_ABGR_8565,
    PIXEL_FORMAT_ABGR_8888,

    PIXEL_FORMAT_RGB_BAYER_8BPP,
    PIXEL_FORMAT_RGB_BAYER_10BPP,
    PIXEL_FORMAT_RGB_BAYER_12BPP,
    PIXEL_FORMAT_RGB_BAYER_14BPP,
    PIXEL_FORMAT_RGB_BAYER_16BPP,


    PIXEL_FORMAT_YVU_PLANAR_422,
    PIXEL_FORMAT_YVU_PLANAR_420,
    PIXEL_FORMAT_YVU_PLANAR_444,

    PIXEL_FORMAT_YVU_SEMIPLANAR_422,
    PIXEL_FORMAT_YVU_SEMIPLANAR_420,
    PIXEL_FORMAT_YVU_SEMIPLANAR_444,

    PIXEL_FORMAT_YUV_SEMIPLANAR_422,
    PIXEL_FORMAT_YUV_SEMIPLANAR_420,
    PIXEL_FORMAT_YUV_SEMIPLANAR_444,

    PIXEL_FORMAT_YUYV_PACKAGE_422,
    PIXEL_FORMAT_YVYU_PACKAGE_422,
    PIXEL_FORMAT_UYVY_PACKAGE_422,
    PIXEL_FORMAT_VYUY_PACKAGE_422,
    PIXEL_FORMAT_YYUV_PACKAGE_422,
    PIXEL_FORMAT_YYVU_PACKAGE_422,
    PIXEL_FORMAT_UVYY_PACKAGE_422,
    PIXEL_FORMAT_VUYY_PACKAGE_422,
    PIXEL_FORMAT_VY1UY0_PACKAGE_422,

    PIXEL_FORMAT_YUV_400,
    PIXEL_FORMAT_UV_420,


    PIXEL_FORMAT_BGR_888_PLANAR,
    PIXEL_FORMAT_HSV_888_PACKAGE,
    PIXEL_FORMAT_HSV_888_PLANAR,
    PIXEL_FORMAT_LAB_888_PACKAGE,
    PIXEL_FORMAT_LAB_888_PLANAR,
    PIXEL_FORMAT_S8C1,
    PIXEL_FORMAT_S8C2_PACKAGE,
    PIXEL_FORMAT_S8C2_PLANAR,
    PIXEL_FORMAT_S8C3_PLANAR,
    PIXEL_FORMAT_S16C1,
    PIXEL_FORMAT_U8C1,
    PIXEL_FORMAT_U16C1,
    PIXEL_FORMAT_S32C1,
    PIXEL_FORMAT_U32C1,
    PIXEL_FORMAT_U64C1,
    PIXEL_FORMAT_S64C1,

    PIXEL_FORMAT_BUTT
} PIXEL_FORMAT_E;

typedef struct BITMAP_S
{
    PIXEL_FORMAT_E enPixelFormat;
    xmedia_u32 u32Width;
    xmedia_u32 u32Height;
    xmedia_void* ATTRIBUTE pData;
} BITMAP_S;

struct video_decoder {
    const AVCodec* codec;
    AVFormatContext* format_ctx;
    AVCodecContext* codec_ctx;
    struct SwsContext* sws_context;
    struct SwsContext* sws_context_big;
    AVFrame* frame;
    AVFrame* frame_nv21;
    AVFrame* frame_nv21_big;
    AVPacket* packet;
    xmedia_u8* buffer;
    xmedia_u8* buffer_big;
    xmedia_s8 video_stream_index;
};

typedef struct {
    xmedia_char *img_buffer[2];           /* 帧存地址,img_buffer[0]:y,img_buffer[1]:uv*/
    xmedia_u32 width;                     /* 宽度 */
    xmedia_u32 hight;                     /* 长度 */
} svp_cv_image;

typedef struct{
    xmedia_bool thread_start;
    xmedia_s32 venc_chn[VENC_MAX_CHN_NUM];
    xmedia_s32 cnt;
    xmedia_s32 save_stream;
    xmedia_bool save_jpeg;
    xmedia_char save_stream_path[VENC_FILE_PATH_SIZE];
    xmedia_char save_jpeg_path[VENC_FILE_PATH_SIZE];
    xmedia_u32 stream_timeout_cnt;
} venc_get_stream_para;


struct sample_media_configs {
    xmedia_s32 vi_pipe;
    xmedia_s32 vpss_grp;
    xmedia_s32 vpss_chn;
    xmedia_s32 vpss_big_chn;
    xmedia_s32 venc_chn;
};

typedef enum {
    SAMPLE_AI_INPUT_TYPE_SENSOR,
    SAMPLE_AI_INPUT_TYPE_VIDEO,
    SAMPLE_AI_INPUT_TYPE_JPEG,
    SAMPLE_AI_INPUT_TYPE_YUV,
} sample_svp_input_type;

typedef enum {
    SAMPLE_AI_OUTPUT_TYPE_RTSP = 1,
    SAMPLE_AI_OUTPUT_TYPE_VIDEO = 2,
    SAMPLE_AI_OUTPUT_TYPE_JPEG = 4,
} sample_svp_output_type;

typedef enum {
    SAMPLE_SVP_ALG_TYPE_PERSON,                       // 人形检测
    SAMPLE_SVP_ALG_TYPE_FACE,                         // 人脸检测
    SAMPLE_SVP_ALG_TYPE_CAR,                          // 车形检测
    SAMPLE_SVP_ALG_TYPE_PET,                          // 宠物检测
    SAMPLE_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE,        // 非机动车检测
    SAMPLE_SVP_ALG_TYPE_PERSON_CAR_NMV,               // 人+车+非机动车检测
    SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION,             // 人脸识别
    SAMPLE_SVP_ALG_TYPE_PERSON_KEYPOINT,              // 人体关键点检测
    SAMPLE_SVP_ALG_TYPE_FACE_AGE,                     // 年龄分类
    SAMPLE_SVP_ALG_TYPE_FACE_MASK,                    // 口罩分类
    SAMPLE_SVP_ALG_TYPE_FACE_GLASSES,                 // 眼镜分类
    SAMPLE_SVP_ALG_TYPE_FACE_GENDER,                  // 性别分类
    SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE,               // 人脸属性
    SAMPLE_SVP_ALG_TYPE_LPR,                          // 车牌识别
    SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION,          // 车牌识别
    SAMPLE_SVP_ALG_TYPE_HEAD,                         // 人头检测
    SAMPLE_SVP_ALG_TYPE_PASSENGER_FLOW_STATISTICS,    // 客流量统计
    SAMPLE_SVP_ALG_TYPE_OFF_DUTY,                     // 离岗检测
    SAMPLE_SVP_ALG_TYPE_BOUNDARY,                     // 周界检测
    SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION,          // 手势识别
    SAMPLE_SVP_ALG_TYPE_FIREWORKS,                    // 烟火检测
    SAMPLE_SVP_ALG_TYPE_UAV_HOVER,                    // 无人机悬停
    SAMPLE_SVP_ALG_TYPE_DMS,                          // DMS检测
    SAMPLE_SVP_ALG_TYPE_PACK,                         // 包裹检测
    SAMPLE_SVP_ALG_TYPE_BARREL,                       // yolov5开源检测
    SAMPLE_SVP_ALG_TYPE_AOV_PERSON,                   // AOV人形检测
    SAMPLE_SVP_ALG_TYPE_ADAS,                         // 高级驾驶辅助系统
    SAMPLE_SVP_ALG_TYPE_PERSON_RCNN,                  // 人形检测二阶段
    SAMPLE_SVP_ALG_TYPE_CAR_RCNN,                     // 车形检测二阶段
    SAMPLE_SVP_ALG_TYPE_PET_RCNN,                     // 宠物检测二阶段
    SAMPLE_SVP_ALG_TYPE_PERSON_NMV_RCNN,              // 人非检测二阶段
    SAMPLE_SVP_ALG_TYPE_PERSON_NMV_720P_RCNN,         // 人非检测(720p)二阶段
    SAMPLE_SVP_ALG_TYPE_SQ_ADAS,                         // 陕汽高级驾驶辅助系统
    SAMPLE_SVP_ALG_TYPE_SQ_ISP,                         // 陕汽ISP 
    SAMPLE_SVP_ALG_TYPE_SQ_AI_ISP,   // 新增 AI-ISP 
} sample_svp_alg_type;

// vgs
#define VGS_PRIVATE_DATA_LEN 6

typedef xmedia_s32 VGS_HANDLE;

typedef enum VGS_COLOR_REVERT_MODE_E {
    VGS_COLOR_REVERT_NONE = 0,
    VGS_COLOR_REVERT_RGB,
    VGS_COLOR_REVERT_ALPHA,
    VGS_COLOR_REVERT_BOTH,
    VGS_COLOR_REVERT_BUTT
} VGS_COLOR_REVERT_MODE_E;

typedef struct VGS_OSD_REVERT_S {
    RECT_S stSrcRect;
    VGS_COLOR_REVERT_MODE_E enColorRevertMode;
} VGS_OSD_REVERT_S;

typedef struct VGS_TASK_ATTR_S {
    xmedia_video_frame_info stImgIn;
    xmedia_video_frame_info stImgOut;
    xmedia_u64 au64PrivateData[4];
    xmedia_u32 reserved;
} VGS_TASK_ATTR_S;

typedef struct VGS_DRAW_LINE_S {
    POINT_S stStartPoint;
    POINT_S stEndPoint;
    xmedia_u32 u32Thick;
    xmedia_u32 u32Color;
} VGS_DRAW_LINE_S;

typedef enum VGS_COVER_TYPE_E {
    COVER_RECT = 0,
    COVER_QUAD_RANGLE,
    COVER_BUTT
} VGS_COVER_TYPE_E;

typedef struct VGS_QUADRANGLE_COVER_S {
    xmedia_bool bSolid;
    xmedia_u32 u32Thick;
    POINT_S stPoint[4];
} VGS_QUADRANGLE_COVER_S;

typedef struct VGS_ADD_COVER_S {
    VGS_COVER_TYPE_E enCoverType;
    union {
        RECT_S stDstRect;
        VGS_QUADRANGLE_COVER_S stQuadRangle;
    };

    xmedia_u32 u32Color;
} VGS_ADD_COVER_S;

typedef struct VGS_ADD_OSD_S {
    RECT_S stRect;
    xmedia_u32 u32BgColor;
    PIXEL_FORMAT_E enPixelFmt;
    xmedia_u64 u64PhyAddr;
    xmedia_u32 u32Stride;
    xmedia_u32 u32BgAlpha;
    xmedia_u32 u32FgAlpha;
    xmedia_bool bOsdRevert;
    VGS_OSD_REVERT_S stOsdRevert;
    xmedia_u16 u16ColorLUT[2];
} VGS_ADD_OSD_S;

typedef enum VGS_SCLCOEF_MODE_E {
    VGS_SCLCOEF_NORMAL = 0,
    VGS_SCLCOEF_TAP2 = 1,
    VGS_SCLCOEF_TAP4 = 2,
    VGS_SCLCOEF_TAP6 = 3,
    VGS_SCLCOEF_TAP8 = 4,
    VGS_SCLCOEF_BUTT
} VGS_SCLCOEF_MODE_E;

typedef struct {
    time_t distract_start_time;
    xmedia_bool distract;
    xmedia_u8 distract_frame;
    xmedia_s32 tracker_id;
} sample_dms_alarm;

typedef struct {
    sample_svp_input_type input_type;
    xmedia_char input_path[64];
    xmedia_u32 input_image_h;
    xmedia_u32 input_image_w;
    xmedia_u32 start_num; // 文件开始编号
    xmedia_u32 end_num; // 文件结束编号
    xmedia_u32 padding_width; // 补零位数
    xmedia_char prefix[32]; // 文件前缀
    xmedia_char extension[32]; // 文件后缀

    xmedia_u32 output_type;
    xmedia_char output_video_path[64];
    xmedia_char output_jpg_path[64];

    struct sample_media_configs media_config;

    xmedia_bool is_enable;//总开关

    /* 设置 age, 仅区分目标类别，人、脸、车、非，不区分白天或红外 */
    xmedia_u32 person_age_thrd;
    xmedia_u32 face_age_thrd;
    xmedia_u32 car_age_thrd;
    xmedia_u32 noncar_age_thrd;

    //第一个模型
    xmedia_float detect_threshold;
    xmedia_float iou_threshold;
    xmedia_u32 max_target_num;
    xmedia_bool boxarea_limit_enable;
    xmedia_float min_area;
    xmedia_float max_area;
    xmedia_bool boxedge_limit_enable;
    xmedia_float w_edge;
    xmedia_float h_edge;

    xmedia_bool external_anchor_enable;
    // detect_anchors ai_anchors;

    xmedia_float sample_classifier_thres;        // 分类器阈值

    // bytetracker
    xmedia_bool  byte_tracker_enable;
    xmedia_float high_score_thres;
    xmedia_float activated_tracker_thres;
    xmedia_float tracked_tracker_thres;
    xmedia_float unactivated_tracker_thres;
    xmedia_u32 track_age_thres;

    // deepsort
    xmedia_bool deepsort_enable;
    xmedia_float max_feature_distance;
    xmedia_float min_feature_distance;
    xmedia_float max_iou_distance;
    xmedia_u32 iou2feature;
    xmedia_u32 max_age;

    xmedia_bool  motion_detect_enable;
    xmedia_float motion_detect_to_motion_thres;
    xmedia_float motion_detect_to_stillness_thres;
    xmedia_u32   motion_detect_fps_thres;


    // 人脸识别
    xmedia_float keypoint_score;
    xmedia_float clockwise_thres;
    xmedia_float anticlockwise_thres;
    xmedia_float left_thres;
    xmedia_float right_thres;
    xmedia_float upward_thres;
    xmedia_float downward_thres;
    xmedia_bool fr_debug_enable;
    xmedia_bool fr_recognition_flag;

    // 车牌车辆识别
    xmedia_u32 max_num;
    xmedia_u32 min_width;
    xmedia_u32 min_height;
    xmedia_u32 detect_point_num;
    xmedia_u32 trigger_roi_num;
    xmedia_u32 point_num;
    xmedia_bool lpr_road_enable;
    xmedia_u32 min_matching_times;
    xmedia_float report_threshold;
    xmedia_float matching_min_threshold;
    xmedia_u32 plate_save_time_s;
    xmedia_float detect_roi[12];
    xmedia_float trigger_roi[12];

    // 数据库
    db_attr *g_db_handle;
    xmedia_bool add_flag;
    xmedia_char delete_name[VENC_MAX_NAME_LEN];
    xmedia_char add_name[VENC_MAX_NAME_LEN];
    xmedia_bool delete_flag;
    xmedia_char person_name[64];

    // sample类别
    sample_svp_alg_type detect_type;

    // 周界检测类型
    xmedia_u32 boundary_type;

    // 测距参数
    xmedia_u32 focal_length_px;
    xmedia_u32 head_width_cm;
    xmedia_u32 palm_width_cm;
} sample_ai_configs;

xmedia_s32 get_json_conf(sample_ai_configs *ai_ex_configs);

xmedia_s32 video_decode_init(xmedia_char* path, struct video_decoder* decoder,
                            sample_ai_configs *ai_ex_configs, xmedia_u32 h, xmedia_u32 w);

xmedia_s32 video_decoder_process(xmedia_u8* data,xmedia_u8* data_big, struct video_decoder* decoder,
    sample_ai_configs *ai_ex_configs, xmedia_bool *svp_start_flag, xmedia_u32 h, xmedia_u32 w);

xmedia_s32 jpeg_to_yuv_mt(const xmedia_char *input_filename, uint8_t *data,
    uint8_t *data_big, sample_ai_configs *ai_ex_configs, xmedia_u32 h, xmedia_u32 w);

xmedia_s32 sample_yuv_resize(uint8_t *data, xmedia_u32 input_width,xmedia_u32 input_height,
    uint8_t *data_small_out, uint8_t *data_big_out, sample_ai_configs *ai_ex_configs);

/* resize helper using VGS: input/output are planar Y/UV buffers packed as expected by svp_cv_image */
xmedia_s32 sample_svp_img_resize(const svp_cv_image *input_img, svp_cv_image *output_img);

// yuv图片合到一起的输入
xmedia_s32 get_input_one_data(xmedia_void *p, xmedia_s32 width, xmedia_s32 height, const xmedia_char *filename);

xmedia_void read_json1(const xmedia_char *json_name, xmedia_char *path, xmedia_char *name);

xmedia_s32 get_region_config(xmedia_svp_boundary_input_info *boundary_input,xmedia_svp_off_duty_input_info *off_duty,
    xmedia_svp_pass_flow_stat_input_info *pass_flow, xmedia_char *filename);

xmedia_void* set_pass_flow_stat_config(xmedia_svp_pass_flow_stat_input_info* input_info);

xmedia_void* set_off_duty_config(xmedia_svp_off_duty_input_info *input_info);

xmedia_void* set_boundary_config(xmedia_svp_boundary_input_info* input_info);

xmedia_s32 svp_common_type_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img,
    sample_ai_configs *ai_ex_configs, xmedia_s32 *target_num);

xmedia_s32 face_rec_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_input_image *svp_src_img_big, sample_ai_configs *ai_ex_configs, xmedia_s32 *target_num);

xmedia_s32 face_class_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_input_image *svp_src_img_big, sample_ai_configs *ai_ex_configs, xmedia_s32 *target_num);

xmedia_s32 person_keypoint_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img, xmedia_s32 *target_num);

xmedia_s32 face_attr_process(xmedia_s32 svp_handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_input_image *svp_src_img_big, xmedia_s32 *target_num);

xmedia_s32 lpr_recognition_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_input_image *svp_src_img_big, FILE *lpr_file,
    save_picture_name *g_save_picture_name, xmedia_s32 *target_num);

xmedia_s32 vehicle_recognition_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
        xmedia_svp_input_image *svp_src_img_big, xmedia_s32 *target_num);

xmedia_s32 passenger_flow_statistics_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info* pfs_input_info, xmedia_svp_pass_flow_stat_output_info* pfs_output_info,
    PASS_FLOW_STAT_DATA *pass_flow_stat_data, xmedia_s32 *target_num);

xmedia_s32 off_duty_detect_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_off_duty_input_info *off_duty_input_info,xmedia_svp_off_duty_output_info *off_duty_output_info,
    xmedia_s32 *target_num);

xmedia_s32 boundary_detect_process(xmedia_svp_handle_info* handle_info, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_boundary_input_info *input_info, xmedia_svp_boundary_output_info *output_info, xmedia_s32 *target_num);

xmedia_s32 gesture_recognition_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_s32 *target_num);

xmedia_s32 sample_uav_hover_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
    xmedia_s32 *target_num);

xmedia_s32 sample_dms_detect_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
    xmedia_s32 *target_num);

xmedia_s32 sample_aov_person_detect_process(xmedia_s32 svp_handle,
    const xmedia_svp_task_input *input, xmedia_s32 *target_num);

xmedia_s32 sample_adas_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
        xmedia_s32 *target_num);

xmedia_s32 sq_adas_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
        xmedia_s32 *target_num, xmedia_bool is_show_lane);

xmedia_s32 sq_ai_isp_process(xmedia_s32 svp_handle, xmedia_svp_task_input *task_input, xmedia_s32 *target_num);

xmedia_s32 sample_rcnn_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
    xmedia_s32 *target_num);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif // __DEMO_NPU_H
