#include "adas_task.h"
#include "demo_main.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>   // 新增
#include <time.h> 
#include <math.h>
#include <sys/time.h>
#include "lane_kalman_tracker.h"
#include "bev_transform.h"

// 定义宏
#define DETECT_MODULE_IDX  0
#define LANE_MODULE_IDX    1
#define LANE_INPUT_WIDE 640
#define LANE_INPUT_HIGH 640
#define DETECT_INPUT_WIDE 640
#define DETECT_INPUT_HIGH 640
#define SVP_DETECT_MODEL_INPUT_WIDTH 640
#define SVP_DETECT_MODEL_INPUT_HIGHT 640

static LaneTracker g_tracker;

__attribute__((weak)) void demo_health_note_stage_ns(const char *stage, long long elapsed_ns)
{
    (void)stage;
    (void)elapsed_ns;
}

static void svp_time_profile_log(const char *stage, long long elapsed_ns)
{
    static FILE *fp = XMEDIA_NULL;
    const char *path;
    struct timespec now;
    struct tm tm_now;
    char ts[32];

    demo_health_note_stage_ns(stage, elapsed_ns);

    if (fp == XMEDIA_NULL) {
        path = getenv("DEMO_HEALTH_LOG_PATH");
        if (path == XMEDIA_NULL || path[0] == '\0') {
            return;
        }
        fp = fopen(path, "a");
        if (fp == XMEDIA_NULL) {
            return;
        }
        setvbuf(fp, XMEDIA_NULL, _IOLBF, 0);
    }
    clock_gettime(CLOCK_REALTIME, &now);
    localtime_r(&now.tv_sec, &tm_now);
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm_now);
    fprintf(fp, "%s.%03ld [INFO] [TIME_PROFILE] stage=%s elapsed_ns=%lld elapsed_ms=%.3f\n",
            ts, now.tv_nsec / 1000000L, stage, elapsed_ns, elapsed_ns / 1e6);
    fflush(fp);
}

// 增加sigmoid函数
static xmedia_float sigmoid(xmedia_float x)
{
    if (x >= 0.0f) {
        xmedia_float z = exp(-x);
        return 1.0f / (1.0f + z);
    } else {
        xmedia_float z = exp(x);
        return z / (1.0f + z);
    }
}

static xmedia_svp_detect_anchors yolov5_anchors_three = {
    .anchors = {{{3.43944f, 9.06248f}, {7.82032f, 7.19144f}, {6.98832f, 16.18752f}},
                {{14.90624f, 12.27344f}, {17.28128f, 30.21872f}, {26.45312f, 19.90624f}},
                {{42.03136f, 32.81248f}, {76.87488f, 56.68736f}, {151.62495f, 133.12512f}}},
    .layer_num = LAYER_MIN_NUM,
};

// static xmedia_s32 g_cd_tracker_idx = -1;
// static xmedia_bool g_cd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_get_detect_class_id(xmedia_svp_detect_result_info *detect_result,
    xmedia_svp_alg_type type)
{
	if(access("/dev/fzzsend",F_OK)==0)	printf("[%s:%d]a detect_result->target_num:%d\n", __FUNCTION__, __LINE__, detect_result->target_num);

    for (xmedia_s32 i = 0; i < detect_result->target_num; i++) {
		if(access("/dev/fzzsend",F_OK)==0)	printf("[%s:%d] detect_result->targets[%d].alg_type:%d class_type:%d\n", __FUNCTION__, __LINE__, i,detect_result->targets[i].alg_type,detect_result->targets[i].class_type);
        switch (type) {
            case XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE: {
                // SVP_TRACE(MODULE_DBG_ERR, "class_type [%d], classfier_score [%f], target_num [%d]\n", detect_result->targets[i].class_type, detect_result->targets[i].classfier_score, detect_result->target_num);
                switch (detect_result->targets[i].class_type) {
                    case 0: detect_result->targets[i].class_type = 0; break;
                    case 1: detect_result->targets[i].class_type = 1; break;
                    case 2: detect_result->targets[i].class_type = 2; break;
                    case 3: detect_result->targets[i].class_type = 3; break;
                    case 4: detect_result->targets[i].class_type = 4; break;
                    case 5: detect_result->targets[i].class_type = 5; break;
                    case 6: detect_result->targets[i].class_type = 6; break;
                    case 7: detect_result->targets[i].class_type = 7; break;
                    case 8: detect_result->targets[i].class_type = 8; break;
                    case 9: detect_result->targets[i].class_type = 9; break;
                    case 10: detect_result->targets[i].class_type = 10; break;
                    case 11: detect_result->targets[i].class_type = 11; break;
                    case 12: detect_result->targets[i].class_type = 12; break;
                    case 13: detect_result->targets[i].class_type = 13; break;
                    case 14: detect_result->targets[i].class_type = 14; break;
                    case 15: detect_result->targets[i].class_type = 15; break;
                    case 16: detect_result->targets[i].class_type = 16; break;
                    case 17: detect_result->targets[i].class_type = 17; break;
                    case 18: detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX; break;
                    default: detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX; break;
                }
                break;
            }
            default:
                SVP_TRACE(MODULE_DBG_ERR, "detect does not support this type[%d]\n", type);
        }

    }
}

/**
 * @brief 智能飞点过滤：用滑动窗口拟合局部趋势，偏离趋势太远的点剔除
 * @param x_pts  x坐标数组（已按y排序），函数内部会原地修改
 * @param y_pts  y坐标数组（已按y排序），函数内部会原地修改
 * @param count  当前有效点数
 * @return       过滤后的有效点数
 */
static xmedia_s32 smart_outlier_removal(xmedia_float *x_pts, xmedia_float *y_pts, xmedia_s32 count)
{
    xmedia_s32 i, k;
    xmedia_s32 window_size = 6;
    xmedia_float threshold = 50.0f;
    xmedia_s32 half_win = window_size / 2;

    if (count < 5) {
        return count;
    }

    // 标记哪些点需要保留
    xmedia_s32 keep_mask[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    for (i = 0; i < count; i++) {
        keep_mask[i] = 1;
    }

    for (i = 0; i < count; i++) {
        xmedia_s32 start = i - half_win;
        xmedia_s32 end   = i + half_win + 1;

        if (start < 0) start = 0;
        if (end > count) end = count;

        // 收集邻居点（排除自己）
        xmedia_float nb_y[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
        xmedia_float nb_x[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
        xmedia_s32 nb_count = 0;

        for (k = start; k < end; k++) {
            if (k == i) continue;
            nb_y[nb_count] = y_pts[k];
            nb_x[nb_count] = x_pts[k];
            nb_count++;
        }

        // 邻居不足3个，无法拟合，跳过
        if (nb_count < 3) {
            continue;
        }

        // 最小二乘法线性拟合: x = a * y + b
        xmedia_float sum_y  = 0.0f;
        xmedia_float sum_x  = 0.0f;
        xmedia_float sum_yx = 0.0f;
        xmedia_float sum_yy = 0.0f;

        for (k = 0; k < nb_count; k++) {
            sum_y  += nb_y[k];
            sum_x  += nb_x[k];
            sum_yx += nb_y[k] * nb_x[k];
            sum_yy += nb_y[k] * nb_y[k];
        }

        xmedia_float N = (xmedia_float)nb_count;
        xmedia_float denom = N * sum_yy - sum_y * sum_y;

        // 分母接近0，跳过
        if (denom > -1e-6f && denom < 1e-6f) {
            continue;
        }

        xmedia_float a = (N * sum_yx - sum_y * sum_x) / denom;
        xmedia_float b = (sum_x - a * sum_y) / N;

        // 计算残差
        xmedia_float predicted_x = a * y_pts[i] + b;
        xmedia_float residual = x_pts[i] - predicted_x;
        if (residual < 0.0f) residual = -residual;

        if (residual > threshold) {
            keep_mask[i] = 0;  // 标记为飞点
        }
    }

    // 根据 keep_mask 原地压缩数组
    xmedia_s32 new_count = 0;
    for (i = 0; i < count; i++) {
        if (keep_mask[i]) {
            x_pts[new_count] = x_pts[i];
            y_pts[new_count] = y_pts[i];
            new_count++;
        }
    }

    return new_count;
}

/* ============================================================
 * 线性插值 (等价于 numpy.interp)
 * y_pts 必须是从小到大排序的
 * ============================================================ */
static xmedia_float linear_interp(xmedia_float y_query,
                                  const xmedia_float *y_pts,
                                  const xmedia_float *x_pts,
                                  xmedia_s32 count)
{
    xmedia_s32 i;

    if (count <= 0) return 0.0f;
    if (count == 1) return x_pts[0];
    if (y_query <= y_pts[0]) return x_pts[0];
    if (y_query >= y_pts[count - 1]) return x_pts[count - 1];

    for (i = 0; i < count - 1; i++) {
        if (y_query >= y_pts[i] && y_query <= y_pts[i + 1]) {
            xmedia_float dy = y_pts[i + 1] - y_pts[i];
            if (dy > -1e-6f && dy < 1e-6f) {
                return x_pts[i];
            }
            xmedia_float t = (y_query - y_pts[i]) / dy;
            return x_pts[i] + t * (x_pts[i + 1] - x_pts[i]);
        }
    }
    return x_pts[count - 1];
}

/* ============================================================
 * 单条车道线约束过滤
 * direction: -1 表示目标线在参考线左侧, +1 表示在右侧
 * 返回过滤后的点数，返回 -1 表示整条线作废
 * ============================================================ */
static xmedia_s32 constrain_single_lane(xmedia_float *target_x,
                                        xmedia_float *target_y,
                                        xmedia_s32 target_count,
                                        const xmedia_float *ref_x,
                                        const xmedia_float *ref_y,
                                        xmedia_s32 ref_count,
                                        xmedia_float avg_width,
                                        xmedia_float width_tolerance,
                                        xmedia_float min_points_ratio,
                                        xmedia_s32 direction)
{
    xmedia_s32 i;
    xmedia_float tmp_x[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_float tmp_y[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_s32 keep_count = 0;

    if (target_count < 5 || ref_count < 5) {
        return target_count;
    }

    xmedia_float ref_y_min = ref_y[0];
    xmedia_float ref_y_max = ref_y[ref_count - 1];
    xmedia_float tol_dist  = avg_width * width_tolerance;

    for (i = 0; i < target_count; i++) {
        xmedia_float y = target_y[i];

        if (y >= ref_y_min && y <= ref_y_max) {
            xmedia_float ref_x_at_y = linear_interp(y, ref_y, ref_x, ref_count);
            xmedia_float expected_x = (direction < 0)
                                      ? (ref_x_at_y - avg_width)
                                      : (ref_x_at_y + avg_width);
            xmedia_float residual = target_x[i] - expected_x;
            if (residual < 0.0f) residual = -residual;

            if (residual > tol_dist) {
                continue;  // 飞点，剔除
            }
        }

        tmp_x[keep_count] = target_x[i];
        tmp_y[keep_count] = target_y[i];
        keep_count++;
    }

    // 保留比例过低，整条线作废
    if ((xmedia_float)keep_count < (xmedia_float)target_count * min_points_ratio) {
        return -1;
    }

    // 拷回原数组
    for (i = 0; i < keep_count; i++) {
        target_x[i] = tmp_x[i];
        target_y[i] = tmp_y[i];
    }
    return keep_count;
}

/* ============================================================
 * 核心函数：多线平行与宽度约束
 * lanes_x[4], lanes_y[4], lanes_count[4] 对应 4 条车道线
 *   [0]=左左, [1]=左, [2]=右, [3]=右右
 * ============================================================ */
static void multi_lane_constraint(xmedia_float lanes_x[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT],
                                  xmedia_float lanes_y[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT],
                                  xmedia_s32 lanes_count[XMEDIA_SVP_LANE_MAX_NUM])
{
    xmedia_s32 i;
    xmedia_float width_tolerance  = 0.3f;
    xmedia_float min_points_ratio = 0.4f;

    // 保存原始 count
    xmedia_s32 orig_count[XMEDIA_SVP_LANE_MAX_NUM];
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) orig_count[i] = lanes_count[i];

    // ---- 检查基准线 ----
    if (lanes_count[1] < 5 || lanes_count[2] < 5) {
        return;
    }

    // ---- 计算基准车道宽度 ----
    xmedia_float min_y1 = lanes_y[1][0],               max_y1 = lanes_y[1][lanes_count[1] - 1];
    xmedia_float min_y2 = lanes_y[2][0],               max_y2 = lanes_y[2][lanes_count[2] - 1];
    xmedia_float overlap_min = (min_y1 > min_y2) ? min_y1 : min_y2;
    xmedia_float overlap_max = (max_y1 < max_y2) ? max_y1 : max_y2;

    if (overlap_min >= overlap_max) return;

    xmedia_float widths[20];
    xmedia_s32 width_count = 0;

    for (i = 0; i < 20; i++) {
        xmedia_float y_s = overlap_min + (overlap_max - overlap_min) * ((xmedia_float)i / 19.0f);
        xmedia_float x1_s = linear_interp(y_s, lanes_y[1], lanes_x[1], lanes_count[1]);
        xmedia_float x2_s = linear_interp(y_s, lanes_y[2], lanes_x[2], lanes_count[2]);
        if (x2_s > x1_s) {
            widths[width_count++] = x2_s - x1_s;
        }
    }
    if (width_count < 5) return;

    // 均值
    xmedia_float sum_w = 0.0f;
    for (i = 0; i < width_count; i++) sum_w += widths[i];
    xmedia_float avg_width = sum_w / (xmedia_float)width_count;

    // 标准差
    xmedia_float sum_sq = 0.0f;
    for (i = 0; i < width_count; i++) {
        xmedia_float d = widths[i] - avg_width;
        sum_sq += d * d;
    }
    xmedia_float var = (width_count > 1) ? (sum_sq / (xmedia_float)(width_count - 1)) : 0.0f;
    // sqrtf
    xmedia_float std_width = 0.0f;
    if (var > 0.0f) {
        std_width = var;
        xmedia_s32 iter;
        for (iter = 0; iter < 20; iter++) {
            std_width = 0.5f * (std_width + var / std_width);
        }
    }

    // 安全检查：方差太大说明检错了
    if (std_width > avg_width * 0.2f) return;

    // ---- 备份原始 lane1 和 lane2 ----
    xmedia_float bk_lane1_x[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_float bk_lane1_y[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_float bk_lane2_x[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_float bk_lane2_y[XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_s32 bk_count1 = orig_count[1];
    xmedia_s32 bk_count2 = orig_count[2];

    for (i = 0; i < bk_count1; i++) { bk_lane1_x[i] = lanes_x[1][i]; bk_lane1_y[i] = lanes_y[1][i]; }
    for (i = 0; i < bk_count2; i++) { bk_lane2_x[i] = lanes_x[2][i]; bk_lane2_y[i] = lanes_y[2][i]; }

    // ---- 约束 lane1 (lane1 在 lane2 左侧, direction=-1) ----
    {
        xmedia_s32 ret = constrain_single_lane(
            lanes_x[1], lanes_y[1], lanes_count[1],
            lanes_x[2], lanes_y[2], lanes_count[2],
            avg_width, width_tolerance, min_points_ratio, -1);
        lanes_count[1] = (ret < 0) ? 0 : ret;
    }

    // ---- 约束 lane2 (lane2 在原始 lane1 右侧, direction=+1) ----
    {
        xmedia_s32 ret = constrain_single_lane(
            lanes_x[2], lanes_y[2], lanes_count[2],
            bk_lane1_x, bk_lane1_y, bk_count1,
            avg_width, width_tolerance, min_points_ratio, 1);
        lanes_count[2] = (ret < 0) ? 0 : ret;
    }

    // ---- 约束 lane0 (lane0 在 lane1 左侧, direction=-1) ----
    if (orig_count[0] >= 5) {
        // 选参考线：过滤后 lane1 >= 5点 用过滤后的，否则用原始备份
        const xmedia_float *ref_x = (lanes_count[1] >= 5) ? lanes_x[1] : bk_lane1_x;
        const xmedia_float *ref_y = (lanes_count[1] >= 5) ? lanes_y[1] : bk_lane1_y;
        xmedia_s32 ref_cnt        = (lanes_count[1] >= 5) ? lanes_count[1] : bk_count1;

        xmedia_s32 ret = constrain_single_lane(
            lanes_x[0], lanes_y[0], lanes_count[0],
            ref_x, ref_y, ref_cnt,
            avg_width, width_tolerance, min_points_ratio, -1);
        lanes_count[0] = (ret < 0) ? 0 : ret;
    }

    // ---- 约束 lane3 (lane3 在 lane2 右侧, direction=+1) ----
    if (orig_count[3] >= 5) {
        const xmedia_float *ref_x = (lanes_count[2] >= 5) ? lanes_x[2] : bk_lane2_x;
        const xmedia_float *ref_y = (lanes_count[2] >= 5) ? lanes_y[2] : bk_lane2_y;
        xmedia_s32 ref_cnt        = (lanes_count[2] >= 5) ? lanes_count[2] : bk_count2;

        xmedia_s32 ret = constrain_single_lane(
            lanes_x[3], lanes_y[3], lanes_count[3],
            ref_x, ref_y, ref_cnt,
            avg_width, width_tolerance, min_points_ratio, 1);
        lanes_count[3] = (ret < 0) ? 0 : ret;
    }
}

static xmedia_s32 generate_lane_points_in_bev(xmedia_float *lanes_x, xmedia_float *lanes_y, xmedia_s32 lanes_count)
{
    if (lanes_count <= 5)
    {
        return lanes_count;
    }

    // 按 y 排序 从小到大
    for (xmedia_s32 i = 0; i < lanes_count - 1; i++)
    {
        for (xmedia_s32 j = i + 1; j < lanes_count; j++)
        {
            if (lanes_y[i] > lanes_y[j])
            {
                xmedia_float tmp = lanes_y[i];
                lanes_y[i] = lanes_y[j];
                lanes_y[j] = tmp;

                xmedia_float tmp_x = lanes_x[i];
                lanes_x[i] = lanes_x[j];
                lanes_x[j] = tmp_x;
            }
        }
    }

    xmedia_float lanes_x_smooth[XMEDIA_SVP_LANE_MAX_FITTED_POINT] = {0.0f};
    xmedia_float lanes_y_smooth[XMEDIA_SVP_LANE_MAX_FITTED_POINT] = {0.0f};
    
    if (lanes_count > XMEDIA_SVP_LANE_MAX_FITTED_POINT){
        lanes_count = XMEDIA_SVP_LANE_MAX_FITTED_POINT;
    }

    for (xmedia_s32 i = 0; i < lanes_count; i++)
    {
        lanes_x_smooth[i] = lanes_x[i];
        lanes_y_smooth[i] = lanes_y[i];
    }

    // 使用最远5个点计算方向
    xmedia_s32 fit_num = lanes_count;

    if (fit_num > 5)
        fit_num = 5;

    xmedia_float sum_k = 0;
    xmedia_s32 valid_k = 0;

    for (xmedia_s32 i = 0; i < fit_num - 1; i++)
    {
        xmedia_float dy = lanes_y_smooth[i+1] - lanes_y_smooth[i];
        if (fabs(dy) < 1e-3)
            continue;

        xmedia_float dx = lanes_x_smooth[i+1] - lanes_x_smooth[i];

        sum_k += dx / dy;
        valid_k++;
    }

    if (valid_k == 0)
    {
        for (xmedia_s32 i = 0; i < lanes_count; i++)
        {
            lanes_x[i] = lanes_x_smooth[i];
            lanes_y[i] = lanes_y_smooth[i];
        }
        return lanes_count;
    }

    xmedia_float k = sum_k / valid_k;

    // 远端间距
    xmedia_float step_y = 2.0f;
    xmedia_float start_x = lanes_x_smooth[0];
    xmedia_float start_y = lanes_y_smooth[0];
    int extend_num = lanes_count;

    // 最大延长距离
    for (xmedia_s32 i = 1; i <= 60; i++)
    {
        xmedia_float new_y = start_y - i * step_y;

        // 不允许超出图像
        if (new_y < 0)
            break;

        xmedia_float new_x = start_x + k * (new_y - start_y);

        // 曲率突变限制 防止突然飞出去
        if (extend_num > lanes_count)
        {
            float prev_x = lanes_x_smooth[extend_num - 1];
            float prev_y = lanes_y_smooth[extend_num - 1];
            float local_dy = new_y - prev_y;
            
            if (fabs(local_dy) > 1e-3)
            {
                float local_dx = new_x - prev_x;
                float local_k = local_dx / local_dy;
                
                if (fabs(k - local_k) > 0.8f)
                    break;
            }
        }

        lanes_x_smooth[extend_num] = new_x;
        lanes_y_smooth[extend_num] = new_y;

        extend_num++;
    }

    // 按 y 排序 从小到大
    for (xmedia_s32 i = 0; i < extend_num - 1; i++)
    {
        for (xmedia_s32 j = i + 1; j < extend_num; j++)
        {
            if (lanes_y_smooth[i] > lanes_y_smooth[j])
            {
                xmedia_float tmp = lanes_y_smooth[i];
                lanes_y_smooth[i] = lanes_y_smooth[j];
                lanes_y_smooth[j] = tmp;

                xmedia_float tmp_x = lanes_x_smooth[i];
                lanes_x_smooth[i] = lanes_x_smooth[j];
                lanes_x_smooth[j] = tmp_x;
            }
        }
    }

    for (xmedia_s32 i = 0; i < extend_num; i++)
    {
        lanes_x[i] = lanes_x_smooth[i];
        lanes_y[i] = lanes_y_smooth[i];
    }

    // x局部平滑
    for (xmedia_s32 i = 1; i < extend_num - 1; i++)
    {
        /*
         * 三点加权平滑
         * 当前点权重大
         * 保留弯道趋势
         */
        lanes_x[i] = 0.25f * lanes_x_smooth[i-1] +
                    0.5f  * lanes_x_smooth[i] +
                    0.25f * lanes_x_smooth[i+1];
    }
    return extend_num;
}

static xmedia_s32 adas_lane_process_row(xmedia_svp_adas_result *output)
{
    xmedia_s32 i;
    xmedia_s32 j;
    xmedia_s32 m;
    xmedia_s32 clean_count;

    xmedia_float all_lanes_x[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_float all_lanes_y[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_MAX_FITTED_POINT];
    xmedia_s32   all_lanes_count[XMEDIA_SVP_LANE_MAX_NUM] = { 0 };
    xmedia_float sx = LANE_INPUT_WIDE / SVP_LANE_INPUT_IMG_WIDTH;
    xmedia_float sy = LANE_INPUT_HIGH / SVP_LANE_INPUT_IMG_HIGHT;

    // 转换为BEV坐标
    image_to_bev(output);

    for (m = 0; m < XMEDIA_SVP_LANE_MAX_NUM; m++){
        xmedia_s32 lane_id = m;
        output->lane_fitted_point_num[lane_id] = 0;
        xmedia_float x_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};
        xmedia_float y_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};

        clean_count = 0;
        for (j = 0; j < output->lane_point_num[lane_id]; j++) {
            xmedia_float x = output->row_result[lane_id][j].x;
            xmedia_float y = output->row_result[lane_id][j].y;

            x_tmp[clean_count] = x;
            y_tmp[clean_count] = y;
            clean_count++;
        }

        // 少于10个算没检测到
        if (clean_count <= 10) {
            all_lanes_count[m] = 0;
            continue;
        }

        // y_tmp从小到大排序
        for (i = 0; i < clean_count - 1; i++) {
            for (j = i + 1; j < clean_count; j++) {
                if (y_tmp[i] > y_tmp[j]) {
                    xmedia_float tmp;

                    tmp = y_tmp[i];
                    y_tmp[i] = y_tmp[j];
                    y_tmp[j] = tmp;

                    tmp = x_tmp[i];
                    x_tmp[i] = x_tmp[j];
                    x_tmp[j] = tmp;
                }
            }
        }

        // 智能飞点过滤
        clean_count = smart_outlier_removal(x_tmp, y_tmp, clean_count);

        // 保存到公共数组，供多线约束使用
        for (i = 0; i < clean_count; i++) {
            all_lanes_x[m][i] = x_tmp[i];
            all_lanes_y[m][i] = y_tmp[i];
        }
        all_lanes_count[m] = clean_count;
    }

    // 多线平行与宽度约束
    multi_lane_constraint(all_lanes_x, all_lanes_y, all_lanes_count);

    // BEV 空间拟合与延长 (处理近处直线、远处弯道)
    for (m = 0; m < XMEDIA_SVP_LANE_MAX_NUM; m++) {
        all_lanes_count[m] = generate_lane_points_in_bev(all_lanes_x[m], all_lanes_y[m], all_lanes_count[m]);
    }

    // 先把 all_lanes_x/y/count 写回 adas_result
    for (m = 0; m < XMEDIA_SVP_LANE_MAX_NUM; m++) {
        xmedia_s32 n = all_lanes_count[m];
        if (n > XMEDIA_SVP_LANE_MAX_FITTED_POINT) {
            n = XMEDIA_SVP_LANE_MAX_FITTED_POINT;
        }
        output->lane_fitted_point_num[m] = n;
        for (i = 0; i < n; i++) {
            output->row_fitted_result[m][i].x = all_lanes_x[m][i];
            output->row_fitted_result[m][i].y = all_lanes_y[m][i];
        }
    }

    // BEV -> 原图
    bev_to_image(output);

    // 映射到原图坐标
    for (m = 0; m < XMEDIA_SVP_LANE_MAX_NUM; m++) {
        for (j = 0; j < output->lane_fitted_point_num[m]; j++) {
            output->row_fitted_result[m][j].y = STD_MIN(STD_MAX(output->row_fitted_result[m][j].y * 1.0f * sy, 0),LANE_INPUT_HIGH-1);
            output->row_fitted_result[m][j].x = STD_MIN(STD_MAX(output->row_fitted_result[m][j].x * 1.0f * sx, 0),LANE_INPUT_WIDE-1);
        }
    }
    return XMEDIA_SUCCESS;
}

static xmedia_s32 adas_lane_cut_cross(xmedia_svp_adas_result *output)
{
    xmedia_s32 i, j, tmp_id;
    xmedia_s32 lane_num = 0;
    xmedia_float cut_y = -1.0f;

    /* ============================================================
     * 第一步：确保所有车道线按 Y 从小到大排序
     * （Python: lane = lane[lane[:, 1].argsort()]）
     * ============================================================ */
    for (tmp_id = 0; tmp_id < XMEDIA_SVP_LANE_MAX_NUM; tmp_id++) {
        xmedia_s32 n = output->lane_fitted_point_num[tmp_id];
        if (n <= 1) continue;

        /* 冒泡排序，按 y 升序 */
        for (i = 0; i < n - 1; i++) {
            for (j = i + 1; j < n; j++) {
                if (output->row_fitted_result[tmp_id][i].y >
                    output->row_fitted_result[tmp_id][j].y) {
                    xmedia_svp_keypoint tmp_pt = output->row_fitted_result[tmp_id][i];
                    output->row_fitted_result[tmp_id][i] = output->row_fitted_result[tmp_id][j];
                    output->row_fitted_result[tmp_id][j] = tmp_pt;
                }
            }
        }
    }

    /* ============================================================
     * 第二步：找所有车道的最小 Y 值
     * （Python: start_y = min(lane[0][1] for all lanes)）
     * ============================================================ */
    xmedia_float start_y = (xmedia_float)SVP_LANE_INPUT_IMG_HIGHT;

    for (tmp_id = 0; tmp_id < XMEDIA_SVP_LANE_MAX_NUM; tmp_id++) {
        if (output->lane_fitted_point_num[tmp_id] <= 0) {
            continue;
        }
        /* 已排序，第一个点就是最小 Y */
        xmedia_float y = output->row_fitted_result[tmp_id][0].y;
        lane_num++;

        if (y < start_y) {
            start_y = y;
        }
    }

    if (lane_num == 0 || start_y >= (xmedia_float)SVP_LANE_INPUT_IMG_HIGHT || start_y < 0.0f || lane_num < 2) {
        return XMEDIA_SUCCESS;
    }

    xmedia_s32 start_y_int = (xmedia_s32)start_y;

    /* ============================================================
     * 第三步：从 start_y 开始，步长 2，寻找第一条不交叉的扫描线
     * （Python: for temp_y in range(start_y, 2160, 2)）
     * ============================================================ */
    for (i = start_y_int; i < (xmedia_s32)SVP_LANE_INPUT_IMG_HIGHT; i += 2) {
        xmedia_float y_scan = (xmedia_float)i;
        xmedia_float last_x = -99999.0f;
        xmedia_s32 valid_lane_num = 0;
        xmedia_bool valid = XMEDIA_TRUE;

        for (tmp_id = 0; tmp_id < XMEDIA_SVP_LANE_MAX_NUM; tmp_id++) {
            xmedia_s32 n = output->lane_fitted_point_num[tmp_id];
            if (n <= 0) continue;

            /*
             * 在已排序的点列中，找到 y_scan 两侧最近的点：
             *   top_idx:    y <= y_scan 的最后一个点（最靠近 y_scan 的上方点）
             *   bottom_idx: y >  y_scan 的第一个点（最靠近 y_scan 的下方点）
             *
             * 注意：Python 代码中 top = top[0] 取的是 y 最小的点，
             *       这里修正为 top[-1]（最靠近 y_scan 的点），这才是正确的插值逻辑。
             */
            xmedia_s32 top_idx = -1;
            xmedia_s32 bottom_idx = -1;

            for (j = 0; j < n; j++) {
                if (output->row_fitted_result[tmp_id][j].y <= y_scan) {
                    top_idx = j;  /* 持续更新，最终停在最后一个 <= y_scan 的点 */
                } else {
                    bottom_idx = j; /* 第一个 > y_scan 的点 */
                    break;
                }
            }

            /* 如果所有点都 <= y_scan（没有 bottom），跳过该线 */
            if (top_idx < 0 && bottom_idx < 0) {
                continue;
            }

            xmedia_float current_x;

            if (top_idx >= 0 && bottom_idx >= 0) {
                /* 两侧都有点 → 线性插值 */
                xmedia_float top_x = output->row_fitted_result[tmp_id][top_idx].x;
                xmedia_float top_y = output->row_fitted_result[tmp_id][top_idx].y;
                xmedia_float bot_x = output->row_fitted_result[tmp_id][bottom_idx].x;
                xmedia_float bot_y = output->row_fitted_result[tmp_id][bottom_idx].y;

                xmedia_float dy = top_y - bot_y;
                if (dy < 0.0f) dy = -dy;

                if (dy > 1e-6f) {
                    current_x = (top_x - bot_x) / (top_y - bot_y)
                                * (y_scan - bot_y) + bot_x;
                } else {
                    current_x = bot_x;
                }
            } else if (bottom_idx >= 0) {
                /* 只有下方的点（所有点 y > y_scan），跳过该线 */
                continue;
            } else {
                /* 只有上方的点（所有点 y <= y_scan），跳过该线 */
                continue;
            }

            /* 交叉检测：x 应该从左到右严格递增 */
            if (valid_lane_num > 0 && current_x <= last_x) {
                valid = XMEDIA_FALSE;
                break;
            }

            last_x = current_x;
            valid_lane_num++;
        }

        if (valid == XMEDIA_TRUE && valid_lane_num >= 2) {
            cut_y = y_scan;
            break;
        }
    }

    /* 没找到交叉线，无需裁剪 */
    if (cut_y < 0.0f) {
        return XMEDIA_SUCCESS;
    }

    /* ============================================================
     * 第四步：裁剪 — 只保留 y > cut_y 的点
     * （Python: lane = lane[lane[:, 1] > cut_y]）
     * ============================================================ */
    for (tmp_id = 0; tmp_id < XMEDIA_SVP_LANE_MAX_NUM; tmp_id++) {
        xmedia_s32 n = output->lane_fitted_point_num[tmp_id];
        if (n <= 0) continue;

        xmedia_s32 new_count = 0;
        for (j = 0; j < n; j++) {
            if (output->row_fitted_result[tmp_id][j].y > cut_y) {
                output->row_fitted_result[tmp_id][new_count] =
                    output->row_fitted_result[tmp_id][j];
                new_count++;
            }
        }
        output->lane_fitted_point_num[tmp_id] = new_count;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 adas_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules *tmp_module = XMEDIA_NULL;
    xmedia_svp_adas_context *adas_context = (xmedia_svp_adas_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(adas_context == XMEDIA_NULL, "adas_init context err!\n");

    // 复制配置
    adas_context->cfg.task_type = cfg.task_type;
    adas_context->cfg.module_num = cfg.module_num;
    adas_context->cfg.modules = (xmedia_svp_modules *)calloc(1, sizeof(xmedia_svp_modules) * cfg.module_num);
    CHECK_CALLOC_GOTO_ERROR(adas_context->cfg.modules, EXIT);
    memcpy(adas_context->cfg.modules, cfg.modules, sizeof(xmedia_svp_modules) * cfg.module_num);

    // 初始化所有信息指针
    adas_context->info.nmv_detect_info = XMEDIA_NULL;
    adas_context->info.car_detect_info = XMEDIA_NULL;
    adas_context->info.lane_info = XMEDIA_NULL;
    adas_context->info.isp_info = XMEDIA_NULL;


    // ========== 多模型模式（至少2个模块） ==========
    if (cfg.module_num >= 2) {
        if (g_adas_config.is_load_detect_model == 1) {
            // 分配目标检测参数并初始化
            adas_context->info.nmv_detect_info = (detect_param *)calloc(1, sizeof(detect_param));
            CHECK_CALLOC_GOTO_ERROR(adas_context->info.nmv_detect_info, EXIT);
            set_default_detect_param(adas_context->info.nmv_detect_info);
            if (cfg.module_num == 2 || cfg.module_num == 3) {
                adas_context->info.nmv_detect_info->w = 640;
                adas_context->info.nmv_detect_info->h = 640;
            } else {
                adas_context->info.nmv_detect_info->w = LANE_INPUT_WIDE;
                adas_context->info.nmv_detect_info->h = LANE_INPUT_HIGH;
            }
            // adas_context->info.nmv_detect_info->num = DETECTION_MODEL_SINGLE;
            adas_context->info.nmv_detect_info->num = DETECTION_MODEL_DOUBLE;
            adas_context->info.nmv_detect_info->anchors = yolov5_anchors_three;

            tmp_module = cfg.modules + DETECT_MODULE_IDX;
            CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "detect model ptr NULL!\n");
            CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
                (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
                EXIT, "YOLOv5 model file not exist!\n");
            ret = detect_init(adas_context->info.nmv_detect_info, tmp_module->alg_type,
                            tmp_module, adas_context->info.nmv_detect_info->anchors.layer_num);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "YOLOv5 detect init failed!\n");
        }

        // 加载车道线模型（第二个模块）
        if (g_adas_config.is_load_lane_model == 1) {
            adas_context->info.lane_info = (svp_lane_info *)calloc(1, sizeof(svp_lane_info));
            CHECK_CALLOC_GOTO_ERROR(adas_context->info.lane_info, EXIT);
            tmp_module = cfg.modules + LANE_MODULE_IDX;
            CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "lane model ptr NULL!\n");
            CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
                (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
                EXIT, "lane model file not exist!\n");
            ret = npu_load_model(tmp_module, &adas_context->info.lane_info->npu_model);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "lane model load failed!\n");
            *(adas_context->info.lane_info->npu_model.user_count) += 1;
            lane_tracker_init(&g_tracker, NULL);
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "Invalid module_num: %d (must be 1,2,3)\n", cfg.module_num);
        goto EXIT;
    }

    return XMEDIA_SUCCESS;

EXIT:
    adas_uninit(adas_context);
    return XMEDIA_FAILURE;
}

xmedia_s32 adas_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_adas_context *adas_context = (xmedia_svp_adas_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(adas_context == XMEDIA_NULL, "adas_uninit context err !\n");

    if (adas_context->info.lane_info != XMEDIA_NULL) {
        if (adas_context->info.lane_info->npu_model.user_count != XMEDIA_NULL &&
            *(adas_context->info.lane_info->npu_model.user_count) == 1) {
            ret = npu_unload_model(&adas_context->info.lane_info->npu_model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "adas unload lane modle failed ! \n");
            }
        }
        if (adas_context->info.lane_info->npu_model.user_count != XMEDIA_NULL) {
            *(adas_context->info.lane_info->npu_model.user_count) =
                *(adas_context->info.lane_info->npu_model.user_count) - 1;
        }
        CFREE(adas_context->info.lane_info);
    }

    if (adas_context->info.nmv_detect_info != XMEDIA_NULL) {
        if (adas_context->info.nmv_detect_info->model.user_count != XMEDIA_NULL) {
            ret = detect_deinit(adas_context->info.nmv_detect_info);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "nmv detect_deinit failed %#x!\n", ret);
            }
        }
        CFREE(adas_context->info.nmv_detect_info);
    }

    CFREE(adas_context->cfg.modules);

    return ret;
}

xmedia_s32 adas_set_attr(xmedia_void *context, const xmedia_svp_adas_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_adas_context *adas_context = (xmedia_svp_adas_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(adas_context == XMEDIA_NULL, "adas_set_attr context err !\n");

    // if (adas_context->info.car_detect_info != XMEDIA_NULL &&
    //     adas_context->info.car_detect_info->model.user_count != XMEDIA_NULL &&
    //     *(adas_context->info.car_detect_info->model.user_count) > 0) {
    //     ret = detect_set_attr(adas_context->info.car_detect_info, &task_attr->car_attr);
    //     CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "car detect_set_attr failed %#x!\n", ret);
    // }

    // if (adas_context->info.plate_detect_info != XMEDIA_NULL &&
    //     adas_context->info.plate_detect_info->model.user_count != XMEDIA_NULL &&
    //     *(adas_context->info.plate_detect_info->model.user_count) > 0) {
    //     ret = detect_set_attr(adas_context->info.plate_detect_info, &task_attr->plate_attr);
    //     CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "plate detect_set_attr failed %#x!\n", ret);
    // }

    // if (adas_context->info.person_detect_info != XMEDIA_NULL &&
    //     adas_context->info.person_detect_info->model.user_count != XMEDIA_NULL &&
    //     *(adas_context->info.person_detect_info->model.user_count) > 0) {
    //     ret = detect_set_attr(adas_context->info.person_detect_info, &task_attr->person_attr);
    //     CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "person detect_set_attr failed %#x!\n", ret);
    // }

    if (adas_context->info.nmv_detect_info != XMEDIA_NULL &&
        adas_context->info.nmv_detect_info->model.user_count != XMEDIA_NULL &&
        *(adas_context->info.nmv_detect_info->model.user_count) > 0) {
        ret = detect_set_attr(adas_context->info.nmv_detect_info, &task_attr->nmv_attr);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "nmv detect_set_attr failed %#x!\n", ret);
    }

    if (adas_context->info.car_detect_info != XMEDIA_NULL &&
        adas_context->info.car_detect_info->model.user_count != XMEDIA_NULL &&
        *(adas_context->info.car_detect_info->model.user_count) > 0) {
        ret = svp_bytetracker_set_attr(adas_context->info.car_detect_info, task_attr->bytetracker_attr);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_set_attr failed %#x!\n", ret);
    }

    // adas_context->info.dist_attr = task_attr->distance_attr;

    return ret;
}

xmedia_s32 adas_get_attr(xmedia_void *context, xmedia_svp_adas_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_adas_context *adas_context = (xmedia_svp_adas_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(adas_context == XMEDIA_NULL, "adas_get_attr context err !\n");

    // if (adas_context->info.car_detect_info != XMEDIA_NULL) {
    //     memcpy(&task_attr->car_attr, &adas_context->info.car_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    // }
    // if (adas_context->info.person_detect_info != XMEDIA_NULL) {
    //     memcpy(&task_attr->person_attr, &adas_context->info.person_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    // }
    if (adas_context->info.nmv_detect_info != XMEDIA_NULL) {
        memcpy(&task_attr->nmv_attr, &adas_context->info.nmv_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    }
    // if (adas_context->info.plate_detect_info != XMEDIA_NULL) {
    //     memcpy(&task_attr->plate_attr, &adas_context->info.plate_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    // }
    // memcpy(&task_attr->distance_attr, &adas_context->info.dist_attr, sizeof(xmedia_svp_adas_distance_attr));

    // if (adas_context->info.car_detect_info != XMEDIA_NULL) {
    //     ret = svp_bytetracker_get_attr(adas_context->info.car_detect_info, &task_attr->bytetracker_attr);
    //     CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_get_attr failed %#x!\n", ret);
    // }

    return ret;
}

static xmedia_s32 adas_lane_post_process(const xmedia_npu_model npu_model, xmedia_svp_adas_result *result)
{
    CHECK_SVP_COND_RETURN_ERROR(result == XMEDIA_NULL, "xmedia_svp_adas_result is NULL !\n");

    xmedia_s32 i, j, k;
    xmedia_u8 *addr;
    xmedia_float max_score, tmp_score;
    xmedia_s32 max_idx;
    xmedia_s32 max_idx_row[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};
    xmedia_s32 valid_row[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};
    xmedia_float score_row[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};

    // (n, x, y ,z) n:batch_size, x:每个点不同位置的概率 y:每条车道线点数 z:车道线数量
    addr = (xmedia_u8 *)npu_model.output.tensor[0].addr; // (1,100,58,4)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            max_score = dequantize(addr[j * XMEDIA_SVP_LANE_MAX_NUM + i], npu_model.output.tensor[0].quant.scale,
                npu_model.output.tensor[0].quant.zp);
            
            max_idx = 0;
            for (k = 1; k < SVP_LANE_ROW_SCORE_NUM; k++) {
                tmp_score = dequantize(
                    addr[k * XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM + j * XMEDIA_SVP_LANE_MAX_NUM + i],
                    npu_model.output.tensor[0].quant.scale,
                    npu_model.output.tensor[0].quant.zp);
                if (tmp_score > max_score) {
                    max_idx = k;
                    max_score = tmp_score;
                }
            }
            max_idx_row[i * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] = max_idx;
        }
    }

    addr = (xmedia_u8 *)npu_model.output.tensor[1].addr; // (1,2,58,4)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            xmedia_float invalid_score = dequantize(addr[j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[1].quant.scale,
                npu_model.output.tensor[1].quant.zp);
            xmedia_float valid_score = dequantize(
                addr[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM + j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[1].quant.scale,
                npu_model.output.tensor[1].quant.zp);
            xmedia_float score_diff = valid_score - invalid_score;
            xmedia_float prob = sigmoid(score_diff);
            score_row[i * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] = prob;
            if (prob > 0.5f)
            {
                valid_row[i * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] = 1;
            }
            else
            {
                valid_row[i * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] = 0;
            }
        }
    }

    // 车道线类型
    addr = (xmedia_u8 *)npu_model.output.tensor[2].addr; // (1,4,8)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_LABEL_NUM; j++) {

            xmedia_float invalid_score = dequantize(addr[i * XMEDIA_SVP_LANE_LABEL_NUM + j],
                npu_model.output.tensor[2].quant.scale,
                npu_model.output.tensor[2].quant.zp);
            
            xmedia_float lane_label_score = sigmoid(invalid_score);

            result->lane_label_result[i][j] = (lane_label_score > 0.5f) ? 1 : 0;
        }
    }


    // 车道线序号
    xmedia_u8 r_l[4] = {0, 1, 2, 3};
    xmedia_float tmp_row[XMEDIA_SVP_LANE_MAX_ROW_POINT][2];
    xmedia_float tmp_score_row[XMEDIA_SVP_LANE_MAX_ROW_POINT];
    xmedia_s32 best_idx, left_idx, right_idx;
    xmedia_s32 valid_point = 0;

    // k最大值邻近点，i第几条车道线
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        valid_point = 0;
        addr = (xmedia_u8 *)npu_model.output.tensor[0].addr;
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            if (valid_row[r_l[i] * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] == 1) {
                best_idx = max_idx_row[r_l[i] * XMEDIA_SVP_LANE_MAX_ROW_POINT + j];
                left_idx = STD_MAX(best_idx - SVP_LANE_LOCAL_WIDTH, 0);
                right_idx = STD_MIN(best_idx + SVP_LANE_LOCAL_WIDTH, (SVP_LANE_ROW_SCORE_NUM - 1));
                xmedia_s32 valid_len = right_idx - left_idx + 1;
                xmedia_float arr[SVP_LANE_LOCAL_WIDTH * 2 + 1];
                xmedia_float result_arr[SVP_LANE_LOCAL_WIDTH * 2 + 1];
                xmedia_float tmp_out = 0;
                for (k = left_idx; k <= right_idx; k++) {
                    arr[k - left_idx] = dequantize(
                        addr[k * XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM +
                        j * XMEDIA_SVP_LANE_MAX_NUM + r_l[i]],
                        npu_model.output.tensor[0].quant.scale,
                        npu_model.output.tensor[0].quant.zp);
                }
                softmax(arr, valid_len, result_arr);
                for (k = left_idx; k <= right_idx; k++) {
                    tmp_out += k * result_arr[k - left_idx];
                }

                // 0.44为anchor值
                tmp_row[valid_point][0] = (tmp_out) / (SVP_LANE_ROW_SCORE_NUM - 1) * SVP_LANE_INPUT_IMG_WIDTH;
                tmp_row[valid_point][1] = ROW_ANCHORS[j] * 1.0;
                tmp_score_row[valid_point] = score_row[r_l[i] * XMEDIA_SVP_LANE_MAX_ROW_POINT + j];
                valid_point++;
            }
        }
        if (valid_point > 6) {
            result->lane_point_num[r_l[i]] = valid_point;
            for (k = 0; k < valid_point; k++) {
                result->row_result[i][k].x = tmp_row[k][0];
                result->row_result[i][k].y = tmp_row[k][1];
                result->row_result[i][k].score = tmp_score_row[k];
            }
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_bool adas_should_run_model(xmedia_u32 frame_idx, int period)
{
    if (period <= 1) {
        return XMEDIA_TRUE;
    }
    return ((frame_idx % (xmedia_u32)period) == 0) ? XMEDIA_TRUE : XMEDIA_FALSE;
}

static xmedia_void adas_cache_detect_result(xmedia_svp_detect_result_info *cache,
    const xmedia_svp_detect_result_info *src)
{
    memcpy(cache, src, sizeof(xmedia_svp_detect_result_info));
}

static xmedia_void adas_restore_detect_result(xmedia_svp_detect_result_info *dst,
    const xmedia_svp_detect_result_info *cache)
{
    memcpy(dst, cache, sizeof(xmedia_svp_detect_result_info));
}

static xmedia_void adas_cache_lane_result(xmedia_svp_adas_result *cache, const xmedia_svp_adas_result *src)
{
    memcpy(cache->lane_point_num, src->lane_point_num, sizeof(cache->lane_point_num));
    memcpy(cache->lane_fitted_point_num, src->lane_fitted_point_num, sizeof(cache->lane_fitted_point_num));
    memcpy(cache->row_result, src->row_result, sizeof(cache->row_result));
    memcpy(cache->col_result, src->col_result, sizeof(cache->col_result));
    memcpy(cache->row_fitted_result, src->row_fitted_result, sizeof(cache->row_fitted_result));
    memcpy(cache->col_fitted_result, src->col_fitted_result, sizeof(cache->col_fitted_result));
    memcpy(cache->coeffs, src->coeffs, sizeof(cache->coeffs));
    memcpy(cache->lane_label_result, src->lane_label_result, sizeof(cache->lane_label_result));
}

static xmedia_void adas_restore_lane_result(xmedia_svp_adas_result *dst, const xmedia_svp_adas_result *cache)
{
    adas_cache_lane_result(dst, cache);
}

inline static float __clip(float val, float min, float max)
{
    float f = val <= min ? min : (val >= max ? max : val);
    return f;
}

xmedia_s32 adas_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_adas_result *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_adas_context *adas_context = (xmedia_svp_adas_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(adas_context == XMEDIA_NULL, "adas_process context err !\n");

    xmedia_video_frame_info *small_frame = input->frame;
    svp_ive_img input_crop_img = {0}, output_crop_img = {0};
    svp_ive_img resize_img = {0}, pad_img = {0};
    xmedia_video_frame_info *resize_frame_detect = XMEDIA_NULL;
    xmedia_video_frame_info *letterbox_frame = XMEDIA_NULL;
    xmedia_video_frame_info *resize_frame = XMEDIA_NULL;
    xmedia_float coeffs[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_FIT_ORDER] = {0};
    static xmedia_u32 g_adas_frame_idx = 0;
    static xmedia_svp_detect_result_info g_detect_result_cache;
    static xmedia_bool g_detect_cache_valid = XMEDIA_FALSE;
    static xmedia_svp_adas_result g_lane_result_cache;
    static xmedia_bool g_lane_cache_valid = XMEDIA_FALSE;
    xmedia_bool run_detect;
    xmedia_bool run_lane;
    int detect_period = g_adas_config.detect_run_period;
    int lane_period = g_adas_config.lane_run_period;

    if (detect_period <= 0) {
        detect_period = 1;
    }
    if (lane_period <= 0) {
        lane_period = 1;
    }

    run_detect = adas_should_run_model(g_adas_frame_idx, detect_period);
    run_lane = adas_should_run_model(g_adas_frame_idx, lane_period);

    if (g_adas_config.is_load_detect_model == 1) {
        if (run_detect &&
            adas_context->info.nmv_detect_info != XMEDIA_NULL &&
            adas_context->info.nmv_detect_info->model.user_count != XMEDIA_NULL &&
            *(adas_context->info.nmv_detect_info->model.user_count) > 0) {
            struct timespec t_start, t_end;
            long long start_ns, end_ns, elapsed_ns;
            xmedia_svp_input_image small_img;
            // small_img.frame = small_frame;
            if(access("/dev/fzzsend",F_OK)==0)  printf("[%s:%d] \n", __FUNCTION__, __LINE__ );
            clock_gettime(CLOCK_REALTIME, &t_start);
            
            // 两个方向各自的缩放比
            xmedia_float r_w = 640 * 1.0 / DETECT_INPUT_WIDE;
            xmedia_float r_h = 360 * 1.0 / DETECT_INPUT_HIGH;

            // padding 偏移
            xmedia_float pad_x = (SVP_DETECT_MODEL_INPUT_WIDTH - 640) * 1.0 / 2;
            xmedia_float pad_y = (SVP_DETECT_MODEL_INPUT_HIGHT - 360) * 1.0 / 2;
            
            // resize to 640 * 360
            resize_img.width = 640;
            resize_img.hight = 360;
            resize_img.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "letterbox_resize", 640 * 360 * 3 / 2);
            CHECK_SVP_COND_GOTO_ERROR(resize_img.img_addr == 0, EXIT, "letterbox_resize mmz alloc fail!\n");

            // 构造 VGS resize 目标帧描述
            resize_frame_detect = (xmedia_video_frame_info *)calloc(1, sizeof(xmedia_video_frame_info));
            CHECK_CALLOC_GOTO_ERROR(resize_frame_detect, EXIT);
            resize_frame_detect->frame.width = 640;
            resize_frame_detect->frame.height = 360;
            resize_frame_detect->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
            resize_frame_detect->frame.stride.y_stride = 640;
            resize_frame_detect->frame.stride.c_stride = 640;
            resize_frame_detect->frame.addr.y_phy_addr = resize_img.img_addr;
            resize_frame_detect->frame.addr.c_phy_addr = resize_img.img_addr + 640 * 360;

            // VGS 硬件缩放640x360
            ret = svp_vgs_resize(small_frame, resize_frame_detect);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_vgs_resize to 640x360 fail!\n")

            // 分配 padding 目标内存 (640x640, YUV420SP) 
            // 使用 memset 填充灰色背景 (Y=114, UV=128) 模拟 cv::Scalar(114,114,114)
            pad_img.width = SVP_DETECT_MODEL_INPUT_WIDTH;
            pad_img.hight = SVP_DETECT_MODEL_INPUT_HIGHT;
            pad_img.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "letterbox_pad", SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT * 3 / 2);
            CHECK_SVP_COND_GOTO_ERROR(pad_img.img_addr == 0, EXIT , "letterbox_pad mmz alloc fail!\n");

            // 填充灰色背景
            xmedia_u8 *pad_vir = (xmedia_u8 *)xmedia_mmz_map(pad_img.img_addr, SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT * 3 / 2, XMEDIA_FALSE);
            // Y 平面: 灰色 114
            memset(pad_vir, 114, SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT);
            // UV 平面: 128 (对应 RGB 灰度无色彩偏移)
            memset(pad_vir + SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT, 128, SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT / 2);
            xmedia_mmz_unmap(pad_vir);

            // 将 640x360 拷贝到 640x640 的居中位置
            ret = svp_ive_padding(resize_img, pad_img, 0, pad_y);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_ive_padding fail!\n");

            // 将 640x640 pad_img 包装为 detect_process 所需的输入格式
            letterbox_frame = (xmedia_video_frame_info *)calloc(1, sizeof(xmedia_video_frame_info));
            CHECK_CALLOC_GOTO_ERROR(letterbox_frame, EXIT);
            letterbox_frame->frame.width  = SVP_DETECT_MODEL_INPUT_WIDTH;
            letterbox_frame->frame.height = SVP_DETECT_MODEL_INPUT_HIGHT;
            letterbox_frame->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
            letterbox_frame->frame.stride.y_stride = SVP_DETECT_MODEL_INPUT_WIDTH;
            letterbox_frame->frame.stride.c_stride = SVP_DETECT_MODEL_INPUT_WIDTH;
            letterbox_frame->frame.addr.y_phy_addr = pad_img.img_addr;
            letterbox_frame->frame.addr.c_phy_addr = pad_img.img_addr + SVP_DETECT_MODEL_INPUT_WIDTH * SVP_DETECT_MODEL_INPUT_HIGHT;

            small_img.frame = letterbox_frame;  // 如果 small_img.frame 是指针类型

            ret = detect_process(adas_context->info.nmv_detect_info, &small_img,
                &output->nmv_result, adas_context->info.nmv_detect_info->anchors);
            
            // 坐标映射到原图
            for (xmedia_s32 i2 = 0; i2 < (xmedia_s32)output->nmv_result.target_num; ++i2)
            {
                xmedia_float x1 = (xmedia_float)output->nmv_result.targets[i2].rect.x1;
                xmedia_float y1 = (xmedia_float)output->nmv_result.targets[i2].rect.y1;
                xmedia_float x2 = (xmedia_float)output->nmv_result.targets[i2].rect.x2;
                xmedia_float y2 = (xmedia_float)output->nmv_result.targets[i2].rect.y2;

                // 减去 padding 偏移
                x1 -= pad_x;
                x2 -= pad_x;
                y1 -= pad_y;
                y2 -= pad_y;

                // 除以缩放比例，映射回原图尺度
                x1 = x1 * 1.0 /r_w;
                y1 = y1 * 1.0 /r_h;
                x2 = x2 * 1.0 /r_w;
                y2 = y2 * 1.0 /r_h;

                output->nmv_result.targets[i2].rect.x1 = __clip(x1, 0, 640);
                output->nmv_result.targets[i2].rect.y1 = __clip(y1, 0, 640);
                output->nmv_result.targets[i2].rect.x2 = __clip(x2, 0, 640);
                output->nmv_result.targets[i2].rect.y2 = __clip(y2, 0, 640);
            }

            clock_gettime(CLOCK_REALTIME, &t_end);
            start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
            end_ns = (long long)t_end.tv_sec * 1000000000LL + t_end.tv_nsec;
            elapsed_ns = end_ns - start_ns;
            svp_time_profile_log("yolov5_npu_process", elapsed_ns);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "yolov5 detect process err !\n");
            if(access("/dev/fzzsend",F_OK)==0)  printf("[%s:%d] \n", __FUNCTION__, __LINE__ );
            clock_gettime(CLOCK_REALTIME, &t_start);
            detect_get_detect_class_id(&output->nmv_result, adas_context->info.nmv_detect_info->type);
            clock_gettime(CLOCK_REALTIME, &t_end);
            start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
            end_ns = (long long)t_end.tv_sec * 1000000000LL + t_end.tv_nsec;
            elapsed_ns = end_ns - start_ns;
            svp_time_profile_log("yolov5_post_process", elapsed_ns);
            adas_cache_detect_result(&g_detect_result_cache, &output->nmv_result);
            g_detect_cache_valid = XMEDIA_TRUE;
        } else if (g_detect_cache_valid == XMEDIA_TRUE) {
            adas_restore_detect_result(&output->nmv_result, &g_detect_result_cache);
        }
    }

    if (g_adas_config.is_load_lane_model == 1) {
        if (!run_lane) {
            if (g_lane_cache_valid == XMEDIA_TRUE) {
                adas_restore_lane_result(output, &g_lane_result_cache);
            }
        } else if (adas_context->info.lane_info != XMEDIA_NULL &&
            adas_context->info.lane_info->npu_model.user_count != XMEDIA_NULL &&
            *(adas_context->info.lane_info->npu_model.user_count) > 0) {
            struct timespec t_start, t_end;
            long long start_ns, end_ns;
            long long elapsed_ns;
            clock_gettime(CLOCK_REALTIME, &t_start);
            input_crop_img.width = SVP_LANE_INPUT_IMG_WIDTH;
            input_crop_img.hight = SVP_LANE_INPUT_IMG_HIGHT;
            input_crop_img.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "lane_input_crop",
                SVP_LANE_INPUT_IMG_WIDTH * SVP_LANE_INPUT_IMG_HIGHT * 3 / 2);
            CHECK_SVP_COND_GOTO_ERROR(input_crop_img.img_addr == 0, EXIT, "lane_input_crop mmz alloc fail !\n");

            resize_frame = (xmedia_video_frame_info *)calloc(1, sizeof(xmedia_video_frame_info));
            CHECK_CALLOC_GOTO_ERROR(resize_frame, EXIT);
            resize_frame->frame.width = SVP_LANE_INPUT_IMG_WIDTH;
            resize_frame->frame.height = SVP_LANE_INPUT_IMG_HIGHT;
            resize_frame->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
            resize_frame->frame.stride.y_stride = SVP_LANE_INPUT_IMG_WIDTH;
            resize_frame->frame.stride.c_stride = SVP_LANE_INPUT_IMG_WIDTH;
            resize_frame->frame.addr.y_phy_addr = input_crop_img.img_addr;
            resize_frame->frame.addr.c_phy_addr = input_crop_img.img_addr + SVP_LANE_INPUT_IMG_WIDTH * SVP_LANE_INPUT_IMG_HIGHT;

            ret = svp_vgs_resize(small_frame, resize_frame);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_vgs_resize fail!\n");

            output_crop_img.width = SVP_LANE_INPUT_IMG_WIDTH;
            output_crop_img.hight = SVP_LANE_CROP_IMG_HIGHT;
            output_crop_img.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "lane_output_crop",
                SVP_LANE_INPUT_IMG_WIDTH * SVP_LANE_CROP_IMG_HIGHT * 3 / 2);
            CHECK_SVP_COND_GOTO_ERROR(output_crop_img.img_addr == 0, EXIT , "lane_output_crop mmz alloc failed! \n");

    #if 0
    // ---------- 车道线模型离线图片替换（静态加载一次）----------
    static svp_ive_img lane_offline_phy = {0};        // 离线图片地址信息结构体
    static xmedia_bool lane_offline_loaded = XMEDIA_FALSE;
    lane_offline_phy.hight = input_crop_img.hight;
    lane_offline_phy.width = input_crop_img.width;
    lane_offline_phy.vir_addr = input_crop_img.vir_addr;
    if (!lane_offline_loaded) {
        // 离线图片尺寸必须与 output_crop_img 完全一致
        xmedia_u32 width = SVP_LANE_INPUT_IMG_WIDTH;        // 例如 640
        xmedia_u32 height = SVP_LANE_INPUT_IMG_HIGHT;        // 例如 320
        xmedia_u32 y_size = width * height;
        xmedia_u32 uv_size = width * height / 2;
        xmedia_u32 frame_size = y_size + uv_size;           // NV12/NV21 总大小

        const char *filepath = "/opt/test/data/lane_nv21_640x360.yuv"; // 请根据实际路径和格式修改
        FILE *fp = fopen(filepath, "rb");
        if (fp) {
            lane_offline_phy.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "lane_offline_frame", frame_size);
            if (lane_offline_phy.img_addr) {
                long page_size = sysconf(_SC_PAGESIZE);
                off_t offset = lane_offline_phy.img_addr & (page_size - 1);
                int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
                if (mem_fd >= 0) {
                    void *vaddr = mmap(NULL, frame_size + offset, PROT_READ | PROT_WRITE,
                                    MAP_SHARED, mem_fd, lane_offline_phy.img_addr - offset);
                    if (vaddr != MAP_FAILED) {
                        void *write_addr = (char *)vaddr + offset;
                        size_t read_bytes = fread(write_addr, 1, frame_size, fp);
                        if (read_bytes == frame_size) {
                            lane_offline_loaded = XMEDIA_TRUE;
                            SVP_TRACE(MODULE_DBG_NOTICE, "Loaded lane offline frame %dx%d from %s\n",
                                    width, height, filepath);
                        } else {
                            SVP_TRACE(MODULE_DBG_ERR, "Lane offline file size mismatch (expected %u, got %zu)\n",
                                    frame_size, read_bytes);
                        }
                        munmap(vaddr, frame_size + offset);
                    } else {
                        SVP_TRACE(MODULE_DBG_ERR, "mmap failed for lane offline frame\n");
                    }
                    close(mem_fd);
                } else {
                    SVP_TRACE(MODULE_DBG_ERR, "open /dev/mem failed\n");
                }
                if (!lane_offline_loaded) {
                    xmedia_mmz_free(lane_offline_phy.img_addr);
                    lane_offline_phy.img_addr = 0;
                }
            } else {
                SVP_TRACE(MODULE_DBG_ERR, "xmedia_mmz_alloc failed for lane offline frame\n");
            }
            fclose(fp);
        } else {
            SVP_TRACE(MODULE_DBG_ERR, "Cannot open lane offline file %s\n", filepath);
        }
    }
    svp_ive_img model_input_addr = lane_offline_loaded ? lane_offline_phy : input_crop_img;

            ret = ive_crop(model_input_addr, output_crop_img, 0, SVP_LANE_INPUT_IMG_HIGHT - SVP_LANE_CROP_IMG_HIGHT);
    #endif
            ret = ive_crop(input_crop_img, output_crop_img, 0, SVP_LANE_INPUT_IMG_HIGHT - SVP_LANE_CROP_IMG_HIGHT);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT , "ive_crop failed! \n");
            clock_gettime(CLOCK_REALTIME, &t_end);
            start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
            end_ns   = (long long)t_end.tv_sec   * 1000000000LL + t_end.tv_nsec;
            elapsed_ns = end_ns - start_ns;           // 纳秒差值
            svp_time_profile_log("lane_pre_crop", elapsed_ns);
            memset(&t_start, 0, sizeof(t_start));
            memset(&t_end, 0, sizeof(t_end));
            clock_gettime(CLOCK_REALTIME, &t_start);
            ret = npu_run_model(&adas_context->info.lane_info->npu_model, output_crop_img.img_addr);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "run lane model failed! \n");
            clock_gettime(CLOCK_REALTIME, &t_end);
            start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
            end_ns   = (long long)t_end.tv_sec   * 1000000000LL + t_end.tv_nsec;
            elapsed_ns = end_ns - start_ns;           // 纳秒差值
            svp_time_profile_log("lane_npu_process", elapsed_ns);

            memset(&t_start, 0, sizeof(t_start));
            memset(&t_end, 0, sizeof(t_end));
            clock_gettime(CLOCK_REALTIME, &t_start);

            ret = adas_lane_post_process(adas_context->info.lane_info->npu_model, output);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "adas_post_process failed! \n");

            // 跟踪车道线
            lane_tracker_update(&g_tracker, output);

            ret = adas_lane_process_row(output);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "adas_lane_process_row failed!\n");

            ret = adas_lane_cut_cross(output);
            CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "adas_lane_cut_cross failed!\n");

            memcpy(output->coeffs, coeffs, sizeof(xmedia_float) * XMEDIA_SVP_LANE_MAX_NUM * XMEDIA_SVP_LANE_FIT_ORDER);
            clock_gettime(CLOCK_REALTIME, &t_end);
            start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
            end_ns   = (long long)t_end.tv_sec   * 1000000000LL + t_end.tv_nsec;
            elapsed_ns = end_ns - start_ns;           // 纳秒差值
            svp_time_profile_log("lane_post_process", elapsed_ns);

            adas_cache_lane_result(&g_lane_result_cache, output);
            g_lane_cache_valid = XMEDIA_TRUE;

            if (output_crop_img.img_addr != 0) {
                xmedia_mmz_free(output_crop_img.img_addr);
            }
            if (input_crop_img.img_addr != 0) {
                xmedia_mmz_free(input_crop_img.img_addr);
            }
            if (resize_img.img_addr != 0) {
                xmedia_mmz_free(resize_img.img_addr);
            }
            if (pad_img.img_addr != 0) {
                xmedia_mmz_free(pad_img.img_addr);
            }
            CFREE(resize_frame);
            resize_frame = XMEDIA_NULL;

            CFREE(resize_frame_detect);
            resize_frame_detect = XMEDIA_NULL;
            CFREE(letterbox_frame);
            letterbox_frame = XMEDIA_NULL;

            input_crop_img.img_addr = 0;
            output_crop_img.img_addr = 0;
            resize_img.img_addr = 0;
            pad_img.img_addr = 0;
        }
    }

    g_adas_frame_idx++;
    return ret;

EXIT:
    CFREE(resize_frame);
    CFREE(resize_frame_detect);
    CFREE(letterbox_frame);

    if (output_crop_img.img_addr != 0) {
        xmedia_mmz_free(output_crop_img.img_addr);
    }

    if (input_crop_img.img_addr != 0) {
        xmedia_mmz_free(input_crop_img.img_addr);
    }

    if (resize_img.img_addr != 0) {
        xmedia_mmz_free(resize_img.img_addr);
    }

    if (pad_img.img_addr != 0) {
        xmedia_mmz_free(pad_img.img_addr);
    }

    /* 失败帧也推进计数，避免卡在同一相位反复重跑 */
    g_adas_frame_idx++;
    return XMEDIA_FAILURE;
}
