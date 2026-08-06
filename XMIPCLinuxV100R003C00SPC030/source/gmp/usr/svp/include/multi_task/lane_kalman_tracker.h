#ifndef LANE_KALMAN_TRACKER_H
#define LANE_KALMAN_TRACKER_H

#include <stdint.h>

#include "xmedia_svp.h"

static const xmedia_s32 ROW_ANCHORS[XMEDIA_SVP_LANE_MAX_ROW_POINT] = { 115, 118, 120, 123, 125, 128, 130, 133, 136, 139,
                                                                        141, 144, 147, 150, 153, 156, 160, 163, 166, 170,
                                                                        173, 177, 181, 184, 188, 192, 197, 201, 205, 209,
                                                                        214, 218, 223, 228, 233, 238, 243, 248, 253, 258,
                                                                        263, 269, 274, 280, 285, 291, 297, 302, 308, 314,
                                                                        320, 326, 333, 339, 345, 350, 355, 359 };

/* ========== Kalman1D ========== */
typedef struct {
    int      initialized;       /* 是否已初始化 */
    float    x[2];              /* 状态向量 [x, vx] */
    float    P[2][2];           /* 协方差矩阵 */
    float    F[2][2];           /* 状态转移矩阵 */
    float    H[2];              /* 观测矩阵 [1, 0] */
    float    Q_base[2][2];      /* 基础过程噪声 */
    float    Q[2][2];           /* 当前过程噪声 */
    float    R_base;            /* 基础观测噪声 */
} Kalman1D;

/* ========== Track 状态 ========== */
typedef struct {
    int miss;                   /* 连续丢失帧数 */
} TrackState;

/* ========== LaneTracker 配置 ========== */
typedef struct {
    int    lane_num;            /* 车道线数量, 默认 4 */
    int    point_num;           /* 每条车道线row数, 默认 58 */

    float  init_score_thresh;   /* 初始化score阈值, 默认 0.80 */
    float  score_thresh;        /* 正常更新score阈值, 默认 0.60 */

    float  gate_base;           /* Gate基础值, 默认 8.0 */
    float  gate_scale;          /* Gate缩放, 默认 0.08 */

    int    max_miss;            /* 连续丢失多少帧删除, 默认 5 */
} LaneTrackerConfig;

/* ========== LaneTracker ========== */
typedef struct {
    LaneTrackerConfig config;
    Kalman1D   filters[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_ROW_POINT];
    TrackState track_state[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_ROW_POINT];
} LaneTracker;

/* ========== API ========== */

/**
 * 获取默认配置
 */
LaneTrackerConfig lane_tracker_default_config(void);

/**
 * 初始化 LaneTracker
 * @param tracker   跟踪器指针
 * @param config    配置（传 NULL 使用默认配置）
 */
void lane_tracker_init(LaneTracker *tracker, const LaneTrackerConfig *config);

/**
 * 重置所有跟踪状态
 */
void lane_tracker_reset(LaneTracker *tracker);

/**
 * 更新跟踪器（核心接口）
 *
 * @param tracker       跟踪器指针
 * @param lane_result   输入/输出车道线结果（直接原地修改 row_result）
 *
 * 说明：
 *   - 读取 row_result 中每条车道线的点（lane_point_num 指明有效点数）
 *   - 以 y 坐标（row）为索引进行 Kalman 跟踪
 *   - 跟踪结果直接写回 row_result，并更新 lane_fitted_point_num
 */
void lane_tracker_update(LaneTracker *tracker, xmedia_svp_adas_result *lane_result);

#endif /* LANE_KALMAN_TRACKER_H */