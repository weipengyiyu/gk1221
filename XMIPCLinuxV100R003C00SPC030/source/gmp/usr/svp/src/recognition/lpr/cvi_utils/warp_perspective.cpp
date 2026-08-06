#include "warp_perspective.h"
#include <vector>
#include <utility>

Eigen::MatrixXf calculatePerspectiveTransform(const Eigen::Vector2f src[4], const Eigen::Vector2f dst[4]) {
    // 构建增广矩阵
    const int N_inv = 8;
    Eigen::MatrixXf augmentedMatrix(N_inv, N_inv);
    augmentedMatrix <<
        src[0](0), src[0](1), 1, 0, 0, 0, -src[0](0) * dst[0](0), -src[0](1) * dst[0](0),
        src[1](0), src[1](1), 1, 0, 0, 0, -src[1](0) * dst[1](0), -src[1](1) * dst[1](0),
        src[2](0), src[2](1), 1, 0, 0, 0, -src[2](0) * dst[2](0), -src[2](1) * dst[2](0),
        src[3](0), src[3](1), 1, 0, 0, 0, -src[3](0) * dst[3](0), -src[3](1) * dst[3](0),
        0, 0, 0, src[0](0), src[0](1), 1, -src[0](0) * dst[0](1), -src[0](1) * dst[0](1),
        0, 0, 0, src[1](0), src[1](1), 1, -src[1](0) * dst[1](1), -src[1](1) * dst[1](1),
        0, 0, 0, src[2](0), src[2](1), 1, -src[2](0) * dst[2](1), -src[2](1) * dst[2](1),
        0, 0, 0, src[3](0), src[3](1), 1, -src[3](0) * dst[3](1), -src[3](1) * dst[3](1);

    Eigen::MatrixXf xx_inv = augmentedMatrix.inverse();
    Eigen::MatrixXf input(N_inv, 1);
    input << dst[0](0), dst[1](0), dst[2](0), dst[3](0), dst[0](1), dst[1](1), dst[2](1), dst[3](1);
    Eigen::MatrixXf output = xx_inv * input;
    output.conservativeResize(output.rows() + 1, output.cols());
    output(8, 0) = 1;
    return output;
}

int getYValueWithBilinearInterpolation(const uint8_t* srcY_plane, int srcWidth, int srcHeight, int srcStep,
                                        float org_x, float org_y) 
{
    // 坐标和权重计算
    int low_x = static_cast<int>(std::floor(org_x));
    int high_x = std::min(low_x + 1, srcWidth - 1);
    int low_y = static_cast<int>(std::floor(org_y));
    int high_y = std::min(low_y + 1, srcHeight - 1);
    float dx = org_x - low_x;
    float dy = org_y - low_y;
    float w11 = (1 - dx) * (1 - dy);
    float w12 = dx * (1 - dy);
    float w21 = (1 - dx) * dy;
    float w22 = dx * dy;

    // 双线性插值
    int pixel11 = srcY_plane[low_y * srcStep + low_x];
    int pixel12 = srcY_plane[low_y * srcStep + high_x];
    int pixel21 = srcY_plane[high_y * srcStep + low_x];
    int pixel22 = srcY_plane[high_y * srcStep + high_x];
    int out = static_cast<int>(pixel11 * w11 + pixel12 * w12 + pixel21 * w21 + pixel22 * w22);
    
    // 确保值在0-255范围内
    out = std::max(0, std::min(out, 255));
    return out;
}

void getUVValueWithBilinearInterpolation(const uint8_t* srcUV_plane, int uvWidth, int uvHeight, int uvStep,
                                          float uv_org_x, float uv_org_y, int& uValue, int& vValue) 
{
    // 计算UV分量插值
    int uvLow_x = static_cast<int>(std::floor(uv_org_x));
    int uvHigh_x = std::min(uvLow_x + 1, uvWidth - 1);
    int uvLow_y = static_cast<int>(std::floor(uv_org_y));
    int uvHigh_y = std::min(uvLow_y + 1, uvHeight - 1);
    float uv_dx = uv_org_x - uvLow_x;
    float uv_dy = uv_org_y - uvLow_y;
    
    // 获取UV分量
    int v11 = srcUV_plane[(uvLow_y * uvStep) + (uvLow_x * 2)];
    int v12 = srcUV_plane[(uvLow_y * uvStep) + (uvHigh_x * 2)];
    int v21 = srcUV_plane[(uvHigh_y * uvStep) + (uvLow_x * 2)];
    int v22 = srcUV_plane[(uvHigh_y * uvStep) + (uvHigh_x * 2)];
    vValue = static_cast<int>(v11 * (1 - uv_dx) * (1 - uv_dy) +
                                      v21 * uv_dx * (1 - uv_dy) +
                                      v12 * (1 - uv_dx) * uv_dy +
                                      v22 * uv_dx * uv_dy);
    int u11 = srcUV_plane[(uvLow_y * uvStep) + (uvLow_x * 2) + 1];
    int u12 = srcUV_plane[(uvLow_y * uvStep) + (uvHigh_x * 2) + 1];
    int u21 = srcUV_plane[(uvHigh_y * uvStep) + (uvLow_x * 2) + 1];
    int u22 = srcUV_plane[(uvHigh_y * uvStep) + (uvHigh_x * 2) + 1];
    uValue = static_cast<int>(u11 * (1 - uv_dx) * (1 - uv_dy) +
                                      u21 * uv_dx * (1 - uv_dy) +
                                      u12 * (1 - uv_dx) * uv_dy +
                                      u22 * uv_dx * uv_dy);
    vValue = std::max(0, std::min(vValue, 255));
    vValue = std::max(0, std::min(vValue, 255));
    return;
}

void WarpPerspectiveYUV420(const uint8_t* src, uint8_t* dst, Eigen::MatrixXf &transformation, int srcWidth, int srcHeigh, int srcStep, 
                           int dstWidth, int dstHeigh, int dstStep)
{
    Eigen::MatrixXf warp_trans(3, 3);
    warp_trans << transformation(0, 0), transformation(1, 0),
                  transformation(2, 0), transformation(3, 0), transformation(4, 0),
                  transformation(5, 0), transformation(6, 0), transformation(7, 0),
                  transformation(8, 0);
    // 逆变换矩阵
    Eigen::MatrixXf inv_trans = warp_trans.inverse();

    // 获取每个平面的尺寸
    const uint8_t* srcY_plane = src;
    const uint8_t* srcUV_plane = srcY_plane + srcStep * srcHeigh;
    uint8_t* dstY_plane = dst;
    uint8_t* dstUV_plane = dstY_plane + dstStep * dstHeigh;

    //计算Y分量的值
    for (int i = 0; i < dstHeigh; i++) {
        for (int j = 0; j < dstWidth; j++) {
            // dst中该点对应的src中点src_org_x，src_org_y
            float src_org_x =
                (inv_trans(0, 0) * j + inv_trans(0, 1) * i + inv_trans(0, 2)) /
                (inv_trans(2, 0) * j + inv_trans(2, 1) * i + inv_trans(2, 2));
            float src_org_y =
                (inv_trans(1, 0) * j + inv_trans(1, 1) * i + inv_trans(1, 2)) /
                (inv_trans(2, 0) * j + inv_trans(2, 1) * i + inv_trans(2, 2));
            src_org_x = std::max(0.0f, std::min(src_org_x, static_cast<float>(srcWidth - 1)));
            src_org_y = std::max(0.0f, std::min(src_org_y, static_cast<float>(srcHeigh - 1)));
            dstY_plane[i * dstStep + j] = getYValueWithBilinearInterpolation(srcY_plane, srcWidth, srcHeigh, srcStep, src_org_x, src_org_y);
        }
    }

    // 计算UV平面的目标高度（因为UV平面是Y平面的一半大小）
    int desUV_plane_height = dstHeigh / 2;
    int desUV_plane_width = dstWidth / 2;
    int desUV_step = dstStep;
    int srcUV_plane_height = srcHeigh / 2;
    int srcUV_plane_width = srcWidth / 2;
    // 遍历目标UV平面的每个位置
    for (int i = 0; i < desUV_plane_height; ++i) {
        for (int j = 0; j < desUV_plane_width; ++j) {
            // 计算目标UV坐标对应的源UV坐标
            float src_uv_x = (inv_trans(0, 0) * (j * 2) + inv_trans(0, 1) * (i * 2) + inv_trans(0, 2)) /
                            (inv_trans(2, 0) * (j * 2) + inv_trans(2, 1) * (i * 2) + inv_trans(2, 2));
            float src_uv_y = (inv_trans(1, 0) * (j * 2) + inv_trans(1, 1) * (i * 2) + inv_trans(1, 2)) /
                            (inv_trans(2, 0) * (j * 2) + inv_trans(2, 1) * (i * 2) + inv_trans(2, 2));
            // 确保源UV坐标在有效范围内
            src_uv_x = std::max(0.0f, std::min(src_uv_x / 2, static_cast<float>(srcUV_plane_width - 1)));
            src_uv_y = std::max(0.0f, std::min(src_uv_y / 2, static_cast<float>(srcUV_plane_height - 1)));
            // 获取UV分量值
            int uValue, vValue;
            getUVValueWithBilinearInterpolation(srcUV_plane, srcUV_plane_width, srcUV_plane_height, srcStep, src_uv_x, src_uv_y, uValue, vValue);
            // 将UV分量值存储到目标UV平面中
            dstUV_plane[(i * desUV_step) + j * 2] = static_cast<uint8_t>(vValue);
            dstUV_plane[(i * desUV_step) + j * 2 + 1] = static_cast<uint8_t>(uValue);
        }
    }

    return;
}
