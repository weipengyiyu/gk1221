#include "bev_transform.h"
#include <math.h>
#include <string.h>

/* ================================================================
 * 内部工具函数
 * ================================================================ */

/**
 * 3x3 矩阵求逆（行优先存储）
 * @param src  输入 3x3 矩阵（9 个元素）
 * @param dst  输出逆矩阵（9 个元素）
 * @return     1 成功, 0 矩阵奇异
 */
static xmedia_s32 mat3x3_inverse(const xmedia_float src[9], xmedia_float dst[9])
{
    xmedia_float a = src[0], b = src[1], c = src[2];
    xmedia_float d = src[3], e = src[4], f = src[5];
    xmedia_float g = src[6], h = src[7], k = src[8];

    /* 余子式 */
    xmedia_float A =  e * k - f * h;
    xmedia_float B = -(b * k - c * h);
    xmedia_float C =  b * f - c * e;
    xmedia_float D = -(d * k - f * g);
    xmedia_float E =  a * k - c * g;
    xmedia_float F = -(a * f - c * d);
    xmedia_float G =  d * h - e * g;
    xmedia_float H_ = -(a * h - b * g);
    xmedia_float I =  a * e - b * d;

    xmedia_float det = a * A + b * D + c * G;

    if (fabsf((float)det) < 1e-15f) {
        return 0; /* 奇异矩阵 */
    }

    xmedia_float inv_det = (xmedia_float)1.0 / det;

    dst[0] = A * inv_det;
    dst[1] = B * inv_det;
    dst[2] = C * inv_det;
    dst[3] = D * inv_det;
    dst[4] = E * inv_det;
    dst[5] = F * inv_det;
    dst[6] = G * inv_det;
    dst[7] = H_ * inv_det;
    dst[8] = I * inv_det;

    return 1;
}

/**
 * 对单个点做透视变换
 *
 *   | x' |   | h0 h1 h2 |   | x |
 *   | y' | = | h3 h4 h5 | * | y |
 *   | w' |   | h6 h7 h8 |   | 1 |
 *
 *   out_x = x' / w',  out_y = y' / w'
 */
static void transform_point(const xmedia_float H[9],
                            xmedia_float  x,
                            xmedia_float  y,
                            xmedia_float *out_x,
                            xmedia_float *out_y)
{
    xmedia_float w  = H[6] * x + H[7] * y + H[8];
    xmedia_float px = H[0] * x + H[1] * y + H[2];
    xmedia_float py = H[3] * x + H[4] * y + H[5];

    if (fabsf((float)w) < 1e-15f) {
        *out_x = (xmedia_float)0.0;
        *out_y = (xmedia_float)0.0;
        return;
    }

    *out_x = px / w;
    *out_y = py / w;
}

/**
 * 核心：用给定 3x3 矩阵对 adas_result->row_result 做透视变换
 * 仅修改 x, y，score 保持不变
 */
static void do_transform(xmedia_svp_adas_result *adas_result, const xmedia_float H[9])
{
    xmedia_s32 i, j;

    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        xmedia_s32 n = adas_result->lane_point_num[i];

        if (n <= 0) {
            continue;
        }

        /* 安全截断，防止越界 */
        if (n > XMEDIA_SVP_LANE_MAX_ROW_POINT) {
            n = XMEDIA_SVP_LANE_MAX_ROW_POINT;
        }

        for (j = 0; j < n; j++) {
            xmedia_svp_keypoint *pt = &adas_result->row_result[i][j];
            xmedia_float ox, oy;

            transform_point(H, pt->x, pt->y, &ox, &oy);

            pt->x = ox;
            pt->y = oy;
            /* score 不变 */
        }
    }

    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        xmedia_s32 n = adas_result->lane_fitted_point_num[i];

        if (n <= 0) {
            continue;
        }

        /* 安全截断，防止越界 */
        if (n > XMEDIA_SVP_LANE_MAX_FITTED_POINT) {
            n = XMEDIA_SVP_LANE_MAX_FITTED_POINT;
        }

        for (j = 0; j < n; j++) {
            xmedia_svp_keypoint *pt = &adas_result->row_fitted_result[i][j];
            xmedia_float ox, oy;

            transform_point(H, pt->x, pt->y, &ox, &oy);

            pt->x = ox;
            pt->y = oy;
            /* score 不变 */
        }
    }
}

/* ================================================================
 * 公开接口
 * ================================================================ */

xmedia_s32 perspective_transform(xmedia_svp_adas_result *adas_result,
                                 const xmedia_float H[9])
{
    if (!adas_result || !H) {
        return -1;
    }
    do_transform(adas_result, H);
    return 0;
}

xmedia_s32 image_to_bev(xmedia_svp_adas_result *adas_result)
{
    if (!adas_result) {
        return -1;
    }
    do_transform(adas_result, HDATA);
    return 0;
}

xmedia_s32 bev_to_image(xmedia_svp_adas_result *adas_result)
{
    xmedia_float H_inv[9];

    if (!adas_result) {
        return -1;
    }

    if (!mat3x3_inverse(HDATA, H_inv)) {
        return -1; /* 矩阵奇异 */
    }

    do_transform(adas_result, H_inv);
    return 0;
}

/* ================================================================
 * 单点变换接口
 * ================================================================ */

void perspective_transform_point(const xmedia_float H[9],
                                 xmedia_float in_x,
                                 xmedia_float in_y,
                                 xmedia_float *out_x,
                                 xmedia_float *out_y)
{
    xmedia_float ox, oy;
    transform_point(H, in_x, in_y, &ox, &oy);

    if (out_x) *out_x = ox;
    if (out_y) *out_y = oy;
}

void image_to_bev_point(xmedia_float in_x,
                        xmedia_float in_y,
                        xmedia_float *out_x,
                        xmedia_float *out_y)
{
    perspective_transform_point(HDATA, in_x, in_y, out_x, out_y);
}