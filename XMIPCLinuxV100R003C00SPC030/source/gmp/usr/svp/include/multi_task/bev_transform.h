#ifndef BEV_TRANSFORM_H
#define BEV_TRANSFORM_H

#include "xmedia_svp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 固定透视变换矩阵 H (3x3, row-major) */
static const xmedia_float HDATA[9] = {
    -1.3942693182f, -1.0250107773f, 607.7931917889f,
    -0.1749368380f, -4.7232946270f, 719.5152148398f,
    -0.0002915614f, -0.0073173053f,  1.0000000000f
};

/**
 * 正向转换：原图坐标 -> BEV 坐标
 * 使用 adas_result->row_result 和 lane_point_num
 * 原地修改 row_result 中的 x, y（score 不变）
 *
 * @param adas_result  ADAS 检测结果指针
 * @return 0 成功, -1 参数错误
 */
xmedia_s32 image_to_bev(xmedia_svp_adas_result *adas_result);

/**
 * 反向转换：BEV 坐标 -> 原图坐标
 * 使用 adas_result->row_result 和 lane_point_num
 * 原地修改 row_result 中的 x, y（score 不变）
 *
 * @param adas_result  ADAS 检测结果指针
 * @return 0 成功, -1 参数错误或矩阵奇异
 */
xmedia_s32 bev_to_image(xmedia_svp_adas_result *adas_result);

/**
 * 通用接口：使用自定义 3x3 矩阵 H 进行透视变换
 *
 * @param adas_result  ADAS 检测结果指针
 * @param H            行优先 3x3 矩阵（9 个元素）
 * @return 0 成功, -1 参数错误
 */
xmedia_s32 perspective_transform(xmedia_svp_adas_result *adas_result,
                                 const xmedia_float H[9]);

/**
 * 单点透视变换（通用矩阵）
 * @param H       行优先 3x3 矩阵
 * @param in_x    输入 x
 * @param in_y    输入 y
 * @param out_x   输出 x（可为 NULL）
 * @param out_y   输出 y（可为 NULL）
 */
void perspective_transform_point(const xmedia_float H[9],
                                 xmedia_float in_x,
                                 xmedia_float in_y,
                                 xmedia_float *out_x,
                                 xmedia_float *out_y);

/**
 * 单点正向 BEV 变换（使用内置 HDATA 矩阵）
 * @param in_x    输入 x
 * @param in_y    输入 y
 * @param out_x   输出 x（可为 NULL）
 * @param out_y   输出 y（可为 NULL）
 */
void image_to_bev_point(xmedia_float in_x,
                        xmedia_float in_y,
                        xmedia_float *out_x,
                        xmedia_float *out_y);

#ifdef __cplusplus
}
#endif

#endif /* BEV_TRANSFORM_H */