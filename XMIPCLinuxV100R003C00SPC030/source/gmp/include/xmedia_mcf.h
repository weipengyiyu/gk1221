/*
 * Copyright (c); XMEDIA. All rights reserved.
 */

#ifndef __XMEDIA_MCF_H__
#define __XMEDIA_MCF_H__

#include "xmedia_video_common.h"
#include "xmedia_sys.h"
#include "xmedia_isp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define XMEDIA_MCF_BIAS_LUT_NUM         9
#define XMEDIA_MCF_WEIGHT_LUT_NUM       33
#define XMEDIA_MCF_CC_UV_GAIN_LUT_NUM   256

typedef struct {
    xmedia_bool nr_en;                          // 3DNR使能开关
    xmedia_video_compress_mode cmp_mode;        // 参考帧压缩模式
} xmedia_mcf_nr_attr;

typedef struct {
    xmedia_s32 ichn;                            // 输入通道号
    xmedia_u32 width;                           // 输入图像宽度，用于计算内部buffer大小
    xmedia_u32 height;                          // 输入图像高度，用于计算内部buffer大小
    xmedia_video_pixel_format pixel_format;     // 输入图像像素格式，用于计算内部buffer大小
    xmedia_mcf_nr_attr nr_attr;                 // 3DNR属性
    xmedia_u32 vb_num;                          // 内部处理私有VB数量
} xmedia_mcf_ichn_config;

typedef enum {
    XMEDIA_MCF_WORK_MODE_FUSION = 0,            // 输出融合后图像
    XMEDIA_MCF_WORK_MODE_COLOR,                 // 输出彩色路图像
    XMEDIA_MCF_WORK_MODE_MONO,                  // 输出黑白路图像
    XMEDIA_MCF_WORK_MODE_MAX
} xmedia_mcf_work_mode;

typedef struct {
    xmedia_mcf_work_mode work_mode;             // 工作模式
    xmedia_bool sync_en;                        // 黑白、彩色两路图像同步使能开关
    xmedia_mcf_ichn_config color_chn_cfg;       // 彩色路配置
    xmedia_mcf_ichn_config mono_chn_cfg;        // 黑白路配置
    xmedia_video_frame_rate_ctrl frm_rate_ctrl; // 帧率控制参数
} xmedia_mcf_pipe_config;

typedef enum {
    XMEDIA_MCF_FUSION_ALPHA_MODE_GLOBAL = 0,
    XMEDIA_MCF_FUSION_ALPHA_MODE_ADAPTIVE,
    XMEDIA_MCF_FUSION_ALPHA_MODE_MAX,
} xmedia_mcf_fusion_alpha_mode;

typedef struct {
    xmedia_bool color_correct_en;
    xmedia_u8 cc_thd_y;
    xmedia_u16 cc_uv_gain_lut[XMEDIA_MCF_CC_UV_GAIN_LUT_NUM];
} xmedia_mcf_color_correct_param_manual;

typedef struct {
    xmedia_bool color_correct_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 cc_thd_y[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u16 cc_uv_gain_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_CC_UV_GAIN_LUT_NUM];
} xmedia_mcf_color_correct_param_auto;

typedef struct {
    xmedia_bool color_hf_en;
    xmedia_u8 color_hf_gain;
} xmedia_mcf_color_hf_param_manual;

typedef struct {
    xmedia_bool color_hf_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 color_hf_gain[XMEDIA_ISP_ISO_MAX_COUNT];
} xmedia_mcf_color_hf_param_auto;

typedef struct {
    xmedia_u8 mono_flt_radius;
    xmedia_u8 mono_flt_sgms;
    xmedia_u8 mono_flt_sft;
    xmedia_u8 mono_flt_bias_lut[XMEDIA_MCF_BIAS_LUT_NUM];
    xmedia_u8 color_flt_radius;
    xmedia_u8 color_flt_sgms;
    xmedia_u8 color_flt_sgmr;
    xmedia_u8 color_flt_sft;

    xmedia_bool fusion_mono_det_adap_en;
    xmedia_u8 fusion_mono_det_lut[XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_u8 fusion_det_gain;

    xmedia_mcf_fusion_alpha_mode fusion_alpha_mode;
    xmedia_u8 fusion_global_alpha;
    xmedia_u8 fusion_ratio_scale;
    xmedia_bool fusion_mono_ratio_en;
    xmedia_u8 fusion_mono_ratio_lut[XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_bool fusion_mono_flat_en;
    xmedia_u8 fusion_mono_flat_lut[XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_bool fusion_color_ratio_en;
    xmedia_u8 fusion_color_ratio_lut[XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_u8 fusion_alpha_lut[XMEDIA_MCF_WEIGHT_LUT_NUM];
} xmedia_mcf_each_freq_manual;

typedef struct {
    xmedia_u8 mono_flt_radius[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 mono_flt_sgms[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 mono_flt_sft[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 mono_flt_bias_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_BIAS_LUT_NUM];
    xmedia_u8 color_flt_radius[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 color_flt_sgms[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 color_flt_sgmr[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 color_flt_sft[XMEDIA_ISP_ISO_MAX_COUNT];

    xmedia_bool fusion_mono_det_adap_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_mono_det_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_u8 fusion_det_gain[XMEDIA_ISP_ISO_MAX_COUNT];

    xmedia_mcf_fusion_alpha_mode fusion_alpha_mode[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_global_alpha[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_ratio_scale[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_bool fusion_mono_ratio_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_mono_ratio_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_bool fusion_mono_flat_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_mono_flat_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_bool fusion_color_ratio_en[XMEDIA_ISP_ISO_MAX_COUNT];
    xmedia_u8 fusion_color_ratio_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_WEIGHT_LUT_NUM];
    xmedia_u8 fusion_alpha_lut[XMEDIA_ISP_ISO_MAX_COUNT][XMEDIA_MCF_WEIGHT_LUT_NUM];
} xmedia_mcf_each_freq_auto;

typedef struct {
    xmedia_mcf_color_correct_param_manual color_correct_param;
    xmedia_mcf_color_hf_param_manual color_hf_param;
    xmedia_mcf_each_freq_manual freq_hf;
    xmedia_mcf_each_freq_manual freq_mf;
    xmedia_mcf_each_freq_manual freq_lf;
} xmedia_mcf_manual_cfg;

typedef struct {
    xmedia_u32 iso_num;
    xmedia_u32 iso_level[XMEDIA_ISP_ISO_MAX_COUNT];

    xmedia_mcf_color_correct_param_auto color_correct_param;
    xmedia_mcf_color_hf_param_auto color_hf_param;
    xmedia_mcf_each_freq_auto freq_hf;
    xmedia_mcf_each_freq_auto freq_mf;
    xmedia_mcf_each_freq_auto freq_lf;
} xmedia_mcf_auto_cfg;

typedef struct {
    xmedia_video_operation_mode op_type;
    xmedia_mcf_manual_cfg manual_attr;
    xmedia_mcf_auto_cfg *auto_attr;
} xmedia_mcf_alg_attr;

typedef enum {
    XMEDIA_MCF_CALIBRATION_MODE_AFFINE = 0,     // 仿射模式
    XMEDIA_MCF_CALIBRATION_MODE_PROJECTIVE,     // 投影模式
    XMEDIA_MCF_CALIBRATION_MODE_MAX
} xmedia_mcf_calibration_mode;

typedef struct {
    xmedia_u32 reference_feature_num;           // 参考图像的特征点数量
    xmedia_u32 correction_feature_num;          // 待矫正图像的特征点数量
    xmedia_u32 match_feature_num;               // 匹配的特征点数量
} xmedia_mcf_feature_info;

typedef struct {
    xmedia_video_frame_info reference_pic;      // 参考图像
    xmedia_video_frame_info correction_pic;     // 待矫正图像
} xmedia_mcf_calibration_frame_info;

typedef struct {
    xmedia_mcf_calibration_mode mode;           // 标定模式
    xmedia_video_ldc_attr reference_ldc_attr;   // 参考图像LDC属性
    xmedia_video_rect reference_rect;           // 参考图像有效区域
    xmedia_video_ldc_attr correction_ldc_attr;  // 待矫正图像LDC属性
    xmedia_video_rect correction_rect;          // 待矫正图像有效区域
} xmedia_mcf_calibration_config;

typedef struct {
    xmedia_mcf_feature_info feature_info;                    // 特征点信息
    xmedia_s64 pmf_coef[XMEDIA_VIDEO_PMF_COEF_NUM];          // 矫正矩阵
    xmedia_video_rect effective_rect;                        // 图像有效区域
} xmedia_mcf_calibration_result;

/*
 *  函数功能：MCF模块初始化
 *  函数参数：无
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动
 *  注意：
 *      1、必须先调用此接口才能调用MCF其他API接口
 */
xmedia_s32 xmedia_mcf_init(xmedia_void);

/*
 *  函数功能：MCF模块去初始化
 *  函数参数：无
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动
 *  注意：
 *      1、此接口为阻塞接口
 */
xmedia_s32 xmedia_mcf_exit(xmedia_void);

/*
 *  函数功能：创建MCF pipe
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      pipe_config   - 输入参数，pipe的配置信息
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动
 *      XMEDIA_ERRCODE_EXIST             - pipe已存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *  注意：
 *     1、不支持重复创建
 */
xmedia_s32 xmedia_mcf_create_pipe(xmedia_s32 pipe, const xmedia_mcf_pipe_config *pipe_config);

/*
 *  函数功能：销毁MCF pipe
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_NOT_PERM          - 操作不允许
 *  注意：
 *     1、pipe必须已创建
 *     2、必须先停用pipe
 */
xmedia_s32 xmedia_mcf_destroy_pipe(xmedia_s32 pipe);

/*
 *  函数功能：启用MCF pipe
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *  注意：
 *     1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_start_pipe(xmedia_s32 pipe);

/*
 *  函数功能：停用MCF pipe
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *  注意：
 *     1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_stop_pipe(xmedia_s32 pipe);

/*
 *  函数功能：复位MCF pipe
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_reset_pipe(xmedia_s32 pipe);

/*
 *  函数功能：设置MCF pipe工作模式
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      work_mode     - 输入参数，pipe的工作模式
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *  注意：
 *     1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_pipe_work_mode(xmedia_s32 pipe, xmedia_mcf_work_mode work_mode);

/*
 *  函数功能：获取MCF pipe工作模式
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      work_mode     - 输出参数，pipe的工作模式
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_pipe_work_mode(xmedia_s32 pipe, xmedia_mcf_work_mode *work_mode);

/*
 *  函数功能：设置MCF pipe帧率控制
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      frm_rate_ctrl - 输入参数，pipe的帧率控制参数
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *  注意：
 *     1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_pipe_frc(xmedia_s32 pipe, const xmedia_video_frame_rate_ctrl *frm_rate_ctrl);

/*
 *  函数功能：获取MCF pipe帧率控制
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      frm_rate_ctrl - 输出参数，pipe的帧率控制参数
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *  注意：
 *     1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_pipe_frc(xmedia_s32 pipe, xmedia_video_frame_rate_ctrl *frm_rate_ctrl);

/*
 *  函数功能：设置MCF融合算法参数
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      alg_attr      - 输入参数，融合算法参数
 *  返回值：
 *      XMEDIA_SUCCESS                 - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY       - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST       - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR        - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM   - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_pipe_alg_attr(xmedia_s32 pipe, const xmedia_mcf_alg_attr *alg_attr);

/*
 *  函数功能：获取MCF融合算法参数
 *  函数参数：
 *      pipe          - 输入参数，pipe号
 *      alg_attr      - 输出参数，融合算法参数
 *  返回值：
 *      XMEDIA_SUCCESS                 - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY       - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST       - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR        - 空指针
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_pipe_alg_attr(xmedia_s32 pipe, xmedia_mcf_alg_attr *alg_attr);

/*
 *  函数功能：设置MCF去噪参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      stnr_attr       - 输入参数，去噪参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_ichn_stnr_attr(xmedia_s32 pipe, xmedia_s32 ichn, const xmedia_isp_stnr_attr *stnr_attr);

/*
 *  函数功能：获取MCF去噪参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      stnr_attr       - 输出参数，去噪参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_ichn_stnr_attr(xmedia_s32 pipe, xmedia_s32 ichn, xmedia_isp_stnr_attr *stnr_attr);

/*
 *  函数功能：设置MCF去伪彩参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      afc_attr        - 输入参数，去伪彩参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_ichn_anti_false_color_attr(xmedia_s32 pipe, xmedia_s32 ichn,
    const xmedia_isp_anti_false_color_attr *afc_attr);

/*
 *  函数功能：获取MCF去伪彩参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      afc_attr        - 输出参数，去伪彩参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_ichn_anti_false_color_attr(xmedia_s32 pipe, xmedia_s32 ichn,
    xmedia_isp_anti_false_color_attr *afc_attr);

/*
 *  函数功能：设置MCF锐化参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      sharpen_attr    - 输入参数，锐化参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_ichn_sharpen_attr(xmedia_s32 pipe, xmedia_s32 ichn,
    const xmedia_isp_sharpen_attr *sharpen_attr);

/*
 *  函数功能：获取MCF锐化参数
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      sharpen_attr    - 输出参数，锐化参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_ichn_sharpen_attr(xmedia_s32 pipe, xmedia_s32 ichn, xmedia_isp_sharpen_attr *sharpen_attr);

/*
 *  函数功能：发送图像到MCF输入通道
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *      video_frame     - 输入参数，帧信息
 *      milli_sec       - 超时参数
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *      XMEDIA_ERRCODE_BUF_FULL          - buffer队列已满
 *      -ERESTARTSYS                     - 被其他信号中断
 *  注意：
 *      1、pipe必须已创建且启动
 *      2、送入的帧数据宽、高、像素格式必须与pipe属性保持一致。
 */
xmedia_s32 xmedia_mcf_send_ichn_frame(xmedia_s32 pipe, xmedia_s32 ichn,
    const xmedia_video_frame_info *video_frame, xmedia_s32 milli_sec);

/*
 *  函数功能：使能MCF输入通道备份图像
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_enable_ichn_backup_frame(xmedia_s32 pipe, xmedia_s32 ichn);

/*
 *  函数功能：关闭MCF输入通道备份图像
 *  函数参数：
 *      pipe            - 输入参数，pipe号
 *      ichn            - 输入参数，输入通道号
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST        - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID  - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID   - 非法通道号
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_disable_ichn_backup_frame(xmedia_s32 pipe, xmedia_s32 ichn);

/*
 *  函数功能：设置MCF输出通道队列深度
 *  函数参数：
 *      pipe        - 输入参数，pipe号
 *      ochn        - 输入参数，输出通道号
 *      depth       - 输入参数，通道队列深度
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID    - 非法通道号
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_set_ochn_depth(xmedia_s32 pipe, xmedia_s32 ochn, xmedia_u32 depth);

/*
 *  函数功能：获取MCF输出通道队列深度
 *  函数参数：
 *      pipe        - 输入参数，pipe号
 *      ochn        - 输入参数，输出通道号
 *      depth       - 输出参数，通道队列深度
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID    - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_get_ochn_depth(xmedia_s32 pipe, xmedia_s32 ochn, xmedia_u32 *depth);

/*
 *  函数功能：开启MCF输出通道
 *  函数参数：
 *      pipe                - 输入参数，pipe号
 *      ochn                - 输入参数，输出通道号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID    - 非法通道号
 *      XMEDIA_ERRCODE_NO_MEM            - 分配内存失败
 *      XMEDIA_ERRCODE_NOT_PERM          - 操作不允许
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_enable_ochn(xmedia_s32 pipe, xmedia_s32 ochn);

/*
 *  函数功能：关闭MCF输出通道
 *  函数参数：
 *      pipe                - 输入参数，pipe号
 *      ochn                - 输入参数，输出通道号
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID    - 非法通道号
 *  注意：
 *      1、pipe必须已创建
 */
xmedia_s32 xmedia_mcf_disable_ochn(xmedia_s32 pipe, xmedia_s32 ochn);

/*
 *  函数功能：从MCF输出通道获取图像
 *  函数参数：
 *      pipe       - 输入参数，pipe号
 *      ochn       - 输入参数，输出通道号
 *      frame_info - 输出参数，帧信息
 *      milli_sec  - 输入参数，超时参数
 *  返回值：
 *      XMEDIA_SUCCESS                   - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY         - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST         - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID   - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID    - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR          - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM     - 非法参数
 *      XMEDIA_ERRCODE_BUF_EMPTY         - buffer队列为空
 *      -ERESTARTSYS                     - 被其他信号中断
 *  注意：
 *      1、pipe必须已创建
 *      2、此接口需在通道已开启，且通道队列深度不为 0时，才能获取到图像
 *      3、支持多次获取后再释放，但建议获取和释放接口配对使用
 */
xmedia_s32 xmedia_mcf_acquire_ochn_frame(xmedia_s32 pipe, xmedia_s32 ochn,
    xmedia_video_frame_info *frame_info, xmedia_s32 milli_sec);

/*
 *  函数功能：释放从MCF输出通道获取的图像
 *  函数参数：
 *      pipe       - 输入参数，pipe号
 *      ochn       - 输入参数，输出通道号
 *      frame_info - 输入参数，帧信息
 *  返回值：
 *      XMEDIA_SUCCESS                    - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY          - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NOT_EXIST          - pipe不存在
 *      XMEDIA_ERRCODE_INVALID_PIPE_ID    - 非法pipe号
 *      XMEDIA_ERRCODE_INVALID_CHN_ID     - 非法通道号
 *      XMEDIA_ERRCODE_NULL_PTR           - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM      - 非法参数
 *  注意：
 *      1、本接口调用次数需与xmedia_mcf_acquire_chn_frame匹配
 *      2、用户必须保证frame_info与获取时一致
 */
xmedia_s32 xmedia_mcf_release_ochn_frame(xmedia_s32 pipe, xmedia_s32 ochn, const xmedia_video_frame_info *frame_info);

/*
 *  函数功能：监测输出通道队列是否有图像
 *  函数参数：
 *      watch_ochn       - 输入参数，被监测的通道
 *      watch_ochn_num   - 输入参数，被监测的通道数量
 *      valid_ochn       - 输出参数，有图像的通道
 *      valid_ochn_num   - 输出参数，有图像的通道数量
 *      milli_sec        - 输入参数，超时参数
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NOT_READY        - 未加载MCF驱动/MCF未初始化
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 */
xmedia_s32 xmedia_mcf_select_ochn_frame(const xmedia_chn_info *watch_ochn, xmedia_u32 watch_ochn_num,
    xmedia_chn_info *valid_ochn, xmedia_u32 *valid_ochn_num, xmedia_s32 milli_sec);

/*
 *  函数功能：视场角矫正标定
 *  函数参数：
 *      frame_info       - 输入参数，图像信息
 *      config           - 输入参数，标定配置参数
 *      result           - 输出参数，标定结果
 *  返回值：
 *      XMEDIA_SUCCESS                  - 函数执行成功
 *      XMEDIA_ERRCODE_NULL_PTR         - 空指针
 *      XMEDIA_ERRCODE_INVALID_PARAM    - 非法参数
 */
xmedia_s32 xmedia_mcf_calibration(const xmedia_mcf_calibration_frame_info *frame_info,
    const xmedia_mcf_calibration_config *config, xmedia_mcf_calibration_result *result);

#ifdef __cplusplus
}
#endif

#endif
