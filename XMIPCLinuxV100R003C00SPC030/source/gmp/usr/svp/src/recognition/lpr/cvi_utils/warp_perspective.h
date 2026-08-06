#ifndef WARP_PERSPECTIVE_H
#define WARP_PERSPECTIVE_H

#include "../../alg/warp_affine/Eigen/Geometry"
#include "../../alg/warp_affine/Eigen/Dense"


// 函数用于计算透视变换矩阵
Eigen::MatrixXf calculatePerspectiveTransform(const Eigen::Vector2f src[4], const Eigen::Vector2f dst[4]);

void WarpPerspectiveYUV420(const uint8_t* src, uint8_t* dst, Eigen::MatrixXf &transformation, int srcWidth, int srcHeigh, int srcStep, 
                           int dstWidth, int dstHeigh, int dstStep);



#endif
