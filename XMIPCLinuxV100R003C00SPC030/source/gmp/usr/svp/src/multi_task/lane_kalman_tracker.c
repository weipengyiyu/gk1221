#include "lane_kalman_tracker.h"
#include <math.h>
#include <string.h>
#include <stdio.h>  

/* ========== 内部工具函数 ========== */

static float clamp_f(float val, float lo, float hi)
{
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

/* ========== Kalman1D 实现 ========== */

static void kalman1d_init(Kalman1D *kf,
                           float process_noise_x,
                           float process_noise_v,
                           float measure_noise)
{
    memset(kf, 0, sizeof(Kalman1D));
    kf->initialized = 0;

    /* 状态向量 */
    kf->x[0] = 0.0f;
    kf->x[1] = 0.0f;

    /* 协方差 P = I */
    kf->P[0][0] = 1.0f; kf->P[0][1] = 0.0f;
    kf->P[1][0] = 0.0f; kf->P[1][1] = 1.0f;

    /* 状态转移矩阵 F = [[1,1],[0,1]] */
    kf->F[0][0] = 1.0f; kf->F[0][1] = 1.0f;
    kf->F[1][0] = 0.0f; kf->F[1][1] = 1.0f;

    /* 观测矩阵 H = [1, 0] */
    kf->H[0] = 1.0f;
    kf->H[1] = 0.0f;

    /* 基础Q */
    kf->Q_base[0][0] = process_noise_x; kf->Q_base[0][1] = 0.0f;
    kf->Q_base[1][0] = 0.0f;            kf->Q_base[1][1] = process_noise_v;

    memcpy(kf->Q, kf->Q_base, sizeof(kf->Q));

    /* 基础R */
    kf->R_base = measure_noise;
}

static void kalman1d_reset(Kalman1D *kf)
{
    kf->initialized = 0;
    kf->x[0] = 0.0f;
    kf->x[1] = 0.0f;

    kf->P[0][0] = 1.0f; kf->P[0][1] = 0.0f;
    kf->P[1][0] = 0.0f; kf->P[1][1] = 1.0f;

    memcpy(kf->Q, kf->Q_base, sizeof(kf->Q));
}

static void kalman1d_init_state(Kalman1D *kf, float x_val)
{
    kf->initialized = 1;
    kf->x[0] = x_val;
    kf->x[1] = 0.0f;

    kf->P[0][0] = 1.0f; kf->P[0][1] = 0.0f;
    kf->P[1][0] = 0.0f; kf->P[1][1] = 1.0f;
}

/**
 * 预测步骤
 * @return 预测的 x 坐标，未初始化返回 NaN
 */
static float kalman1d_predict(Kalman1D *kf)
{
    if (!kf->initialized) {
        return 0.0f / 0.0f; /* NaN */
    }

    /* x = F @ x */
    float new_x0 = kf->F[0][0] * kf->x[0] + kf->F[0][1] * kf->x[1];
    float new_x1 = kf->F[1][0] * kf->x[0] + kf->F[1][1] * kf->x[1];
    kf->x[0] = new_x0;
    kf->x[1] = new_x1;

    /* P = F @ P @ F^T + Q */
    /* 先算 tmp = F @ P */
    float tmp00 = kf->F[0][0] * kf->P[0][0] + kf->F[0][1] * kf->P[1][0];
    float tmp01 = kf->F[0][0] * kf->P[0][1] + kf->F[0][1] * kf->P[1][1];
    float tmp10 = kf->F[1][0] * kf->P[0][0] + kf->F[1][1] * kf->P[1][0];
    float tmp11 = kf->F[1][0] * kf->P[0][1] + kf->F[1][1] * kf->P[1][1];

    /* 再算 tmp @ F^T + Q */
    kf->P[0][0] = tmp00 * kf->F[0][0] + tmp01 * kf->F[0][1] + kf->Q[0][0];
    kf->P[0][1] = tmp00 * kf->F[1][0] + tmp01 * kf->F[1][1] + kf->Q[0][1];
    kf->P[1][0] = tmp10 * kf->F[0][0] + tmp11 * kf->F[0][1] + kf->Q[1][0];
    kf->P[1][1] = tmp10 * kf->F[1][0] + tmp11 * kf->F[1][1] + kf->Q[1][1];

    return kf->x[0];
}

/**
 * 更新步骤
 * @return 更新后的 x 坐标
 */
static float kalman1d_update(Kalman1D *kf, float z, float score)
{
    if (!kf->initialized) {
        kalman1d_init_state(kf, z);
        return z;
    }

    /* score 限制到 [0.05, 1.0] */
    score = clamp_f(score, 0.05f, 1.0f);

    /* score 越低，越相信预测 → R 越大 */
    float R = kf->R_base / score;

    /* score 越低，允许预测变化更大 → Q 放大 */
    float q_scale = 1.0f + (1.0f - score) * 2.0f;
    kf->Q[0][0] = kf->Q_base[0][0] * q_scale;
    kf->Q[1][1] = kf->Q_base[1][1] * q_scale;

    /* innovation: y = z - H @ x = z - x[0] */
    float innovation = z - (kf->H[0] * kf->x[0] + kf->H[1] * kf->x[1]);

    /* innovation covariance: S = H @ P @ H^T + R */
    /* H = [1, 0], 所以 H @ P @ H^T = P[0][0] */
    float S = kf->P[0][0] + R;

    /* Kalman Gain: K = P @ H^T / S */
    /* H^T = [1; 0], 所以 P @ H^T = [P[0][0]; P[1][0]] */
    float K0 = kf->P[0][0] / S;
    float K1 = kf->P[1][0] / S;

    /* 更新状态: x = x + K * innovation */
    kf->x[0] += K0 * innovation;
    kf->x[1] += K1 * innovation;

    /* 更新协方差: P = (I - K @ H) @ P */
    /* K @ H = [[K0*1, K0*0], [K1*1, K1*0]] = [[K0, 0], [K1, 0]] */
    /* I - K @ H = [[1-K0, 0], [-K1, 1]] */
    float new_P00 = (1.0f - K0) * kf->P[0][0] + 0.0f * kf->P[1][0];
    float new_P01 = (1.0f - K0) * kf->P[0][1] + 0.0f * kf->P[1][1];
    float new_P10 = (-K1)     * kf->P[0][0] + 1.0f * kf->P[1][0];
    float new_P11 = (-K1)     * kf->P[0][1] + 1.0f * kf->P[1][1];

    kf->P[0][0] = new_P00;
    kf->P[0][1] = new_P01;
    kf->P[1][0] = new_P10;
    kf->P[1][1] = new_P11;

    return kf->x[0];
}

/* ========== LaneTracker 实现 ========== */

LaneTrackerConfig lane_tracker_default_config(void)
{
    LaneTrackerConfig cfg;
    cfg.lane_num         = XMEDIA_SVP_LANE_MAX_NUM;
    cfg.point_num        = XMEDIA_SVP_LANE_MAX_ROW_POINT;
    cfg.init_score_thresh = 0.70f;
    cfg.score_thresh      = 0.55f;
    cfg.gate_base         = 8.0f;
    cfg.gate_scale        = 0.08f;
    cfg.max_miss          = 5;
    return cfg;
}

void lane_tracker_init(LaneTracker *tracker, const LaneTrackerConfig *config)
{
    if (!tracker) return;

    if (config) {
        tracker->config = *config;
    } else {
        tracker->config = lane_tracker_default_config();
    }

    /* 初始化所有 Kalman 滤波器 */
    for (int i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (int j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            kalman1d_init(&tracker->filters[i][j],
                          1.0f,   /* process_noise_x */
                          0.5f,   /* process_noise_v */
                          4.0f);  /* measure_noise */
            tracker->track_state[i][j].miss = 0;
        }
    }
}

void lane_tracker_reset(LaneTracker *tracker)
{
    if (!tracker) return;

    for (int i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (int j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            kalman1d_reset(&tracker->filters[i][j]);
            tracker->track_state[i][j].miss = 0;
        }
    }
}

/**
 * 根据 y 坐标查找最近的 row 索引（二分查找）
 */
static int find_row_index(float y)
{
    int left  = 0;
    int right = XMEDIA_SVP_LANE_MAX_ROW_POINT - 1;

    /* 边界检查 */
    if (y < ROW_ANCHORS[0] - 2.0f || y > ROW_ANCHORS[right] + 2.0f) {
        return -1;
    }

    /* 二分查找第一个 >= y 的位置 */
    while (left < right) {
        int mid = (left + right) / 2;
        if ((float)ROW_ANCHORS[mid] < y) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    /* 比较 left 和 left-1，取更近的那个 */
    int best = left;
    if (left > 0) {
        float diff_left  = (float)ROW_ANCHORS[left]     - y;
        float diff_prev  = y - (float)ROW_ANCHORS[left - 1];
        if (diff_left < 0.0f) diff_left = -diff_left;
        if (diff_prev < 0.0f) diff_prev = -diff_prev;
        if (diff_prev < diff_left) {
            best = left - 1;
        }
    }

    /* 容差检查：距离不能超过相邻 anchor 间距的一半 */
    float diff = y - (float)ROW_ANCHORS[best];
    if (diff < 0.0f) diff = -diff;

    float tolerance = 3.0f;  /* 默认容差 */
    if (best < XMEDIA_SVP_LANE_MAX_ROW_POINT - 1) {
        float span = (float)(ROW_ANCHORS[best + 1] - ROW_ANCHORS[best]);
        tolerance = span * 0.5f + 0.5f;
    } else if (best > 0) {
        float span = (float)(ROW_ANCHORS[best] - ROW_ANCHORS[best - 1]);
        tolerance = span * 0.5f + 0.5f;
    }

    if (diff > tolerance) {
        return -1;
    }

    return best;
}

void lane_tracker_update(LaneTracker *tracker, xmedia_svp_adas_result *lane_result)
{
    if (!tracker || !lane_result) return;

    int lane_num  = tracker->config.lane_num;
    int point_num = tracker->config.point_num;

    if (lane_num  > XMEDIA_SVP_LANE_MAX_NUM)       lane_num  = XMEDIA_SVP_LANE_MAX_NUM;
    if (point_num > XMEDIA_SVP_LANE_MAX_ROW_POINT)  point_num = XMEDIA_SVP_LANE_MAX_ROW_POINT;

    for (int lane_idx = 0; lane_idx < lane_num; lane_idx++) {
        /* ------ 建查找表：row_idx → (x, score) ------ */
        float point_x[XMEDIA_SVP_LANE_MAX_ROW_POINT];
        float point_score[XMEDIA_SVP_LANE_MAX_ROW_POINT];
        int   point_valid[XMEDIA_SVP_LANE_MAX_ROW_POINT];

        memset(point_valid, 0, sizeof(point_valid));

        int num_pts = lane_result->lane_point_num[lane_idx];
        if (num_pts > XMEDIA_SVP_LANE_MAX_ROW_POINT) {
            num_pts = XMEDIA_SVP_LANE_MAX_ROW_POINT;
        }
        if (num_pts < 0) num_pts = 0;

        for (int p = 0; p < num_pts; p++) {
            xmedia_svp_keypoint *kp = &lane_result->row_result[lane_idx][p];

            /* 用 find_row_index 把 y 坐标映射到 row 索引 */
            int row_idx = find_row_index(kp->y);
            if (row_idx < 0 || row_idx >= point_num) {
                continue;
            }

            /* 同一个 row 有多个点时，取 score 最高的 */
            if (!point_valid[row_idx] || kp->score > point_score[row_idx]) {
                point_x[row_idx]     = kp->x;
                point_score[row_idx] = kp->score;
                point_valid[row_idx] = 1;
            }
        }

        /* ------ 遍历每个 row，执行 Kalman 跟踪 ------ */
        xmedia_svp_keypoint out_points[XMEDIA_SVP_LANE_MAX_ROW_POINT];
        int output_count = 0;

        for (int row_idx = 0; row_idx < point_num; row_idx++) {
            float anchor_y = (float)ROW_ANCHORS[row_idx];

            Kalman1D   *kf    = &tracker->filters[lane_idx][row_idx];
            TrackState *state = &tracker->track_state[lane_idx][row_idx];

            int   has_detect = point_valid[row_idx];
            float detect_x   = has_detect ? point_x[row_idx] : 0.0f;
            float score      = has_detect ? point_score[row_idx] : 0.0f;

            /* ==== 未初始化 ==== */
            if (!kf->initialized) {
                if (!has_detect) continue;
                if (score >= tracker->config.init_score_thresh) {
                    kalman1d_init_state(kf, detect_x);
                    state->miss = 0;
                    out_points[output_count].x     = detect_x;
                    out_points[output_count].y     = anchor_y;
                    out_points[output_count].score = score;
                    output_count++;
                }
                continue;
            }

            /* ==== 预测 ==== */
            float pred_x = kalman1d_predict(kf);

            /* ---- 无检测点 ---- */
            if (!has_detect) {
                state->miss++;
                if (state->miss > tracker->config.max_miss) {
                    kalman1d_reset(kf);
                    state->miss = 0;
                } else {
                    out_points[output_count].x     = pred_x;
                    out_points[output_count].y     = anchor_y;
                    out_points[output_count].score = 0.5f;
                    output_count++;
                }
                continue;
            }

            /* ---- score 太低 ---- */
            if (score < tracker->config.score_thresh) {
                state->miss++;
                if (state->miss > tracker->config.max_miss) {
                    kalman1d_reset(kf);
                    state->miss = 0;
                } else {
                    out_points[output_count].x     = pred_x;
                    out_points[output_count].y     = anchor_y;
                    out_points[output_count].score = score;
                    output_count++;
                }
                continue;
            }

            /* ---- 动态 Gate ---- */
            float gate = tracker->config.gate_base + tracker->config.gate_scale * anchor_y;
            gate *= score;

            float diff = detect_x - pred_x;
            if (diff < 0.0f) diff = -diff;

            if (diff > gate) {
                state->miss++;
                if (state->miss > tracker->config.max_miss) {
                    kalman1d_reset(kf);
                    state->miss = 0;
                } else {
                    out_points[output_count].x     = pred_x;
                    out_points[output_count].y     = anchor_y;
                    out_points[output_count].score = score;
                    output_count++;
                }
                continue;
            }

            /* ==== Kalman 更新 ==== */
            float updated_x = kalman1d_update(kf, detect_x, score);
            state->miss = 0;

            out_points[output_count].x     = updated_x;
            out_points[output_count].y     = anchor_y;
            out_points[output_count].score = score;
            output_count++;
        }

        /* ------ 写回 row_result ------ */
        for (int p = 0; p < output_count; p++) {
            lane_result->row_result[lane_idx][p] = out_points[p];
        }
        lane_result->lane_point_num[lane_idx]        = output_count;
    }
}