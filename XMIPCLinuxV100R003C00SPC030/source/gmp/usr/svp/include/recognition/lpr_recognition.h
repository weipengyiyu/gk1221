#ifndef __SVP_LPR_RECOGNITION__
#define __SVP_LPR_RECOGNITION__

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "xmedia_svp_std.h"
#include "xmedia_svp_quantize.h"
#include "svp_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define XMEDIA_SVP_LPR_ROAD_MODEL_NUM 3
#define XMEDIA_SVP_LPR_GATE_MODEL_NUM 4

/// @brief 初始化车牌算法，注意：在调用该接口前请先完成sys vb相关模块的初始化。
/// @param alg_handle 传入定义的算法句柄指针，初始化成功后该句柄被填充申请到的算法句柄
/// @param mode_path  模型文件
/// @return 成功返回XMEDIA_SUCCESS, 失败返回XMEDIA_FAILURE
xmedia_s32 lpr_module_init(void** alg_handle, const xmedia_svp_lpr_model *model);

/// @brief 反初始化算法
/// @param alg_handle 算法句柄
/// @return 成功返回XMEDIA_SUCCESS, 失败返回XMEDIA_FAILURE
xmedia_s32 lpr_module_uninit(void* alg_handle);

/// @brief 更新算法参数
/// @param alg_handle 算法句柄
/// @param lpr_config 算法参数
/// @return 成功返回XMEDIA_SUCCESS, 失败返回XMEDIA_FAILURE
xmedia_s32 lpr_module_set_attr(void* alg_handle, const xmedia_svp_lpr_attr *lpr_config);

/// @brief 调用车牌算法进行识别
/// @param alg_handle 初始化得到的句柄
/// @param frame_img 视频图像,由VPSS得到的视频帧图像
/// @param lpr_result 车牌输出结果，注意：传入的数组成员下标应等于初始化算法时指定的max_num，在传入前请对结构体做初始化操作。
/// @return 成功返回XMEDIA_SUCCESS, 失败返回XMEDIA_FAILURE
xmedia_s32 svp_lpr_process(void* alg_handle, void *frame_img, xmedia_svp_lpr_result_info *result);

/// @brief 获取算法参数
/// @param alg_handle 算法句柄
/// @param lpr_config 算法参数
/// @return 成功返回XMEDIA_SUCCESS, 失败返回XMEDIA_FAILURE
xmedia_s32 lpr_module_get_attr(void* alg_handle, xmedia_svp_lpr_attr *lpr_config);

#ifdef __cplusplus
}
#endif

#endif
