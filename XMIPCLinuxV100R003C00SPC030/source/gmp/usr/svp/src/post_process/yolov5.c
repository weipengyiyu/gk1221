#include "yolov5.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h> 

static void svp_time_profile_log(const char *stage, long long elapsed_ns)
{
    static FILE *fp = XMEDIA_NULL;
    const char *path;
    struct timespec now;
    struct tm tm_now;
    char ts[32];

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
}

// 每个特征中的x、y、w、h、socre长度
#define XYWHF_LEN 5

// 每层feature_map的下采样倍数
static const xmedia_s32 k_strides_3layer[LAYER_MIN_NUM] = {8, 16, 32};
static const xmedia_s32 k_strides_4layer[LAYER_NUM_FOUR] = {4, 8, 16, 32};
static xmedia_svp_detect_result *bbox_point[LAYER_NUM_FOUR];

/**
 * @brief
 *
 * @param width
 * @param height
 * @param stride yolov5最大下采样倍数=32
 * @return xmedia_s32
 */

// 定义一个结构体来模拟std::vector的功能
typedef struct {
    float *data;
    int size;
    int capacity;
} FloatVector;

typedef struct {
    int *data;
    int size;
    int capacity;
} IntVector;

// 初始化FloatVector
void initFloatVector(FloatVector *vec) {
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 初始化IntVector
void initIntVector(IntVector *vec) {
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 向FloatVector中添加元素
void pushFloat(FloatVector *vec, float value) {
    if (vec->size == vec->capacity) {
        if (vec->capacity == 0) {
            vec->capacity = 1;
        } else {
            vec->capacity *= 2;
        }
        vec->data = (float *)realloc(vec->data, vec->capacity * sizeof(float));
    }
    vec->data[vec->size++] = value;
}

// 向IntVector中添加元素
void pushInt(IntVector *vec, int value) {
    if (vec->size == vec->capacity) {
        if (vec->capacity == 0) {
            vec->capacity = 1;
        } else {
            vec->capacity *= 2;
        }
        vec->data = (int *)realloc(vec->data, vec->capacity * sizeof(int));
    }
    vec->data[vec->size++] = value;
}

// 释放FloatVector的内存
void freeFloatVector(FloatVector *vec) {
    free(vec->data);
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 释放IntVector的内存
void freeIntVector(IntVector *vec) {
    free(vec->data);
    vec->data = NULL;
    vec->size = 0;
    vec->capacity = 0;
}

// 检查元素是否在集合中
int isInSet(IntVector *set, int value) {
    for (int i = 0; i < set->size; i++) {
        if (set->data[i] == value) {
            return 1;
        }
    }
    return 0;
}

// 向集合中添加元素
void addToSet(IntVector *set, int value) {
    if (!isInSet(set, value)) {
        pushInt(set, value);
    }
}


#ifdef USE_NEON_VFPV4
static xmedia_float sigmoid_table[TABLE_SIZE];
static xmedia_float table_size_div200;

void initialize_sigmoid_table() {
    xmedia_float step = TABLE_200 / TABLE_SIZE;
    xmedia_float x = TABLE_MIN;

    table_size_div200 = TABLE_SIZE / TABLE_200;
    for (xmedia_s32 i = 0; i < TABLE_SIZE; ++i) {
        sigmoid_table[i] = 1.0f / (1.0f + exp(-x));
        x += step;
    }
}

static inline float32x4_t sigmoid_neon(float32x4_t x)
{
    float32x4_t vec_index = vmulq_f32(
        vaddq_f32(x, vdupq_n_f32(TABLE_MAX)),
        vdupq_n_f32(table_size_div200));

    int32x4_t lower_idx = vcvtq_s32_f32(vec_index);
    float32x4_t fraction = vsubq_f32(vec_index, vcvtq_f32_s32(lower_idx));

    xmedia_s32 idx0 = vgetq_lane_s32(lower_idx, 0);
    xmedia_s32 idx1 = vgetq_lane_s32(lower_idx, 1);
    xmedia_s32 idx2 = vgetq_lane_s32(lower_idx, 2);
    xmedia_s32 idx3 = vgetq_lane_s32(lower_idx, 3);

    float32x4_t result = {
        sigmoid_table[idx0],
        sigmoid_table[idx1],
        sigmoid_table[idx2],
        sigmoid_table[idx3]
    };

    float32x4_t next_result = {
        sigmoid_table[idx0 + 1],
        sigmoid_table[idx1 + 1],
        sigmoid_table[idx2 + 1],
        sigmoid_table[idx3 + 1]
    };

    return vmlaq_f32(result, fraction, vsubq_f32(next_result, result));
}

static inline float32x4_t dequantize_neon(const int16x4_t data, const float32x4_t scale, const int16x4_t zp)
{
    return vmulq_f32(vcvtq_f32_s32(vmovl_s16(vsub_s16(data, zp))), scale);
}
#endif

/**
 * @brief
 *
 * @param width
 * @param height
 * @param stride yolov5最大下采样倍数=32
 * @return xmedia_s32
 */
static xmedia_s32 check_img_size(xmedia_u32 width, xmedia_u32 height, xmedia_s32 stride)
{
    if (((width % stride) != 0) && ((height % stride) != 0)) {
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 init_sigmoid_table(detect_param* param)
{
    xmedia_float step = TABLE_200 / TABLE_SIZE;
    xmedia_float x = TABLE_MIN;
    xmedia_u32 i;
    param->sigmoid_table = (xmedia_float *)calloc(TABLE_SIZE, sizeof(xmedia_float));
    CHECK_CALLOC_RETURN_ERROR(param->sigmoid_table);

    for (i = 0; i < TABLE_SIZE; i++) {
        *(param->sigmoid_table + i) = 1.0f / (1.0f + exp(-x));
        x += step;
    }

    return XMEDIA_SUCCESS;
}

static inline xmedia_float sigmoid(xmedia_float* sigmoid_table, xmedia_float x)
{
    xmedia_u32 lower_index;
    xmedia_float index, fraction, lower_result, result;

    if ((x >= TABLE_MIN) && (x <= TABLE_MAX)) {
        index = (x + TABLE_MAX) * TABLE_SIZE / TABLE_200;
        lower_index = (xmedia_u32)index;
        fraction = index - lower_index;
        lower_result = *(sigmoid_table + lower_index);
        result = *(sigmoid_table + lower_index + 1);

        return (lower_result + fraction * (result - lower_result));
    }

    return (1.f / (1.f + exp(-x)));
}

static inline xmedia_float inv_sigmoid(xmedia_float x)
{
    return log(1.f / x - 1);
}

xmedia_s32 init_sigmoid_dequantize_table(detect_param *param)
{
    xmedia_s32 i;
    xmedia_float scale = param->quanlize[0].scale;
    xmedia_s32 zp = param->quanlize[0].zp;

    param->sigmoid_dequantize_table = (xmedia_float *)calloc(UNSIGNED_8_BIT_NUM, sizeof(xmedia_float));
    CHECK_CALLOC_GOTO_ERROR(param->sigmoid_dequantize_table, EXIT);
    param->sigmoid_dequantize_table_x2 = (xmedia_float *)calloc(UNSIGNED_8_BIT_NUM, sizeof(xmedia_float));
    CHECK_CALLOC_GOTO_ERROR(param->sigmoid_dequantize_table_x2, EXIT);
    param->sigmoid_dequantize_table_x6 = (xmedia_float *)calloc(UNSIGNED_8_BIT_NUM, sizeof(xmedia_float));
    CHECK_CALLOC_GOTO_ERROR(param->sigmoid_dequantize_table_x6, EXIT);
    param->sigmoid_dequantize_table_x2_sq = (xmedia_float *)calloc(UNSIGNED_8_BIT_NUM, sizeof(xmedia_float));
    CHECK_CALLOC_GOTO_ERROR(param->sigmoid_dequantize_table_x2_sq, EXIT);

    for (i = 0; i < 256; i++) {
        *(param->sigmoid_dequantize_table + i) = 1.f / (1.f + exp(-((xmedia_float)(scale * (i - zp)))));
        *(param->sigmoid_dequantize_table_x2 + i) = (1.f / (1.f + exp(-((xmedia_float)(scale * (i - zp)))))) * 2.0f;
        *(param->sigmoid_dequantize_table_x6 + i) = (1.f / (1.f + exp(-((xmedia_float)(scale * (i - zp)))))) * 6.0f;
        *(param->sigmoid_dequantize_table_x2_sq +i) =
            (xmedia_float)pow((1.f / (1.f + exp(-((xmedia_float)(scale * (i - zp)))))) * 2.0f, 2);
    }

    return XMEDIA_SUCCESS;
EXIT:
    CFREE(param->sigmoid_dequantize_table);
    CFREE(param->sigmoid_dequantize_table_x2);
    CFREE(param->sigmoid_dequantize_table_x6);
    CFREE(param->sigmoid_dequantize_table_x2_sq);
    return XMEDIA_FAILURE;
}

inline static float __clip(float val, float min, float max)
{
    float f = val <= min ? min : (val >= max ? max : val);
    return f;
}

static float CalculateOverlap(float xmin0, float ymin0, float xmax0, float ymax0, float xmin1, float ymin1, float xmax1,
                              float ymax1)
{
    float w = fmax(0.f, fmin(xmax0, xmax1) - fmax(xmin0, xmin1) + 1.0);
    float h = fmax(0.f, fmin(ymax0, ymax1) - fmax(ymin0, ymin1) + 1.0);
    float i = w * h;
    float u = (xmax0 - xmin0 + 1.0) * (ymax0 - ymin0 + 1.0) + (xmax1 - xmin1 + 1.0) * (ymax1 - ymin1 + 1.0) - i;
    return u <= 0.f ? 0.f : (i / u);
}

static int nms(int validCount, FloatVector *outputLocations, IntVector *classIds, IntVector *order, int filterId, float threshold)
{
    for (int i = 0; i < validCount; ++i)
    {
        int n = order->data[i];
        if (n == -1 || classIds->data[n] != filterId)
        {
            continue;
        }
        for (int j = i + 1; j < validCount; ++j)
        {
            int m = order->data[j];
            if (m == -1 || classIds->data[m] != filterId)
            {
                continue;
            }
            float xmin0 = outputLocations->data[n * 4 + 0];
            float ymin0 = outputLocations->data[n * 4 + 1];
            float xmax0 = outputLocations->data[n * 4 + 0] + outputLocations->data[n * 4 + 2];
            float ymax0 = outputLocations->data[n * 4 + 1] + outputLocations->data[n * 4 + 3];

            float xmin1 = outputLocations->data[m * 4 + 0];
            float ymin1 = outputLocations->data[m * 4 + 1];
            float xmax1 = outputLocations->data[m * 4 + 0] + outputLocations->data[m * 4 + 2];
            float ymax1 = outputLocations->data[m * 4 + 1] + outputLocations->data[m * 4 + 3];

            float iou = CalculateOverlap(xmin0, ymin0, xmax0, ymax0, xmin1, ymin1, xmax1, ymax1);

            if (iou > threshold)
            {
                order->data[j] = -1;
            }
        }
    }
    return 0;
}

static int quick_sort_indice_inverse(FloatVector *input, int left, int right, IntVector *indices)
{
    float key;
    int key_index;
    int low = left;
    int high = right;
    if (left < right)
    {
        key_index = indices->data[left];
        key = input->data[left];
        while (low < high)
        {
            while (low < high && input->data[high] <= key)
            {
                high--;
            }
            input->data[low] = input->data[high];
            indices->data[low] = indices->data[high];
            while (low < high && input->data[low] >= key)
            {
                low++;
            }
            input->data[high] = input->data[low];
            indices->data[high] = indices->data[low];
        }
        input->data[low] = key;
        indices->data[low] = key_index;
        quick_sort_indice_inverse(input, left, low - 1, indices);
        quick_sort_indice_inverse(input, low + 1, right, indices);
    }
    return low;
}

static float deqnt_affine_to_f32(xmedia_u8 qnt, int32_t zp, float scale)
{
    return (((float)qnt - (float)zp) * scale);
}

inline static int clamp(float val, int min, int max) { return val > min ? (val < max ? val : max) : min; }
#define SVP_DEUBG_SAVE_FILE
// #define OBJ_CLASS_NUM 80
#define OBJ_CLASS_NUM 17
#define PROP_BOX_SIZE (5 + OBJ_CLASS_NUM)
#define OBJ_NUMB_MAX_SIZE 500

typedef struct {
    xmedia_u32 iteration;
    detect_param *param;
    xmedia_svp_detect_anchors anchors_yaml;
    xmedia_u32 idx;
    xmedia_svp_detect_result *bbox;
} ThreadArgs;

// 线程函数
void* thread_func(void* arg)
{
    ThreadArgs* args = (ThreadArgs*)arg;
    xmedia_s32 i = args->iteration;
    detect_param* param = args->param;
    xmedia_svp_detect_anchors anchors_yaml = args->anchors_yaml;
    xmedia_u8 *addr, thres_u8, conf_u8;
    xmedia_float conf = 0, p_x, p_y, p_w, p_h, x, y, w, h, box_area;
    xmedia_float class_conf = 0;
    xmedia_float class_conf_tmp = 0;
    xmedia_float left_edge, right_edge, top_edge, bottom_edge;
    xmedia_u32 offset;
    xmedia_s32 j, k, l, m, id;
    xmedia_u32 tmp = 0;
    xmedia_u32 idx = 0;
    xmedia_svp_detect_result* bbox;
    bbox_point[i] = (xmedia_svp_detect_result *)calloc(1, param->output_num * sizeof(xmedia_svp_detect_result));
    CHECK_CALLOC_RETURN_NULL(bbox_point[i]);
    bbox = bbox_point[i];

#ifdef USE_NEON_VFPV4
    int16_t temp_data[4];
    float32x4_t temp_result;
#endif

    if (param->aov_flag == XMEDIA_TRUE) {
        m = 2 * i;
    } else {
        m = i;
    }
    addr = (xmedia_u8*)param->model.output.tensor[m].addr;
    thres_u8 = quantize(param->thres_desig, param->quanlize[m].scale, param->quanlize[m].zp);

    for (j = 0; j < ANCHOR_NUM; j++) {
        tmp = (ANCHOR_NUM * 4 + j) * param->feature[i];
        for (k = 0; k < param->feature[i]; k++) {
            offset = tmp + k;
            conf_u8 = addr[offset];
            if (conf_u8 < thres_u8) {
                continue;
            }
            // find max class confidence and id
            id = 0;
            if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON || param->type == XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON ||
                param->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV || param->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
                conf = *(param->sigmoid_dequantize_table + conf_u8);
                offset = (ANCHOR_NUM * XYWHF_LEN + j) * param->feature[i] + k;
                class_conf = *(param->sigmoid_dequantize_table + addr[offset]);
                bbox[idx].classfier_score = class_conf;
            } else {
                class_conf_tmp = 0;
                for (l = XYWHF_LEN; l < (XYWHF_LEN + param->num); l++) {
                    offset = (ANCHOR_NUM * XYWHF_LEN + j * param->num + l - XYWHF_LEN) * param->feature[i] + k;
                    class_conf = sigmoid(param->sigmoid_table,
                        dequantize(addr[offset], param->quanlize[m].scale, param->quanlize[m].zp));
                    if (class_conf > class_conf_tmp) {
                        class_conf_tmp = class_conf;
                        id = l - XYWHF_LEN;
                    }
                }
                bbox[idx].classfier_score = class_conf_tmp;
                conf = class_conf_tmp * sigmoid(param->sigmoid_table,
                    dequantize(conf_u8, param->quanlize[m].scale, param->quanlize[m].zp));
            }
            if (conf > param->attr.detect_threshold) {
                offset = j * 4 * param->feature[i] + k;
                /** 预测值 */
                if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON || param->type == XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON ||
                    param->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV || param->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
                    p_x = *(param->sigmoid_dequantize_table_x2 + addr[param->feature[i] * 0 + offset]);
                    p_y = *(param->sigmoid_dequantize_table_x6 + addr[param->feature[i] * 1 + offset]);
                    p_w = *(param->sigmoid_dequantize_table_x2_sq + addr[param->feature[i] * 2 + offset]);
                    p_h = *(param->sigmoid_dequantize_table_x2_sq + addr[param->feature[i] * 3 + offset]);
                    /** 真实值 */
                    if (anchors_yaml.layer_num == LAYER_MIN_NUM) {
                        x = (p_x + ((k % (param->w / k_strides_3layer[i])) - 0.5f)) * k_strides_3layer[i];
                        y = (p_y + ((k / (param->w / k_strides_3layer[i])) - 0.3f)) * k_strides_3layer[i];
                        w = p_w * anchors_yaml.anchors[i][j].x;
                        h = p_h * anchors_yaml.anchors[i][j].y;
                    } else {
                        x = (p_x + ((k % (param->w / k_strides_4layer[i % 4])) - 0.5f)) * k_strides_4layer[i % 4];
                        y = (p_y + ((k / (param->w / k_strides_4layer[i % 4])) - 0.5f)) * k_strides_4layer[i % 4];
                        w = p_w * anchors_yaml.anchors[i][j].x;
                        h = p_h * anchors_yaml.anchors[i][j].y;
                    }
                } else {
#ifdef USE_NEON_VFPV4
                    temp_data[0] = addr[param->feature[i] * 0 + offset];
                    temp_data[1] = addr[param->feature[i] * 1 + offset];
                    temp_data[2] = addr[param->feature[i] * 2 + offset];
                    temp_data[3] = addr[param->feature[i] * 3 + offset];
                    temp_result = dequantize_neon(vld1_s16((int16_t*)temp_data),
                        vld1q_dup_f32(&param->quanlize[m].scale),
                        vld1_dup_s16((int16_t*)&param->quanlize[m].zp));
                    temp_result = sigmoid_neon(temp_result);
                    p_x = vgetq_lane_f32(temp_result, 0);
                    p_y = vgetq_lane_f32(temp_result, 1);
                    p_w = vgetq_lane_f32(temp_result, 2);
                    p_h = vgetq_lane_f32(temp_result, 3);
#else
                    /** 预测值 */
                    p_x = sigmoid(param->sigmoid_table, dequantize(addr[param->feature[i] * 0 + offset],
                        param->quanlize[m].scale, param->quanlize[m].zp));
                    p_y = sigmoid(param->sigmoid_table, dequantize(addr[param->feature[i] * 1 + offset],
                        param->quanlize[m].scale, param->quanlize[m].zp));
                    p_w = sigmoid(param->sigmoid_table, dequantize(addr[param->feature[i] * 2 + offset],
                        param->quanlize[m].scale, param->quanlize[m].zp));
                    p_h = sigmoid(param->sigmoid_table, dequantize(addr[param->feature[i] * 3 + offset],
                        param->quanlize[m].scale, param->quanlize[m].zp));
#endif
                    /** 真实值 */
                    if (anchors_yaml.layer_num == LAYER_MIN_NUM) {
                        x = (p_x * 2.0f + ((k % (param->w / k_strides_3layer[i])) - 0.5f)) * k_strides_3layer[i];
                        if (param->type == XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE) {
                            y = (-p_y * 6.0f + ((k / (param->w / k_strides_3layer[i])) + 1.5f)) * k_strides_3layer[i];
                        } else {
                            y = (p_y * 2.0f + ((k / (param->w / k_strides_3layer[i])) - 0.5f)) * k_strides_3layer[i];
                        }
                        w = (p_w * 2.0f) * (p_w * 2.0f) * anchors_yaml.anchors[i][j].x;
                        h = (p_h * 2.0f) * (p_h * 2.0f) * anchors_yaml.anchors[i][j].y;
                    } else {
                        x = (p_x * 2.0f +((k % (param->w / k_strides_4layer[i % 4])) - 0.5f)) *
                            k_strides_4layer[i % 4];
                        y = (p_y * 2.0f + ((k / (param->w / k_strides_4layer[i % 4])) - 0.5f)) *
                            k_strides_4layer[i % 4];
                        w = (p_w * 2.0f) * (p_w * 2.0f) * anchors_yaml.anchors[i][j].x;
                        h = (p_h * 2.0f) * (p_h * 2.0f) * anchors_yaml.anchors[i][j].y;
                    }
                }

                if (idx >= param->output_num) {
                    break;
                }

                if (w < 2.0f || h < 2.0f) {
                    continue;
                }
                // 目标框面积大小限制
                if (param->box_area_limit.enable) {
                    box_area = w * h;
                    if ((box_area < param->box_area_limit.min_area) || (box_area > param->box_area_limit.max_area)) {
                        continue;
                    }
                }

                // 边缘过滤
                if (param->box_edge_limit.enable) {
                    left_edge = param->box_edge_limit.w_edge;
                    right_edge = param->w - param->box_edge_limit.w_edge;
                    top_edge = param->box_edge_limit.h_edge;
                    bottom_edge = param->h - param->box_edge_limit.h_edge;
                    if (param->type == XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE ||
                        param->type == XMEDIA_SVP_ALG_TYPE_HEAD) {
                        if (STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y + h * 0.5f)) > bottom_edge
                            && STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y - h * 0.5f)) > 180) {
                            continue;
                        }
                    } else {
                        if (STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x - w * 0.5f)) < left_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x + w * 0.5f)) > right_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y - h * 0.5f)) < top_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y + h * 0.5f)) > bottom_edge) {
                            continue;
                        }
                    }
                }

                bbox[idx].detect_score = conf;
                bbox[idx].alg_type = param->type;
                // 双模型拼接时 前四层和后四层分别为一个类别
                bbox[idx].class_type = (xmedia_svp_class_type)id + (i / 4);
                bbox[idx].rect.x1 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x - w * 0.5f));
                bbox[idx].rect.y1 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y - h * 0.5f));
                bbox[idx].rect.x2 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x + w * 0.5f));
                bbox[idx].rect.y2 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y + h * 0.5f));
                idx++;
            }
        }
    }

    args->idx = idx;
    args->bbox = bbox;

    pthread_exit(NULL); // 退出线程

    return NULL;
}

static xmedia_s32 svp_get_detect_result(detect_param *param, xmedia_svp_detect_result_info *result,
                                                    const xmedia_svp_detect_anchors anchors_yaml)
{
    xmedia_s32 i;
    xmedia_u32 out_box_len;
    xmedia_u32 idx = 0;
    xmedia_svp_detect_result *bbox;

#ifdef SVP_DEBUG_SAVE_FILE
    xmedia_s32 n;
    xmedia_s32 size;
    xmedia_char name[64];
#endif

    bbox = (xmedia_svp_detect_result *)calloc(1, param->output_num * sizeof(xmedia_svp_detect_result));
    CHECK_CALLOC_RETURN_ERROR(bbox);

#ifdef SVP_DEBUG_SAVE_FILE
    SVP_TRACE(MODULE_DBG_ERR, "################################# \n");
    for (n = 0; n < anchors_yaml.layer_num; n++) {
        size = param->feature[n] * 3 * (XYWHF_LEN + param->num);
        SVP_TRACE(MODULE_DBG_ERR, "size:%d ,n:%d\n",size ,n);
        sprintf(name, "output_data%d.bin", n);
        FILE *fp = fopen(name,"wb");
        if (!fp) {
            printf("cannot open %s\n", name);
        }
        fwrite((void*)param->model.output.tensor[n].addr, size, 1, fp);
        fclose(fp);
    }
    SVP_TRACE(MODULE_DBG_ERR, "################################# \n");
#endif

    pthread_t threads[anchors_yaml.layer_num];
    ThreadArgs args[anchors_yaml.layer_num];
    for (i = 0; i < anchors_yaml.layer_num; i++) {
        args[i].param = param;
        args[i].anchors_yaml= anchors_yaml;
        args[i].iteration = i;
        if (pthread_create(&threads[i], NULL, thread_func, &args[i]) != 0) {
            CFREE(bbox);
            SVP_TRACE(MODULE_DBG_ERR, "pthread create failure:%d \n", i);
            return XMEDIA_FAILURE;
        }
    }

    for (i = anchors_yaml.layer_num - 1; i >= 0; i--) {
        pthread_join(threads[i], NULL);
        for (xmedia_u32 j = 0; j < args[i].idx; j++) {
            bbox[idx++] = args[i].bbox[j];
        }
        CFREE(bbox_point[i]);
    }

    if (idx == 0) {
        CFREE(bbox);
        result->target_num = 0;
        return XMEDIA_SUCCESS;
    } else if (idx == 1) {
        result->targets[0] = bbox[0];
        result->target_num = idx;
        CFREE(bbox);
        return XMEDIA_SUCCESS;
    }
    out_box_len = 0;
    det_nms(bbox, idx, param->attr.iou_threshold, &out_box_len);
    // get result
    result->target_num = 0;
    for (i = 0; i < out_box_len; i++) {
        result->targets[result->target_num] = bbox[i];
        result->target_num += 1;
        if (result->target_num >= param->attr.max_target_num) {
            break;
        }
    }

    CFREE(bbox);
    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_get_detect_result_yolov5_bz(detect_param *param, xmedia_svp_detect_result_info *result,
    const xmedia_svp_detect_anchors anchors_yaml)
{
    xmedia_s32 i, j, x, y;
    xmedia_s32 num_grid_x, num_grid_y;
    xmedia_s32 stride;
    xmedia_s32 num_grid;
    xmedia_u8 *addr;
    xmedia_u32 offset;
    xmedia_float cx, cy, w_b, h_b;
    xmedia_u32 idx = 0;
    xmedia_u32 out_box_len;
    xmedia_svp_detect_result *bbox;
    bbox = (xmedia_svp_detect_result *)calloc(1, param->output_num * sizeof(xmedia_svp_detect_result));
    CHECK_CALLOC_RETURN_ERROR(bbox);

    for (i = 0; i < anchors_yaml.layer_num; i++) {
        stride = (xmedia_s32)pow(2, i) * 8;
        // h
        num_grid = param->model.output.tensor[i].shape.dims[2];
        if (param->w > param->h) {
            num_grid_x = param->w / stride;
            num_grid_y = num_grid / num_grid_x;
        } else {
            num_grid_y = param->h / stride;
            num_grid_x = num_grid / num_grid_y;
        }
        addr = (xmedia_u8*)param->model.output.tensor[i].addr;
        offset = 0;

        for (j = 0; j < ANCHOR_NUM; j++) {
            xmedia_float anchor_x = anchors_yaml.anchors[i][j].x;
            xmedia_float anchor_y = anchors_yaml.anchors[i][j].y;
            for (y = 0; y < num_grid_y; y++) {
                for (x = 0; x < num_grid_x; x++) {
                    xmedia_float score = sigmoid(param->sigmoid_table, dequantize(addr[offset + 4],
                        param->quanlize[i].scale, param->quanlize[i].zp));
                    if (score >= param->attr.detect_threshold) {
                        cx = (sigmoid(param->sigmoid_table, dequantize(addr[offset],
                            param->quanlize[i].scale, param->quanlize[i].zp)) * 2.f - 0.5f + x) * stride;
                        cy = (sigmoid(param->sigmoid_table, dequantize(addr[offset + 1],
                            param->quanlize[i].scale, param->quanlize[i].zp)) * 2.f - 0.5f + y) * stride;
                        w_b = pow(sigmoid(param->sigmoid_table, dequantize(addr[offset + 2],
                            param->quanlize[i].scale, param->quanlize[i].zp))* 2.f, 2) * anchor_x;
                        h_b = pow(sigmoid(param->sigmoid_table, dequantize(addr[offset + 3],
                            param->quanlize[i].scale, param->quanlize[i].zp))* 2.f, 2) * anchor_y;

                        if (w_b < 2.0 || h_b < 2.0) {
                            continue;
                        }

                        bbox[idx].detect_score = score;
                        bbox[idx].rect.x1 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, cx - w_b * 0.5f));
                        bbox[idx].rect.y1 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, cy - h_b * 0.5f));
                        bbox[idx].rect.x2 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, cx + w_b * 0.5f));
                        bbox[idx].rect.y2 = STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, cy + h_b * 0.5f));


                        idx++;
                    }
                    // w
                    offset += param->model.output.tensor[i].shape.dims[3];
                }
            }

        }
    }

    if (idx == 0) {
        CFREE(bbox);
        result->target_num = 0;
        return XMEDIA_SUCCESS;
    } else if (idx == 1) {
        result->targets[0] = bbox[0];
        result->target_num = idx;
        CFREE(bbox);
        return XMEDIA_SUCCESS;
    }

    out_box_len = 0;
    det_nms(bbox, idx, param->attr.iou_threshold, &out_box_len);
    // get result
    result->target_num = 0;
    for (i = 0; i < out_box_len; i++) {
        result->targets[result->target_num] = bbox[i];
        result->target_num += 1;
        if (result->target_num >= param->attr.max_target_num) {
            break;
        }
    }
    CFREE(bbox);
    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_get_detect_result_yolov5_open(detect_param *param, xmedia_svp_detect_result_info *result, const xmedia_svp_detect_anchors anchors_yaml)
{
    xmedia_s32 i, j, k, l, validCount = 0;
    xmedia_u32 offset;
    xmedia_u8 *addr, conf_u8;
    xmedia_float box_x, box_y, box_w, box_h;
    /*
    std::vector<float> filterBoxes;
    std::vector<float> objProbs;
    std::vector<int> classId;
    */
    FloatVector filterBoxes;
    FloatVector objProbs;
    IntVector classId;

    initFloatVector(&filterBoxes);
    initFloatVector(&objProbs);
    initIntVector(&classId);
   // object_detect_result_list *od_results;
    xmedia_s32 zp;
    xmedia_float scale;

    int grid_h, grid_w,stride;
    int grid_len;
    for (i = 0; i < 3; i++) {
        addr = (xmedia_u8 *)param->model.output.tensor[i].addr;
        grid_h = param->model.output.tensor[i].shape.dims[2];
        grid_w = param->model.output.tensor[i].shape.dims[3];
        stride = param->h / grid_h;
        grid_len = grid_h * grid_w;
        zp = param->quanlize[i].zp;
        scale = param->quanlize[i].scale;
        //param->thres_desig

        for (j = 0; j < 3; j ++) {
            for (k = 0; k < grid_h; k ++) {
                for (l = 0; l < grid_w; l ++) {
                    conf_u8 = addr[(PROP_BOX_SIZE * j + 4) * grid_len + k * grid_w + l];
                    xmedia_float conf_float = sigmoid(param->sigmoid_table, (deqnt_affine_to_f32(conf_u8, zp, scale)));
                    if (conf_float > param->attr.detect_threshold) {
                        offset = (PROP_BOX_SIZE * j) * grid_len + k * grid_w + l;
                        xmedia_u8 *in_ptr = addr + offset;
                        box_x = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(*in_ptr, zp, scale))) * 2.0 - 0.5;
                        box_y = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[grid_len], zp, scale))) * 2.0 - 0.5;
                        box_w = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[2 * grid_len], zp, scale))) * 2.0;
                        box_h = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(in_ptr[3 * grid_len], zp, scale))) * 2.0;

                        box_x = (box_x + l) * (float)stride;
                        box_y = (box_y + k) * (float)stride;
                        box_w = box_w * box_w * (float)anchors_yaml.anchors[i][j].x;
                        box_h = box_h * box_h * (float)anchors_yaml.anchors[i][j].y;
                        box_x -= (box_w / 2.0);
                        box_y -= (box_h / 2.0);

                        xmedia_u8 maxClassProbs = in_ptr[5 * grid_len];
                        int maxClassId = 0;

                        for (int cla = 1; cla < OBJ_CLASS_NUM; ++cla) {
                            xmedia_u8 prob = in_ptr[(5 + cla) * grid_len];
                            if (prob > maxClassProbs)
                            {
                                maxClassId = cla;
                                maxClassProbs = prob;
                            }
                        }

                        xmedia_float final_conf = (sigmoid(param->sigmoid_table, deqnt_affine_to_f32(maxClassProbs, zp, scale))) * sigmoid(param->sigmoid_table, (deqnt_affine_to_f32(conf_u8, zp, scale)));

                        if (final_conf > param->attr.detect_threshold) {
                            /*
                            objProbs.push_back((deqnt_affine_to_f32(maxClassProbs, zp, scale)) *
                                (deqnt_affine_to_f32(conf_u8, zp, scale)));
                            classId.push_back(maxClassId);
                            validCount++;
                            filterBoxes.push_back(box_x);
                            filterBoxes.push_back(box_y);
                            filterBoxes.push_back(box_w);
                            filterBoxes.push_back(box_h);
                            */
                            pushFloat(&objProbs, final_conf);
                            pushInt(&classId, maxClassId);
                            validCount++;
                            pushFloat(&filterBoxes, box_x);
                            pushFloat(&filterBoxes, box_y);
                            pushFloat(&filterBoxes, box_w);
                            pushFloat(&filterBoxes, box_h);
                        }
                    } else {
                    }
                }
            }
        }
    }

    if (validCount <= 0)
    {
        return 0;
    }

    IntVector indexArray;
    initIntVector(&indexArray);
    for (int i = 0; i < validCount; ++i)
    {

        pushInt(&indexArray, i);
    }
    quick_sort_indice_inverse(&objProbs, 0, validCount - 1, &indexArray);

    IntVector class_set;
    initIntVector(&class_set);

    for (int i =0; i < classId.size; i ++)
    {
        addToSet(&class_set, classId.data[i]);
    }

    for (int i = 0; i < class_set.size; i ++)
    {
        int c = class_set.data[i];
        nms(validCount, &filterBoxes, &classId, &indexArray, c, param->attr.iou_threshold);//对同一类别（c）的候选框进行重叠抑制, 去除高重叠的冗余框，保留置信度最高的框。
    }

    int last_count = 0;
    result->target_num = 0;

    /* box valid detect target */
    for (int i = 0; i < validCount; ++i)
    {
         if (indexArray.data[i] == -1 || last_count >= OBJ_NUMB_MAX_SIZE)
         {
             continue;
         }
        int n = indexArray.data[i];

        float x1 = filterBoxes.data[n * 4 + 0];//letter_box->x_pad=0,letter_box->y_pad=0，letter_box->scale=1，图片不需要调整
        float y1 = filterBoxes.data[n * 4 + 1];
        float x2 = x1 + filterBoxes.data[n * 4 + 2];
        float y2 = y1 + filterBoxes.data[n * 4 + 3];
        int id = classId.data[n];
        float obj_conf = objProbs.data[i];

        result->targets[last_count].rect.x1 = __clip(x1, 0, param->w);
        result->targets[last_count].rect.y1 = __clip(y1, 0, param->h);
        result->targets[last_count].rect.x2 = __clip(x2, 0, param->w);
        result->targets[last_count].rect.y2 = __clip(y2, 0, param->h);
        result->targets[last_count].classfier_score = obj_conf;
        result->targets[last_count].class_type = (xmedia_svp_class_type)id;
        last_count++;
    }
    result->target_num = last_count;
    freeFloatVector(&filterBoxes);
    freeFloatVector(&objProbs);
    freeIntVector(&classId);
    freeIntVector(&indexArray);
    freeIntVector(&class_set);

    return XMEDIA_SUCCESS;
}

static xmedia_float svp_find_max_overlap(svp_stable_box history_box, xmedia_svp_rect cur_rect,
                                                    xmedia_svp_class_type class_type, xmedia_s32 *history_id,
                                                    xmedia_u32 history_box_num)
{
    xmedia_s32 i;
    xmedia_s32 id = -1;
    xmedia_float area1;
    xmedia_float area2;
    xmedia_float mix_area;
    xmedia_float ratio = 0.0f;
    xmedia_float max_ratio = 0.0f;

    for (i = 0; i < history_box_num; i++) {
        if (((history_box.stable_targets[i].rect.x2 - SVP_EPSILON) <= 0 &&
            (history_box.stable_targets[i].rect.x1 - SVP_EPSILON) <= 0) ||
            ((history_box.stable_targets[i].rect.y1 - SVP_EPSILON) <= 0 &&
            (history_box.stable_targets[i].rect.y2 - SVP_EPSILON) <= 0)) {
            continue;
        }
        if (history_box.stable_targets[i].class_type != class_type) {
            continue;
        }

        xmedia_svp_rect history_rect = history_box.stable_targets[i].rect;
        mix_area = STD_MAX(0.0f, STD_MIN(history_rect.x2, cur_rect.x2) - STD_MAX(history_rect.x1, cur_rect.x1)) *
                   STD_MAX(0.0f, STD_MIN(history_rect.y2, cur_rect.y2) - STD_MAX(history_rect.y1, cur_rect.y1));
        if ((mix_area - SVP_EPSILON) <= 0.0f) {
            continue;
        }
        area1 = (history_rect.x2 - history_rect.x1) * (history_rect.y2 - history_rect.y1);
        area2 = (cur_rect.x2 - cur_rect.x1) * (cur_rect.y2 - cur_rect.y1);
        // mix_area为area1与area2相交面积，所以area1 + area2 - mix_area恒大于0
        ratio = mix_area / (area1 + area2 - mix_area);

        if (max_ratio < ratio && ratio > SVP_IOU_STABLE_THRESH_MIDDLE) {
            max_ratio = ratio;
            id = i;
        }
    }
    *history_id = id;

    return max_ratio;
}

static xmedia_float svp_clear_record_box(xmedia_svp_rect rect1, xmedia_svp_rect rect2)
{
    xmedia_float area1;
    xmedia_float area2;
    xmedia_float mix_area;

    mix_area = STD_MAX(0.0f, STD_MIN(rect1.x2, rect2.x2) - STD_MAX(rect1.x1, rect2.x1)) *
               STD_MAX(0.0f, STD_MIN(rect1.y2, rect2.y2) - STD_MAX(rect1.y1, rect2.y1));
    if ((mix_area - SVP_EPSILON) <= 0.0f) {
        return 0.0f;
    }

    area1 = (rect1.x2 - rect1.x1) * (rect1.y2 - rect1.y1);
    area2 = (rect2.x2 - rect2.x1) * (rect2.y2 - rect2.y1);

    return (mix_area / (area1 + area2 - mix_area));
}

static xmedia_void svp_clear_record_by_idx(svp_stable_box *history_box, xmedia_u32 idx,
                                                        xmedia_float iou_threshold, xmedia_u32 history_box_num)
{
    xmedia_s32 i;
    xmedia_float value;

    for (i = 0; i < XMEDIA_SVP_MAX_TARGET_NUM; i++) {
        if (idx == i) {
            continue;
        }
        if (((history_box->stable_targets[i].rect.x2 - SVP_EPSILON) <= 0) &&
            ((history_box->stable_targets[i].rect.x1 - SVP_EPSILON) <= 0)) {
            continue;
        }
        if (history_box->stable_targets[i].class_type != history_box->stable_targets[idx].class_type) {
            continue;
        }

        value = svp_clear_record_box(history_box->stable_targets[i].rect, history_box->stable_targets[idx].rect);
        if (value > iou_threshold) {
            memset(&history_box->stable_targets[i].rect, 0, sizeof(history_box->stable_targets[i].rect));
        }
    }
}

static xmedia_void svp_side_stable_box(svp_stable_box *history_box, xmedia_s32 history_idx,
                                                xmedia_svp_rect *cur_rect, xmedia_u32 history_box_num)
{
    xmedia_float left_diff;
    xmedia_float right_diff;
    xmedia_float top_diff;
    xmedia_float bottom_diff;
    xmedia_float width_diff;
    xmedia_float height_diff;
    xmedia_float history_box_width;
    xmedia_float history_box_height;
    xmedia_float cur_box_width;
    xmedia_float cur_box_height;

    if ((history_idx < 0) || (history_idx > history_box_num)) {
        return;
    }

    history_box_width = fabs(history_box->stable_targets[history_idx].rect.x2 -
                    history_box->stable_targets[history_idx].rect.x1);
    history_box_height = fabs(history_box->stable_targets[history_idx].rect.y2 -
                    history_box->stable_targets[history_idx].rect.y1);
    cur_box_width = fabs(cur_rect->x2 - cur_rect->x1);
    cur_box_height = fabs(cur_rect->y2 - cur_rect->y1);

    left_diff = fabs(cur_rect->x1 - history_box->stable_targets[history_idx].rect.x1);
    right_diff = fabs(cur_rect->x2 - history_box->stable_targets[history_idx].rect.x2);
    top_diff = fabs(cur_rect->y1 - history_box->stable_targets[history_idx].rect.y1);
    bottom_diff = fabs(cur_rect->y2 - history_box->stable_targets[history_idx].rect.y2);
    width_diff = fabs(cur_box_width - history_box_width);
    height_diff = fabs(history_box_height - cur_box_height);

    if ((left_diff * SVP_STABLE_HORIZONTAL_FACTOR < history_box_width) ||
        (width_diff * SVP_STABLE_HORIZONTAL_FACTOR < history_box_width) ||
       ((right_diff * SVP_UNIFORM_FACTOR_A  < left_diff * SVP_UNIFORM_FACTOR_B) &&
        (left_diff * SVP_UNIFORM_FACTOR_A < right_diff * SVP_UNIFORM_FACTOR_B)) ||
       (((xmedia_s32)left_diff ^ (xmedia_s32)right_diff) < 0)) {
        cur_rect->x1 = cur_rect->x1 * SVP_STABLE_CURRENT_RATIO +
                      history_box->stable_targets[history_idx].rect.x1 * SVP_STABLE_HISTORY_RATIO;
        cur_rect->x2 = cur_rect->x2 * SVP_STABLE_CURRENT_RATIO +
                      history_box->stable_targets[history_idx].rect.x2 * SVP_STABLE_HISTORY_RATIO;
    }

    if ((top_diff * SVP_STABLE_VERTICAL_FACTOR < history_box_width) ||
        (height_diff * SVP_STABLE_VERTICAL_FACTOR < history_box_width) ||
       ((bottom_diff * SVP_UNIFORM_FACTOR_A < top_diff * SVP_UNIFORM_FACTOR_B) &&
        (top_diff * SVP_UNIFORM_FACTOR_A < bottom_diff * SVP_UNIFORM_FACTOR_B)) ||
       (((xmedia_s32)top_diff ^ (xmedia_s32)bottom_diff) < 0)) {
        cur_rect->y1 = cur_rect->y1 * SVP_STABLE_CURRENT_RATIO +
                    history_box->stable_targets[history_idx].rect.y1 * SVP_STABLE_HISTORY_RATIO;
        cur_rect->y2 = cur_rect->y2 * SVP_STABLE_CURRENT_RATIO +
                    history_box->stable_targets[history_idx].rect.y2 * SVP_STABLE_HISTORY_RATIO;
    }
}

static xmedia_void svp_stable_filter_rect(svp_stable_box *history_box, svp_stable_box *cur_box,
                                                    xmedia_float iou_threshold, xmedia_u32 history_box_num)
{
    xmedia_s32 i;
    xmedia_s32 idx = -1;

    for (i = 0;i < cur_box->num; i++) {
        xmedia_s32 id = -1;
        xmedia_svp_rect cur_rect = cur_box->stable_targets[i].rect;
        xmedia_svp_class_type class_type = cur_box->stable_targets[i].class_type;
        xmedia_float max_value = svp_find_max_overlap(*history_box, cur_rect, class_type, &id, history_box_num);

        if (max_value > SVP_IOU_STABLE_THRESH_UPPER) {
            cur_rect.x1 = cur_rect.x1 * SVP_STABLE_CURRENT_RATIO +
                         history_box->stable_targets[id].rect.x1 * SVP_STABLE_HISTORY_RATIO;
            cur_rect.x2 = cur_rect.x2 * SVP_STABLE_CURRENT_RATIO +
                         history_box->stable_targets[id].rect.x2 * SVP_STABLE_HISTORY_RATIO;
            cur_rect.y1 = cur_rect.y1 * SVP_STABLE_CURRENT_RATIO +
                         history_box->stable_targets[id].rect.y1 * SVP_STABLE_HISTORY_RATIO;
            cur_rect.y2 = cur_rect.y2 * SVP_STABLE_CURRENT_RATIO +
                         history_box->stable_targets[id].rect.y2 * SVP_STABLE_HISTORY_RATIO;
        } else if (max_value > SVP_IOU_STABLE_THRESH_MIDDLE) {
            svp_side_stable_box(history_box, id, &cur_rect, history_box_num);
        } else if (max_value > iou_threshold) {
            // do nothing
        } else {
            idx = (idx + 1) % history_box_num;
            history_box->stable_targets[idx].rect = cur_rect;
            history_box->stable_targets[idx].class_type = class_type;
            svp_clear_record_by_idx(history_box, idx, iou_threshold, history_box_num);
        }

        cur_box->stable_targets[i].rect = cur_rect;
    }
}

static xmedia_s32 svp_get_stable_result(svp_stable_box *history_box, xmedia_svp_detect_result_info* result,
                                                    detect_param *param)
{
    xmedia_s32 i;
    svp_stable_box cur_box;

    if (result->target_num != 0) {
        cur_box.num = result->target_num;
        for (i = 0; i < result->target_num; i++) {
            cur_box.stable_targets[i].rect = result->targets[i].rect;//检测结果目标框
            cur_box.stable_targets[i].class_type = result->targets[i].class_type;
        }
        svp_stable_filter_rect(history_box, &cur_box, param->attr.iou_threshold, param->attr.max_target_num);
        for (i = 0; i < result->target_num; i++) {
            result->targets[i].rect = cur_box.stable_targets[i].rect;
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_init(detect_param *param, const xmedia_svp_alg_type type, const xmedia_svp_modules *model,
                            xmedia_s32 layer_num)
{
    xmedia_s32 i, ret = XMEDIA_FAILURE;

    if ((model == XMEDIA_NULL) || (param == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    if (param->dup_flag == XMEDIA_FALSE) {
        ret = npu_load_model(model, &param->model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "yolo detector npu load model failed\n");
            return XMEDIA_FAILURE;
        }
    }

    *(param->model.user_count) += 1;

    /** set quanlize param */
    if (layer_num != param->model.output.num && param->aov_flag == XMEDIA_FALSE) {
        SVP_TRACE(MODULE_DBG_ERR, "output num is not %d.\n", layer_num);
        npu_unload_model(&param->model);
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < param->model.output.num; i++) {
        param->quanlize[i].scale = param->model.output.tensor[i].quant.scale;
        param->quanlize[i].zp = param->model.output.tensor[i].quant.zp;
    }
    if (type == XMEDIA_SVP_ALG_TYPE_PERSON || type == XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON ||
        type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV || type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
        ret = init_sigmoid_dequantize_table(param);
    } else {
#ifdef USE_NEON_VFPV4
        initialize_sigmoid_table();
#endif
        ret = init_sigmoid_table(param);
    }
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init_sigmoid_table failed \n");
        return XMEDIA_FAILURE;
    }

    param->type = type;
    param->thres_desig = desigmoid(param->attr.detect_threshold);
    param->output_num = 0;

    if (layer_num == LAYER_MIN_NUM) {
        for (i = 0; i < LAYER_MIN_NUM; i++) {
            if (param->type == XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE) {
                param->feature[i] = (param->w / k_strides_3layer[i]) * ((param->h / k_strides_3layer[i]));
            } else {
                param->feature[i] = (param->w / k_strides_3layer[i]) * ((param->h / k_strides_3layer[i]) + 3 - i);
            }
            param->output_num += ANCHOR_NUM * param->feature[i];
        }
        // 直接使用最大采样倍数
        if (check_img_size(param->w, param->h, k_strides_3layer[LAYER_MIN_NUM - 1]) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "yolo detector input img_size error. w:%d h:%d\n", param->w, param->h);
            return XMEDIA_FAILURE;
        }
    } else if ((layer_num == LAYER_MAX_NUM) || (layer_num == LAYER_NUM_FOUR)) {
        // 下采样非整数时，按最大下采样的向上取整为基准
        xmedia_u32 ceil_w = (param->w + k_strides_4layer[LAYER_NUM_FOUR - 1] - 1) /
                          k_strides_4layer[LAYER_NUM_FOUR - 1];
        xmedia_u32 ceil_h = (param->h + k_strides_4layer[LAYER_NUM_FOUR - 1] - 1) /
                          k_strides_4layer[LAYER_NUM_FOUR - 1];
        ceil_w = ceil_w % 2 == 0 ? ceil_w : ceil_w + 1;
        ceil_h = ceil_h % 2 == 0 ? ceil_h : ceil_h + 1;
        for (i = 0; i < layer_num; i++) {
            param->feature[i] = ceil_w * (xmedia_u32)pow(2,LAYER_NUM_FOUR - 1 - (i % 4)) *
                                ceil_h * (xmedia_u32)pow(2,LAYER_NUM_FOUR - 1 - (i % 4));
            param->output_num += ANCHOR_NUM * param->feature[i];
        }
        if (check_img_size(param->w, param->h, k_strides_4layer[LAYER_NUM_FOUR - 1]) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "yolo detector input img_size error. w:%d h:%d\n", param->w, param->h);
            return XMEDIA_FAILURE;
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "anchor layer num:%d invalid. w:%d h:%d\n", param->w, param->h, layer_num);
        return XMEDIA_FAILURE;
    }

    memcpy(&param->model_attr, model, sizeof(xmedia_svp_modules));

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_deinit(detect_param *param)
{
    CFREE(param->sigmoid_table);
    CFREE(param->sigmoid_dequantize_table);
    CFREE(param->sigmoid_dequantize_table_x2);
    CFREE(param->sigmoid_dequantize_table_x6);
    CFREE(param->sigmoid_dequantize_table_x2_sq);

    if (*(param->model.user_count) == 1) {
        *(param->model.user_count) -= 1;
        return npu_unload_model(&param->model);
    }

    SVP_TRACE(MODULE_DBG_DEBUG, "detect_deinit, detect_modle_user_count: %d\n", *(param->model.user_count));
    *(param->model.user_count) -= 1;

    return XMEDIA_SUCCESS;
}

// /**
//  * @brief 将 YUV420 semi-planar (NV12) 帧保存为 .yuv 文件
//  * @param frame   xmedia_video_frame 结构体指针
//  * @param filename 输出文件名（全路径）
//  */
// static void dump_yuv420_frame(const xmedia_video_frame *frame, const char *filename) {
//     if (!frame || !filename) return;
//     xmedia_u32 width = frame->width, height = frame->height;
//     xmedia_u32 y_stride = frame->stride.y_stride;
//     xmedia_u32 c_stride = frame->stride.c_stride;
//     xmedia_u32 y_size = y_stride * height;
//     int mem_fd = open("/dev/mem", O_RDONLY | O_SYNC);
//     if (mem_fd < 0) return;

//     long page_size = sysconf(_SC_PAGESIZE);
//     off_t y_off = frame->addr.y_phy_addr & (page_size - 1);
//     void *y_base = mmap(NULL, y_size + y_off, PROT_READ, MAP_SHARED,
//                         mem_fd, frame->addr.y_phy_addr - y_off);
//     if (y_base == MAP_FAILED) { close(mem_fd); return; }
//     void *y_addr = (char*)y_base + y_off;

//     FILE *fp = fopen(filename, "wb");
//     if (!fp) { munmap(y_base, y_size + y_off); close(mem_fd); return; }

//     SVP_TRACE(MODULE_DBG_ERR, "pixel_fmt=%d, width=%d, height=%d, y_stride=%d, c_stride=%d\n",
//            frame->pixel_fmt, width, height, y_stride, c_stride);
//     SVP_TRACE(MODULE_DBG_ERR, "Y phy=0x%llx, UV phy=0x%llx\n",
//            (unsigned long long)frame->addr.y_phy_addr,
//            (unsigned long long)frame->addr.c_phy_addr);

//     // 写 Y 平面
//     for (xmedia_u32 row = 0; row < height; row++)
//         fwrite((char*)y_addr + row * y_stride, 1, width, fp);

//     // 根据格式处理 UV
//     xmedia_u32 uv_rows = height / 2;
//     xmedia_u32 uv_size = c_stride * uv_rows;
//     off_t uv_off = frame->addr.c_phy_addr & (page_size - 1);
//     void *uv_base = mmap(NULL, uv_size + uv_off, PROT_READ, MAP_SHARED,
//                          mem_fd, frame->addr.c_phy_addr - uv_off);
//     // 打印 UV 前几个字节
//     if (uv_base != MAP_FAILED) {
//         void *uv_addr = (char*)uv_base + uv_off;
//         xmedia_u8 *uv_test = (xmedia_u8*)uv_addr;
//         SVP_TRACE(MODULE_DBG_ERR, "UV first 16 bytes: ");
//         for (int i = 0; i < 16; i++) SVP_TRACE(MODULE_DBG_ERR, "%02x ", uv_test[i]);
//         SVP_TRACE(MODULE_DBG_ERR, "\n");
//     }
//     if (uv_base != MAP_FAILED) {
//         void *uv_addr = (char*)uv_base + uv_off;
//         if (frame->pixel_fmt == XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420) { // NV21
//             // 交换 UV 顺序：写入时每个 UV 对交换
//             for (xmedia_u32 row = 0; row < uv_rows; row++) {
//                 xmedia_u8 *line = (xmedia_u8*)uv_addr + row * c_stride;
//                 for (xmedia_u32 col = 0; col < width; col += 2) {
//                     fwrite(&line[col+1], 1, 1, fp); // V
//                     fwrite(&line[col],   1, 1, fp); // U
//                 }
//             }
//         } else {
//             SVP_TRACE(MODULE_DBG_ERR, "Unsupported YUV420 format %d\n", frame->pixel_fmt);
//         }
//         SVP_TRACE(MODULE_DBG_ERR, "frame->pixel_fmt:  %d\n", frame->pixel_fmt);
//         munmap(uv_base, uv_size + uv_off);
//     } else {
//         SVP_TRACE(MODULE_DBG_ERR, "mmap UV failed\n");
//     }

//     fclose(fp);
//     munmap(y_base, y_size + y_off);
//     close(mem_fd);
//     SVP_TRACE(MODULE_DBG_ERR, "Dumped to %s\n", filename);
// }

xmedia_s32 detect_process(detect_param *param, const xmedia_svp_input_image *input_image,
                                xmedia_svp_detect_result_info *result, const xmedia_svp_detect_anchors anchors_yaml)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if ((param == XMEDIA_NULL) || (input_image == XMEDIA_NULL) ||
        (result == XMEDIA_NULL) || (input_image->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detect process err! frame:%p, result:%p\n",
                  input_image->frame, result);
        return XMEDIA_FAILURE;
    }

    // printf("%d, %d ,%d ,%d", param->w, input_image->frame->frame.width, param->h, input_image->frame->frame.height);
    if ((input_image->frame->frame.addr.y_phy_addr == 0) ||
        (input_image->frame->frame.width != param->w) || (input_image->frame->frame.height != param->h)) {
        SVP_TRACE(MODULE_DBG_ERR, "picture size w:%d  h:%d \n",
                     input_image->frame->frame.width,
                     input_image->frame->frame.height);
        return XMEDIA_FAILURE;
    }
    if (input_image->frame->frame.stride.y_stride == 0) {
        SVP_TRACE(MODULE_DBG_NOTICE, "Frame stride:%d err\n",input_image->frame->frame.stride.y_stride);
        return XMEDIA_FAILURE;
    }

    // {
    //     static int dump_counter = 0;
    //     char filename[128];
    //     snprintf(filename, sizeof(filename), "/mnt/deploy/dump_frame_%d.yuv", dump_counter++);
    //     dump_yuv420_frame(&input_image->frame->frame, filename);
    // }

    // ---------- 离线图片替换 NPU 输入 ----------
    static xmedia_u64 offline_phy = 0;
    static xmedia_u32 offline_size = 0;
    static xmedia_bool offline_loaded = XMEDIA_FALSE;// 只加载一次离线图片，后续直接使用分配的内存地址

    if (!offline_loaded) {
        xmedia_u32 width = param->w;
        xmedia_u32 height = param->h;
        xmedia_u32 y_size = width * height;
        xmedia_u32 uv_size = width * height / 2;
        offline_size = y_size + uv_size;

        const char *filepath = "/mnt/deploy/nv12_640x640.yuv";
        FILE *fp = fopen(filepath, "rb");
        if (fp) {
            offline_phy = xmedia_mmz_alloc(NULL, "offline_frame", offline_size);
            if (offline_phy) {
                long page_size = sysconf(_SC_PAGESIZE);
                off_t offset = offline_phy & (page_size - 1);
                int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
                if (mem_fd >= 0) {
                    void *vaddr = mmap(NULL, offline_size + offset, PROT_READ | PROT_WRITE, MAP_SHARED,
                                       mem_fd, offline_phy - offset);
                    if (vaddr != MAP_FAILED) {
                        void *write_addr = (char*)vaddr + offset;
                        size_t read_bytes = fread(write_addr, 1, offline_size, fp);
                        if (read_bytes == offline_size) {
                            offline_loaded = XMEDIA_TRUE;
                            SVP_TRACE(MODULE_DBG_NOTICE, "Loaded offline frame %dx%d from %s\n", width, height, filepath);
                        } else {
                            SVP_TRACE(MODULE_DBG_ERR, "Offline file size mismatch\n");
                        }
                        munmap(vaddr, offline_size + offset);
                    } else {
                        SVP_TRACE(MODULE_DBG_ERR, "mmap failed\n");
                    }
                    close(mem_fd);
                } else {
                    SVP_TRACE(MODULE_DBG_ERR, "open /dev/mem failed\n");
                }
                if (!offline_loaded) {
                    xmedia_mmz_free(offline_phy);
                    offline_phy = 0;
                }
            } else {
                SVP_TRACE(MODULE_DBG_ERR, "xmedia_mmz_alloc failed\n");
            }
            fclose(fp);
        } else {
            // SVP_TRACE(MODULE_DBG_ERR, "Cannot open %s\n", filepath);
        }
    }
    struct timespec t_start, t_end;
    long long start_ns, end_ns;
    long long elapsed_ns;
    clock_gettime(CLOCK_REALTIME, &t_start);
    if (offline_loaded) {
        ret = npu_run_model(&param->model, offline_phy);
    } else {
        ret = npu_run_model(&param->model, input_image->frame->frame.addr.y_phy_addr);
    }
    clock_gettime(CLOCK_REALTIME, &t_end);
    start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
    end_ns   = (long long)t_end.tv_sec   * 1000000000LL + t_end.tv_nsec;
    elapsed_ns = end_ns - start_ns;           // 纳秒差值
    svp_time_profile_log("yolov5_npu_process", elapsed_ns);

    memset(&t_start, 0, sizeof(t_start));
    memset(&t_end, 0, sizeof(t_end));
    clock_gettime(CLOCK_REALTIME, &t_start);
    if (param->aov_only_target == XMEDIA_FALSE) {
        if (param->type == XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE) {
            ret = svp_get_detect_result_yolov5_open(param, result, anchors_yaml);
        } else {
            ret = svp_get_detect_result(param, result, anchors_yaml);
        }

        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "yolo detector npu process result failed, ret=0x%x\n", ret);
        }

        ret = svp_get_stable_result(&param->record_result, result, param);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "yolo detector npu process result failed, ret=0x%x\n", ret);
        }
    }
    clock_gettime(CLOCK_REALTIME, &t_end);
    start_ns = (long long)t_start.tv_sec * 1000000000LL + t_start.tv_nsec;
    end_ns   = (long long)t_end.tv_sec   * 1000000000LL + t_end.tv_nsec;
    elapsed_ns = end_ns - start_ns;           // 纳秒差值
    svp_time_profile_log("yolov5_post_process", elapsed_ns);

    return ret;
}

xmedia_s32 detect_set_attr(detect_param *param,  const xmedia_svp_detect_base_attr *ex_attr)
{
    if ((param == XMEDIA_NULL) || (ex_attr == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector set ex_attr get null param:%p attr_ptr:%p]\n", param,ex_attr);
        return XMEDIA_FAILURE;
    }
    // 设置IOU/检测阈值/cls阈值，配置范围(0,1)
    if ((ex_attr->detect_threshold >= 1) || (ex_attr->detect_threshold <= 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "detect threshold abnormal:%2f,Use default!\n", ex_attr->detect_threshold);
        return XMEDIA_SUCCESS;
    }
    if ((ex_attr->iou_threshold >= 1) || (ex_attr->iou_threshold <= 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "detect iou abnormal:%2f,Use default!\n", ex_attr->iou_threshold);
        return XMEDIA_SUCCESS;
    }
    if ((ex_attr->classifier_threshold >= 1) || (ex_attr->classifier_threshold <= 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "detect cls_thr abnormal:%2f,Use default!\n", ex_attr->classifier_threshold);
        return XMEDIA_SUCCESS;
    }
    // 设置最大检测目标，配置范围[1,50]
    if ((ex_attr->max_target_num > XMEDIA_SVP_MAX_TARGET_NUM) || (ex_attr->max_target_num < 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "max_target_num abnormal:%d,Use default!\n", ex_attr->max_target_num);
        return XMEDIA_SUCCESS;
    }
    param->attr = *ex_attr;
    param->thres_desig = desigmoid(param->attr.detect_threshold);

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_get_attr(detect_param *param, xmedia_svp_detect_base_attr *ex_attr)
{
    if ((param == XMEDIA_NULL) || (ex_attr == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_NOTICE, "yolov5 detector get attr get null param:%p attr_ptr:%p\n", param, ex_attr);
        return XMEDIA_FAILURE;
    }
    // 获取检测的配置信息
    memcpy(ex_attr, &param->attr, sizeof(xmedia_svp_detect_base_attr));

    return XMEDIA_SUCCESS;
}
