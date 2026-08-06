#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include "xmedia_cl.h"
#include "xmedia_mmz.h"
#include "xmedia_sys.h"
#include <sys/time.h>
#include <math.h>
#include "opencv2/opencv.hpp"
#include <vector>
#include <sys/stat.h>

#define ALIGN_BYTE 16
#define DEFAULT_INOUT_NUM 16
#define ALIGN_FUNC(A, ALIGN) \
    ((((A) % (ALIGN)) == 0) ? (A) : ((A) + (ALIGN) - ((A) % (ALIGN))))

#define XMEDIA_SVP_LANE_MAX_NUM 4
#define XMEDIA_SVP_LANE_AXIS_NUM 2
#define XMEDIA_SVP_LANE_MAX_ROW_POINT 25
#define XMEDIA_SVP_LANE_MAX_COL_POINT 20
#define XMEDIA_SVP_LANE_FIT_ORDER 3
#define SVP_LANE_ROW_SCORE_NUM 100
#define SVP_LANE_COL_SCORE_NUM 100
#define SVP_LANE_LOCAL_WIDTH 1
#define SVP_FIT_MAX_RESIDUALS 15
#define SVP_FIT_MIN_NUM 7
#define INPUT_DEFAULT_HIGH 1080
#define INPUT_DEFAULT_WIDE 1920

// 车道线类型数量
#define XMEDIA_SVP_LANE_LABEL_NUM 8

// 车道线类型枚举 ["单列", "多列", "白色", "黄色", "实线", "虚线", "左实右虚", "左虚右实"]
static const char* LANE_LABEL[] = {
            "SINGLE",           // 0
            "MULTI",            // 1  
            "WHITE",            // 2
            "YELLOW",           // 3
            "SOLID",            // 4
            "DASH",             // 5
            "LEFT_SOLID_RIGHT_DASH",  // 6
            "LEFT_DASH_RIGHT_SOLID"   // 7
};

#define STD_MAX(a, b) ((a) > (b) ? (a) : (b))
#define STD_MIN(a, b) ((a) > (b) ? (b) : (a))
typedef struct _xmedia_npu_model {
    xmedia_cl_graph graph;
    xmedia_cl_device_id *devices;
    xmedia_cl_context context;
    xmedia_cl_s32 *output_size;
    xmedia_cl_tensor_info_inout output;       // 模型输出相关数据信息
    xmedia_cl_tensor_info_inout input;        // 模型输入相关数据信息
    xmedia_cl_u64 weight_u64phyaddr;
    xmedia_cl_u64 *weight_u64viraddr;
    xmedia_cl_u64 rgb_u64phyaddr;
    xmedia_cl_u64 *rgb_u64viraddr;
    xmedia_s32 *user_count;
    xmedia_cl_u64 output_u64phyaddr;
    xmedia_cl_u64 *output_u64viraddr;
} xmedia_npu_model;

#define CFREE(a)  \
    if (a) {      \
        free(a);  \
        a = NULL; \
    }

typedef struct {
    xmedia_float x;
    xmedia_float y;
    xmedia_float score;
} xmedia_svp_keypoint;

typedef struct {
    xmedia_s32 lane_point_num[XMEDIA_SVP_LANE_MAX_NUM];
    xmedia_s32 lane_fitted_point_num[XMEDIA_SVP_LANE_MAX_NUM];
    xmedia_svp_keypoint row_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_ROW_POINT];
    xmedia_svp_keypoint col_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_COL_POINT];
    xmedia_svp_keypoint row_fitted_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_ROW_POINT];
    xmedia_svp_keypoint col_fitted_result[XMEDIA_SVP_LANE_AXIS_NUM][XMEDIA_SVP_LANE_MAX_COL_POINT];
    // xmedia_svp_detect_result_info car_result;
    // xmedia_svp_detect_result_info plate_result;
    // xmedia_svp_detect_result_info person_result;
    // xmedia_svp_detect_result_info nmv_result;
    xmedia_float coeffs[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_FIT_ORDER];

    // 记录车道线类型结果
    xmedia_s32 lane_label_result[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_LABEL_NUM];
} xmedia_svp_adas_result;

/**
 * @brief 反量化(定点到浮点)
 *
 * @param data
 * @param scale
 * @param zp
 * @return xmedia_float
 */
static inline xmedia_float dequantize(xmedia_u8 data, xmedia_float scale, xmedia_s32 zp)
{
    return (xmedia_float)(scale * (data - zp));
}

xmedia_void softmax(xmedia_float *arr, xmedia_s32 size, xmedia_float *result_arr)
{

    xmedia_double sum = 0.0;

    for (xmedia_s32 i = 0; i < size; i++) {
        sum += exp(arr[i]);
    }

    for (xmedia_s32 i = 0; i < size; i++) {
        result_arr[i] = exp(arr[i]) / sum;
    }
}

// 增加sigmoid函数
static xmedia_float sigmoid(xmedia_float x)
{
    return 1.0 / (1.0 + exp(-x));
}

static xmedia_s32 adas_lane_post_process(const xmedia_npu_model npu_model, xmedia_svp_adas_result *result)
{
    // CHECK_SVP_COND_RETURN_ERROR(result == XMEDIA_NULL, "xmedia_svp_adas_result is NULL !\n");

    xmedia_s32 i, j, k;
    xmedia_u8 *addr;
    xmedia_float max_score, tmp_score;
    xmedia_s32 max_idx;
    xmedia_float rate = 0;
    xmedia_s32 max_idx_row[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};
    xmedia_s32 max_idx_col[XMEDIA_SVP_LANE_MAX_COL_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};
    xmedia_s32 valid_row[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};
    xmedia_s32 valid_col[XMEDIA_SVP_LANE_MAX_COL_POINT * XMEDIA_SVP_LANE_MAX_NUM] = {0};

    // (n, x, y ,z) n:batch_size, x:每个点不同位置的概率 y:每条车道线点数 z:车道线数量
    addr = (xmedia_u8 *)npu_model.output.tensor[0].addr; // (1,100,25,4)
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

    addr = (xmedia_u8 *)npu_model.output.tensor[1].addr; // (1,100,20,4)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_COL_POINT; j++) {
            max_score = dequantize(addr[j * XMEDIA_SVP_LANE_MAX_NUM + i], npu_model.output.tensor[1].quant.scale,
                npu_model.output.tensor[1].quant.zp);
            max_idx = 0;
            for (k = 1; k < SVP_LANE_COL_SCORE_NUM; k++) {
                tmp_score = dequantize(
                    addr[k * XMEDIA_SVP_LANE_MAX_COL_POINT * XMEDIA_SVP_LANE_MAX_NUM + j * XMEDIA_SVP_LANE_MAX_NUM + i],
                    npu_model.output.tensor[1].quant.scale,
                    npu_model.output.tensor[1].quant.zp);
                if (tmp_score > max_score) {
                    max_idx = k;
                    max_score = tmp_score;
                }
            }
            max_idx_col[i * XMEDIA_SVP_LANE_MAX_COL_POINT + j] = max_idx;
        }
    }

    addr = (xmedia_u8 *)npu_model.output.tensor[2].addr; // (1,2,25,4)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            xmedia_float invalid_score = dequantize(addr[j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[2].quant.scale,
                npu_model.output.tensor[2].quant.zp);
            xmedia_float valid_score = dequantize(
                addr[XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM + j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[2].quant.scale,
                npu_model.output.tensor[2].quant.zp);
            rate = exp(valid_score) / (exp(invalid_score) + exp(valid_score));
            valid_row[i * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] = rate > 0.5 ? 1 :0;
        }
    }

    addr = (xmedia_u8 *)npu_model.output.tensor[3].addr; // (1,2,20,4)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_COL_POINT; j++) {
            xmedia_float invalid_score = dequantize(addr[j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[3].quant.scale,
                npu_model.output.tensor[3].quant.zp);
            xmedia_float valid_score = dequantize(
                addr[XMEDIA_SVP_LANE_MAX_COL_POINT * XMEDIA_SVP_LANE_MAX_NUM + j * XMEDIA_SVP_LANE_MAX_NUM + i],
                npu_model.output.tensor[3].quant.scale,
                npu_model.output.tensor[3].quant.zp);
            rate = exp(valid_score) / (exp(invalid_score) + exp(valid_score));
            valid_col[i * XMEDIA_SVP_LANE_MAX_COL_POINT + j] = rate > 0.5 ? 1 :0;
        }
    }

    // 车道线类型
    addr = (xmedia_u8 *)npu_model.output.tensor[4].addr; // (1,4,8)
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
        for (j = 0; j < XMEDIA_SVP_LANE_LABEL_NUM; j++) {

            xmedia_float invalid_score = dequantize(addr[i * XMEDIA_SVP_LANE_LABEL_NUM + j],
                npu_model.output.tensor[4].quant.scale,
                npu_model.output.tensor[4].quant.zp);
            
            xmedia_float lane_label_score = sigmoid(invalid_score);

            if (lane_label_score > 0.5) { 
                result->lane_label_result[i][j] = 1;
            }
        }
    }


    // 车道线序号
    xmedia_u8 r_l[2] = {1, 2};
    xmedia_u8 c_l[2] = {0, 3};
    xmedia_float tmp_row[XMEDIA_SVP_LANE_MAX_ROW_POINT][2];
    xmedia_float tmp_col[XMEDIA_SVP_LANE_MAX_COL_POINT][2];
    xmedia_s32 best_idx, left_idx, right_idx;
    xmedia_s32 valid_point = 0;

    xmedia_s32 row_anchors[XMEDIA_SVP_LANE_MAX_ROW_POINT] = { 130, 140, 150, 157, 160, 164, 167, 170, 173, 176,
                                                                180, 187, 195, 205, 215, 225, 235, 245, 255, 265,
                                                                275, 295, 315, 335, 355 };
    
    xmedia_s32 col_anchor[XMEDIA_SVP_LANE_MAX_COL_POINT] = { 10, 60, 110, 160, 210, 230, 250, 270, 290, 310,
                                                                330, 350, 370, 390, 410, 430, 480, 530, 580, 630 };

    // k最大值邻近点，i第几条车道线
    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
        valid_point = 0;
        addr = (xmedia_u8 *)npu_model.output.tensor[0].addr;
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_ROW_POINT; j++) {
            if (valid_row[r_l[i] * XMEDIA_SVP_LANE_MAX_ROW_POINT + j] == 1) {
                best_idx = max_idx_row[r_l[i] * XMEDIA_SVP_LANE_MAX_ROW_POINT + j];
                left_idx = STD_MAX(best_idx - SVP_LANE_LOCAL_WIDTH, 0);
                right_idx = STD_MIN(best_idx + SVP_LANE_LOCAL_WIDTH, (SVP_LANE_ROW_SCORE_NUM - 1));
                xmedia_float arr[right_idx - left_idx + 1];
                xmedia_float result_arr[right_idx - left_idx + 1];
                xmedia_float tmp_out = 0;
                for (k = left_idx; k <= right_idx; k++) {
                    arr[k - left_idx] = dequantize(
                        addr[k * XMEDIA_SVP_LANE_MAX_ROW_POINT * XMEDIA_SVP_LANE_MAX_NUM +
                        j * XMEDIA_SVP_LANE_MAX_NUM + r_l[i]],
                        npu_model.output.tensor[0].quant.scale,
                        npu_model.output.tensor[0].quant.zp);
                }
                softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);
                for (k = left_idx; k <= right_idx; k++) {
                    tmp_out += k * result_arr[k - left_idx];
                }

                // 0.44为anchor值
                tmp_row[valid_point][0] = (tmp_out + 0.5) / (SVP_LANE_ROW_SCORE_NUM - 1) * INPUT_DEFAULT_WIDE;
                tmp_row[valid_point][1] = row_anchors[j] * 1.0 / 360 * INPUT_DEFAULT_HIGH;
                valid_point++;
            }
        }
        if (valid_point > XMEDIA_SVP_LANE_MAX_ROW_POINT / 3) {
            result->lane_point_num[r_l[i]] = valid_point;
            for (k = 0; k < valid_point; k++) {
                result->row_result[i][k].x = tmp_row[k][0];
                result->row_result[i][k].y = tmp_row[k][1];
            }
        }
    }

    for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
        valid_point = 0;
        addr = (xmedia_u8 *)npu_model.output.tensor[1].addr;
        for (j = 0; j < XMEDIA_SVP_LANE_MAX_COL_POINT; j++) {
            if (valid_col[c_l[i] * XMEDIA_SVP_LANE_MAX_COL_POINT + j] == 1) {
                best_idx = max_idx_col[c_l[i] * XMEDIA_SVP_LANE_MAX_COL_POINT + j];
                left_idx = STD_MAX(best_idx - SVP_LANE_LOCAL_WIDTH, 0);
                right_idx = STD_MIN(best_idx + SVP_LANE_LOCAL_WIDTH, (SVP_LANE_COL_SCORE_NUM - 1));
                xmedia_float arr[right_idx - left_idx + 1];
                xmedia_float result_arr[right_idx - left_idx + 1];
                xmedia_float tmp_out = 0;
                for (k = left_idx; k <= right_idx; k++) {
                    arr[k - left_idx] = dequantize(
                        addr[k * XMEDIA_SVP_LANE_MAX_COL_POINT * XMEDIA_SVP_LANE_MAX_NUM +
                        j * XMEDIA_SVP_LANE_MAX_NUM + c_l[i]],
                        npu_model.output.tensor[1].quant.scale,
                        npu_model.output.tensor[1].quant.zp);
                }
                softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);
                for (k = left_idx; k <= right_idx; k++) {
                    tmp_out += k * result_arr[k - left_idx];
                }
                tmp_col[valid_point][0] = col_anchor[j] * 1.0 / 640 * INPUT_DEFAULT_WIDE;
                tmp_col[valid_point][1] = (tmp_out + 0.5) / (SVP_LANE_COL_SCORE_NUM - 1) * INPUT_DEFAULT_HIGH;
                valid_point++;
            }
        }
        if (valid_point > XMEDIA_SVP_LANE_MAX_COL_POINT / 4) {
            for (k = 0; k < valid_point; k++) {
                result->lane_point_num[c_l[i]] = valid_point;
                result->col_result[i][k].x = tmp_col[k][0];
                result->col_result[i][k].y = tmp_col[k][1];
            }
        }
    }

    return XMEDIA_SUCCESS;
}

// 数据过滤函数
static xmedia_s32 data_filter(xmedia_float *x, xmedia_float *y, xmedia_s32 n, xmedia_float *coeffs,
    xmedia_float **rediduals, xmedia_float *mean_residuals)
{
    *rediduals = (xmedia_float *)malloc(n * sizeof(xmedia_float));
    // CHECK_CALLOC_RETURN_ERROR(*rediduals);
    xmedia_float *fitted_y = (xmedia_float *)malloc(n * sizeof(xmedia_float));
    // CHECK_CALLOC_GOTO_ERROR(fitted_y, EXIT);

    *mean_residuals = 0;
    for (xmedia_s32 i = 0; i < n; i++) {
        fitted_y[i] = coeffs[2] * x[i] *x[i] + coeffs[1] * x[i] + coeffs[0];
        (*rediduals)[i] = fabsf(y[i] - fitted_y[i]);
        *mean_residuals += (*rediduals)[i];
    }
    *mean_residuals = *mean_residuals / n;
    CFREE(fitted_y);

    return XMEDIA_SUCCESS;

// EXIT:
//     CFREE(*rediduals);
//     return XMEDIA_FAILURE;
}

static xmedia_s32 polyfit(xmedia_float *x, xmedia_float *y, xmedia_s32 n, xmedia_float *coeffs)
{
    xmedia_float sum_x = 0, sum_x2 = 0, sum_x3 = 0, sum_x4 = 0;
    xmedia_float sum_y = 0, sum_xy = 0, sum_x2y = 0;

    for (xmedia_s32 i = 0; i < n; i++) {
        xmedia_float xi = x[i];
        sum_x += xi;
        sum_x2 += xi * xi;
        sum_x3 += xi * xi * xi;
        sum_x4 += xi * xi * xi * xi;
        sum_y += y[i];
        sum_xy += xi * y[i];
        sum_x2y += xi * xi * y[i];
    }

    xmedia_float A[XMEDIA_SVP_LANE_FIT_ORDER][XMEDIA_SVP_LANE_FIT_ORDER] = {
        {(xmedia_float)n, sum_x, sum_x2},
        {sum_x, sum_x2, sum_x3},
        {sum_x2, sum_x3, sum_x4}
    };
    xmedia_float B[XMEDIA_SVP_LANE_FIT_ORDER] = {sum_y, sum_xy, sum_x2y};

    // 高斯消元法解方程组
    for (xmedia_s32 k = 0; k < XMEDIA_SVP_LANE_FIT_ORDER; k++) {
        for (xmedia_s32 i = k + 1; i < XMEDIA_SVP_LANE_FIT_ORDER; i++) {
            xmedia_float factor = A[i][k] / A[k][k];
            for (xmedia_s32 j = k; j < XMEDIA_SVP_LANE_FIT_ORDER; j++)
                A[i][j] -= factor * A[k][j];
            B[i] -= factor * B[k];
        }
    }

    coeffs[2] = B[2] / A[2][2];                                               // x²系数
    coeffs[1] = (B[1] - A[1][2] * coeffs[2]) / A[1][1];                       // x系数
    coeffs[0] = (B[0] - A[0][1] * coeffs[1] - A[0][2] * coeffs[2]) / A[0][0]; // 常数项

    return XMEDIA_SUCCESS;
}

int abs(int num)
{
    return num < 0 ? -num : num;
}

static xmedia_cl_s32 malloc_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout)
{
    inout->tensor = (xmedia_cl_tensor*)malloc(sizeof(xmedia_cl_tensor) * inout->num);
    inout->current_batch = (xmedia_cl_u32*)malloc(sizeof(xmedia_cl_u32) * inout->num);
    inout->tensor_batch = (xmedia_cl_tensor_batch*)malloc(sizeof(xmedia_cl_tensor_batch) * inout->num);

    if (inout->tensor == NULL || inout->current_batch == NULL ||
        inout->tensor_batch == NULL) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    return XMEDIA_CL_SUCCESS;
}

static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout inout)
{
    if (inout.tensor != NULL) {
        free(inout.tensor);
    }
    if (inout.current_batch != NULL) {
        free(inout.current_batch);
    }
    if (inout.tensor_batch != NULL) {
        free(inout.tensor_batch);
    }
}

xmedia_s32 XMEDIA_API_SYS_MmzAlloc_Cached(xmedia_u64 *pu64PhyAddr,
                                          xmedia_void **ppVirAddr,
                                          const xmedia_char *strMmb,
                                          const xmedia_char *strZone,
                                          xmedia_u32 u32Len)
{
    *pu64PhyAddr = xmedia_mmz_alloc(strZone, strMmb, u32Len);
    if (*pu64PhyAddr == 0) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    *ppVirAddr = xmedia_mmz_map(*pu64PhyAddr, u32Len, XMEDIA_TRUE);
    if (*ppVirAddr == NULL) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    return XMEDIA_CL_SUCCESS;
}

xmedia_s32 XMEDIA_API_SYS_MmzFlushCache(xmedia_u64 u64PhyAddr,
                                        xmedia_void *pVirAddr,
                                        xmedia_u32 u32Size)
{
    return xmedia_mmz_flush_cache(u64PhyAddr, pVirAddr, u32Size);
}

xmedia_s32 XMEDIA_API_SYS_MmzFree(xmedia_u64 u64PhyAddr, xmedia_void *pVirAddr)
{
    xmedia_cl_s32 ret;

    ret = xmedia_mmz_unmap(pVirAddr);
    if (ret != XMEDIA_CL_SUCCESS) {
        return -1;
    }

    return xmedia_mmz_free(u64PhyAddr);
}

int main()
{
    void *buff[DEFAULT_INOUT_NUM] = { 0 };
    xmedia_cl_s8 name[64] = { 0 };
    xmedia_cl_u64 u64SrcPhyAddr[4] = { 0 };
    xmedia_char *nocache_buffer_start[4] = { 0 };
    xmedia_cl_s32 output_size[DEFAULT_INOUT_NUM] = { 0 };

    const xmedia_cl_s8 *model = "model/0429_label.bin";

    xmedia_cl_s32 i = 0, j, size = 0, ret, err;
    xmedia_cl_graph graph = XMEDIA_NULL;
    xmedia_cl_u32 num_devices = 0, input_num = 0, output_num = 0;
    xmedia_cl_tensor_info_inout input = { 0 }, output = { 0 };
    xmedia_cl_s32 err_code = 0;
    xmedia_cl_context context = XMEDIA_NULL;
    xmedia_cl_device_id *devices = XMEDIA_NULL;
    xmedia_cl_u32 worksize, weightsize, inputsize = 0, outputsize = 0;
    xmedia_float coeffs[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_FIT_ORDER] = {0};
    xmedia_float second_coeffs[XMEDIA_SVP_LANE_MAX_NUM][XMEDIA_SVP_LANE_FIT_ORDER] = {0};
    xmedia_s32 clean_count = 0;
    xmedia_float *rediduals = XMEDIA_NULL;
    xmedia_float mean_residuals = 0;

    xmedia_npu_model npu_model = { 0 };
    xmedia_s32 tmp_id;

    // 读取图片 画点 画线 画文字 保存图片的变量
    cv::Mat src, resize_src, dst;
    std::vector<cv::Mat> channels;
    cv::Mat dst_chw; 
    int8_t* chw_data = NULL;
    std::vector<cv::String> imagePaths;
    std::string original_path;
    size_t last_slash;
    std::string filename;
    std::string save_path;
    std::string result_dir = "result";
    mkdir(result_dir.c_str(), 0777);

    // 画点和线
    cv::Scalar point_color(0, 0, 255);     // 红色点
    cv::Scalar line_color(0, 255, 0);      // 绿色线
    cv::Scalar text_color(0, 0, 255);      // 文本颜色
    int point_radius = 3;                  // 点的半径
    int line_thickness = 2;                // 线的粗细
    char print_text[200];                  // 显示文本 

    //公共模块初始化
    ret = xmedia_sys_init(XMEDIA_NULL);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_sys_init err, errno %d\n", ret);
        return ret;
    }
    //运行时初始化
    ret = xmedia_cl_init();
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_init err, errno %d\n", ret);
        goto SYS_EXIT;
    }
    //第一次调用该接口获取设备数量
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, NULL, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        goto ERROR;
    }
    devices =
        (xmedia_cl_device_id *)calloc(num_devices, sizeof(xmedia_cl_device_id));
    if (devices == NULL) {
        printf("calloc err\n");
        ret = XMEDIA_CL_OUT_OF_HOST_MEMORY;
        goto ERROR;
    }
    //第二次调用该接口传递获取到的设备数量申请设备资源
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, devices, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        free(devices);
        xmedia_cl_uninit();
        return ret;
    }
    //创建资源管理的对象
    context = xmedia_cl_create_context(num_devices, devices, &err_code);
    if (err_code != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_create_context err, errno %d\n", ret);
        goto ERROR;
    }

    //从模型文件中查询work和weight的大小
    ret = xmedia_cl_graph_querysize_from_file(model, &worksize, &weightsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        printf("xmedia_cl_graph_querysize_from_file, errno %d\n", ret);
        goto ERROR;
    }
    if (worksize) {
        //根据查询到的大小申请work和weight的内存
        ret = XMEDIA_API_SYS_MmzAlloc_Cached(
            &u64SrcPhyAddr[0], (void **)(&nocache_buffer_start[0]),
            "npu_workspace", NULL, worksize);
        if (XMEDIA_CL_SUCCESS != ret) {
            goto ERROR;
        }
    } else {
        nocache_buffer_start[0] = NULL;
    }
    if (weightsize) {
        ret = XMEDIA_API_SYS_MmzAlloc_Cached(
            &u64SrcPhyAddr[1], (void **)(&nocache_buffer_start[1]),
            "npu_weight", NULL, weightsize);
        if (XMEDIA_CL_SUCCESS != ret) {
            goto ERROR;
        }
    } else {
        nocache_buffer_start[1] = NULL;
    }
    //加载解析模型文件，若是从文件中加载，则model为文件路径，若从内存中加载，则model为内存地址
    ret = xmedia_cl_graph_loadmodel_from_file_withmem(
        &context, model, nocache_buffer_start[0], worksize,
        nocache_buffer_start[1], weightsize, &graph);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_loadmodel err, errno %d\n", ret);
        goto ERROR;
    }

    //第一次调用该接口获取输入数量
    ret = xmedia_cl_graph_get_input(graph, input_num, &input);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_input, errno %d\n", ret);
        goto ERROR;
    }
    if (input.num > DEFAULT_INOUT_NUM) {
        printf("model input num is greater than default value!\n");
        goto ERROR;
    }
    //根据输入数量申请内存
    malloc_inout_tensor_mem(&input);
    input_num = input.num;
    //第二次调用该接口获取输入信息
    ret = xmedia_cl_graph_get_input(graph, input_num, &input);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_input, errno %d\n", ret);
        goto ERROR;
    }
    for(unsigned int tmp_num=0; tmp_num<input_num; tmp_num++)
    {
        printf("input tensor %u:\n", tmp_num);
        printf("\t num: %u\n", input.num);
        printf("\t tensor_id: %u\n", input.tensor[tmp_num].tensor_id);
        printf("\t name: %s\n", input.tensor[tmp_num].name);
        printf("\t size: %u\n", input.tensor[tmp_num].size);
        printf("\t shape: ndims %u[%u,%u,%u,%u], type %u\n", input.tensor[tmp_num].shape.ndims, input.tensor[tmp_num].shape.dims[0], input.tensor[tmp_num].shape.dims[1], input.tensor[tmp_num].shape.dims[2], input.tensor[tmp_num].shape.dims[3], input.tensor[tmp_num].shape.type);
    }

    //第一次调用该接口获取输出数量
    ret = xmedia_cl_graph_get_output(graph, output_num, &output);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_output, errno %d\n", ret);
        goto ERROR;
    }
    if (output.num > DEFAULT_INOUT_NUM) {
        printf("model output num is greater than default value!\n");
        goto ERROR;
    }
    //根据输出数量申请内存
    malloc_inout_tensor_mem(&output);
    output_num = output.num;
    //第二次调用该接口获取输出信息
    ret = xmedia_cl_graph_get_output(graph, output_num, &output);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_graph_get_output, errno %d\n", ret);
        goto ERROR;
    }

    for(unsigned int tmp_num=0; tmp_num<output_num; tmp_num++)
    {
        printf("output tensor %u:\n", tmp_num);
        printf("\t num: %u\n", output.num);
        printf("\t tensor_id: %u\n", output.tensor[tmp_num].tensor_id);
        printf("\t name: %s\n", output.tensor[tmp_num].name);
        printf("\t size: %u\n", output.tensor[tmp_num].size);
        printf("\t shape: ndims %u[%u,%u,%u,%u], type %u\n", output.tensor[tmp_num].shape.ndims, output.tensor[tmp_num].shape.dims[0], output.tensor[tmp_num].shape.dims[1], output.tensor[tmp_num].shape.dims[2], output.tensor[tmp_num].shape.dims[3], output.tensor[tmp_num].shape.type);
    }

    //计算输入的大小并申请内存
    for (i = 0; i < (int)input.num; i++) {
        size = input.tensor[i].size;
        inputsize += ALIGN_FUNC(size, ALIGN_BYTE);
    }

    ret = XMEDIA_API_SYS_MmzAlloc_Cached(&u64SrcPhyAddr[2],
                                         (void **)(&nocache_buffer_start[2]),
                                         "npu_input", NULL, inputsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        goto ERROR;
    }

    //计算输出的大小并申请内存
    for (i = 0; i < (int)output.num; i++) {
        output_size[i] = output.tensor[i].size;
        outputsize += ALIGN_FUNC(output_size[i], ALIGN_BYTE);
    }
    ret = XMEDIA_API_SYS_MmzAlloc_Cached(&u64SrcPhyAddr[3],
                                         (void **)(&nocache_buffer_start[3]),
                                         "npu_output", NULL, outputsize);
    if (XMEDIA_CL_SUCCESS != ret) {
        goto ERROR;
    }

    cv::glob("data/*.jpg", imagePaths);
    if (imagePaths.empty()) {
        printf("No images found in data directory!\n");
        goto ERROR;
    }
    printf("Found %zu images to process\n", imagePaths.size());

    // 添加：遍历所有图片
    for (size_t imgIdx = 0; imgIdx < imagePaths.size(); imgIdx++) {
        printf("Processing image %zu/%zu: %s\n", imgIdx + 1, imagePaths.size(), imagePaths[imgIdx].c_str());
        imgIdx = 1;
        // 开始计时
        struct timeval t_start, t_end;
        gettimeofday(&t_start, NULL);
        
        src = cv::imread(imagePaths[imgIdx]);
        if (src.empty()) {
            printf("read image failed: %s\n", imagePaths[imgIdx].c_str());
            continue;
        }
        
        cv::resize(src, resize_src, cv::Size(640, 360));

        // 2. 裁剪成 640x288 (从顶部裁剪掉72像素，保留底部)
        dst = resize_src(cv::Rect(0, 72, 640, 288)).clone(); 

        cv::cvtColor(dst, dst, cv::COLOR_BGR2RGB);
        
        cv::split(dst, channels); // 拆分为3个单通道图像

        dst_chw.create(3, dst.rows * dst.cols, CV_8S);
        chw_data = dst_chw.ptr<int8_t>();

        // 重新排列数据：CHW格式
        for (int c = 0; c < 3; ++c) {
            const uint8_t* channel_data = channels[c].ptr<uint8_t>();
            for (int i = 0; i < dst.rows * dst.cols; ++i) {
                chw_data[c * dst.rows * dst.cols + i] = static_cast<int8_t>(channel_data[i]);
            }
        }

        //设置输入，把输入golden数据拷贝到输入地址,每个输入必须设置一次
        for (i = 0; i < (int)input.num; i++) {
            if (i > 0) {
                input.tensor[i].addr = (char*)input.tensor[i - 1].addr + ALIGN_FUNC(size, ALIGN_BYTE);
            } else {
                input.tensor[i].addr = nocache_buffer_start[2];
            }
            size = input.tensor[i].size;

            memset(input.tensor[i].addr, 0,size); //清0防止运行拷贝模式对非拷贝模式的影响

            memset(name, 0, sizeof(name));

            memcpy(input.tensor[i].addr, dst_chw.data, size);

            printf("input.tensor[%d].addr = %p input size = 0x%x\n", i,
                   input.tensor[i].addr, size);
        }

        //把输出的golden数据拷贝到内存
        for (i = 0; i < (int)output.num; i++) {
            if (i > 0) {
                output.tensor[i].addr = (char*)output.tensor[i - 1].addr + ALIGN_FUNC(output_size[i - 1], ALIGN_BYTE);
            } else {
                output.tensor[i].addr = nocache_buffer_start[3];
            }

            memset(name, 0, sizeof(name));

            output_size[i] = output.tensor[i].size;

            memset(output.tensor[i].addr, 0, output_size[i]);

            printf("output.tensor[%d].addr = %p output size = 0x%x\n", i,
                   output.tensor[i].addr, output_size[i]);
        }

        //在xmm2下，用户需要申请输入地址，输出地址可以动态改变，把输入与输出设置为推理的输入、输出
        ret = xmedia_cl_graph_set_inout(graph, &input, &output);
        if (ret != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_set_inout, errno %d\n", ret);
            goto ERROR_LOOP;
        }

        npu_model.graph = graph;
        npu_model.devices = devices;
        npu_model.context = context;
        npu_model.output_size = output_size;
        npu_model.output = output;

        xmedia_svp_adas_result adas_result;

        // 执行推理
        ret = xmedia_cl_graph_process(graph);
        if (ret != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_process err, errno %d\n", ret);
            goto ERROR_LOOP;
        }

        memset(&adas_result, 0, sizeof(adas_result));
        ret = adas_lane_post_process(npu_model, &adas_result);

        // 后处理优化：优化点 去掉异常点
        // 中间两车道
        for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
            tmp_id = i + 1;
            if (adas_result.lane_point_num[tmp_id] <= 0) continue;

            xmedia_float x_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};
            xmedia_float y_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};
            for (j = 0; j < adas_result.lane_point_num[tmp_id]; j++) {
                x_tmp[j] = adas_result.row_result[i][j].y;
                y_tmp[j] = adas_result.row_result[i][j].x;
            }

            ret = polyfit(x_tmp, y_tmp, adas_result.lane_point_num[tmp_id], coeffs[tmp_id]);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "polyfit fail! \n");

            clean_count = 0;
            ret = data_filter(x_tmp, y_tmp, adas_result.lane_point_num[tmp_id], coeffs[tmp_id], &rediduals, &mean_residuals);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "data_filter fail! \n");

            for (j = 0; j < adas_result.lane_point_num[tmp_id]; j++) {
                if (rediduals[j] <= mean_residuals * 3) {
                    x_tmp[clean_count] = x_tmp[j];
                    y_tmp[clean_count] = y_tmp[j];
                    clean_count++;
                }
            }
            CFREE(rediduals);

            ret = polyfit(x_tmp, y_tmp, clean_count, second_coeffs[tmp_id]);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "polyfit fail! \n");

            ret = data_filter(x_tmp, y_tmp, clean_count, second_coeffs[tmp_id], &rediduals, &mean_residuals);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "data_filter fail! \n");

            if (mean_residuals > SVP_FIT_MAX_RESIDUALS || clean_count < SVP_FIT_MIN_NUM) {
                continue;
            }

            for (j = 0; j < clean_count; j++) {
                adas_result.row_fitted_result[i][j].y = STD_MIN(STD_MAX(x_tmp[j], 0), INPUT_DEFAULT_HIGH);
                adas_result.row_fitted_result[i][j].x =
                    STD_MIN(STD_MAX(second_coeffs[tmp_id][2] * x_tmp[j] * x_tmp[j] +
                    second_coeffs[tmp_id][1] * x_tmp[j] + second_coeffs[tmp_id][0], 0),
                    INPUT_DEFAULT_WIDE);
            }
            adas_result.lane_fitted_point_num[tmp_id] = clean_count;

            CFREE(rediduals);
        }

        for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
            tmp_id = (i == 0) ? 0 :3;
            if (adas_result.lane_point_num[tmp_id] <= 0) continue;

            xmedia_float x_tmp[XMEDIA_SVP_LANE_MAX_COL_POINT] = {0};
            xmedia_float y_tmp[XMEDIA_SVP_LANE_MAX_COL_POINT] = {0};
            for (j = 0; j < adas_result.lane_point_num[tmp_id]; j++) {
                x_tmp[j] = adas_result.col_result[i][j].y;
                y_tmp[j] = adas_result.col_result[i][j].x;
            }

            ret = polyfit(x_tmp, y_tmp, adas_result.lane_point_num[tmp_id], coeffs[tmp_id]);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "polyfit fail! \n");

            clean_count = 0;
            ret = data_filter(x_tmp, y_tmp, adas_result.lane_point_num[tmp_id], coeffs[tmp_id], &rediduals, &mean_residuals);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "data_filter fail! \n");

            for (j = 0; j < adas_result.lane_point_num[tmp_id]; j++) {
                if (rediduals[j] <= mean_residuals * 3) {
                    x_tmp[clean_count] = x_tmp[j];
                    y_tmp[clean_count] = y_tmp[j];
                    clean_count++;
                }
            }
            CFREE(rediduals);

            ret = polyfit(x_tmp, y_tmp, clean_count, second_coeffs[tmp_id]);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "polyfit fail! \n");

            ret = data_filter(x_tmp, y_tmp, clean_count, second_coeffs[tmp_id], &rediduals, &mean_residuals);
            // CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "data_filter fail! \n");

            if (mean_residuals > SVP_FIT_MAX_RESIDUALS || clean_count < SVP_FIT_MIN_NUM) {
                continue;
            }

            for (j = 0; j < clean_count; j++) {
                adas_result.col_fitted_result[i][j].y = STD_MIN(STD_MAX(x_tmp[j], 0), INPUT_DEFAULT_HIGH);
                adas_result.col_fitted_result[i][j].x =
                    STD_MIN(STD_MAX(second_coeffs[tmp_id][2] * x_tmp[j] * x_tmp[j] +
                    second_coeffs[tmp_id][1] * x_tmp[j] + second_coeffs[tmp_id][0], 0),
                    INPUT_DEFAULT_WIDE);
            }
            adas_result.lane_fitted_point_num[tmp_id] = clean_count;

            CFREE(rediduals);
        }

        // 结束计时
        gettimeofday(&t_end, NULL);
        printf("xmedia_cl_graph_process timeval = [%ld]ms\n",((t_end.tv_sec - t_start.tv_sec) * 1000) + (t_end.tv_usec - t_start.tv_usec) / 1000);

        // 画点，画线，写车道线类型 
        for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
            tmp_id = i + 1;
            printf("lane %d point num: %d\n", tmp_id, adas_result.lane_fitted_point_num[tmp_id]);
            if (adas_result.lane_fitted_point_num[tmp_id] <= 0) continue;

            xmedia_float x_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};
            xmedia_float y_tmp[XMEDIA_SVP_LANE_MAX_ROW_POINT] = {0};
            // 画点
            for (j = 0; j < adas_result.lane_fitted_point_num[tmp_id]; j++) {
                x_tmp[j] = adas_result.row_fitted_result[i][j].x;
                y_tmp[j] = adas_result.row_fitted_result[i][j].y;

                cv::Point2f point(x_tmp[j], y_tmp[j]);
                cv::circle(src, point, point_radius, point_color, -1);
            }
            
            // 画线
            for (int j = 0; j < adas_result.lane_fitted_point_num[tmp_id] - 1; j++) {
                cv::Point2f start_point(x_tmp[j], y_tmp[j]);
                cv::Point2f end_point(x_tmp[j+1], y_tmp[j+1]);
                cv::line(src, start_point, end_point, line_color, line_thickness);
            }
        }

        for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM / 2; i++) {
            tmp_id = (i == 0) ? 0 :3;
            printf("lane %d point num: %d\n", tmp_id, adas_result.lane_fitted_point_num[tmp_id]);
            if (adas_result.lane_fitted_point_num[tmp_id] <= 0) continue;

            xmedia_float x_tmp[XMEDIA_SVP_LANE_MAX_COL_POINT] = {0};
            xmedia_float y_tmp[XMEDIA_SVP_LANE_MAX_COL_POINT] = {0};
            // 画点
            for (j = 0; j < adas_result.lane_fitted_point_num[tmp_id]; j++) {
                x_tmp[j] = adas_result.col_fitted_result[i][j].x;
                y_tmp[j] = adas_result.col_fitted_result[i][j].y;

                cv::Point2f point(x_tmp[j], y_tmp[j]);
                cv::circle(src, point, point_radius, point_color, -1);
            }
            
            // 画线
            for (int j = 0; j < adas_result.lane_fitted_point_num[tmp_id] - 1; j++) {
                cv::Point2f start_point(x_tmp[j], y_tmp[j]);
                cv::Point2f end_point(x_tmp[j+1], y_tmp[j+1]);
                cv::line(src, start_point, end_point, line_color, line_thickness);
            }
        }

        // 在画面左上角写车道线类型
        for (i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
            // 重置文本内容
            snprintf(print_text, sizeof(print_text), "lane label %d:", i);

            for (j = 0; j < XMEDIA_SVP_LANE_LABEL_NUM; j++) {
                if (adas_result.lane_label_result[i][j]){
                    char temp_text[50];
                    snprintf(temp_text, sizeof(temp_text), " %s", LANE_LABEL[j]);
                    strncat(print_text, temp_text, sizeof(print_text) - strlen(print_text) - 1);
                }
            }
            cv::putText(src, print_text, cv::Point(20, 40 + i * 60), cv::FONT_HERSHEY_SIMPLEX, 1.5, text_color, 2);
        }

        // 从原始路径中提取文件名
        original_path = imagePaths[imgIdx];
        last_slash = original_path.find_last_of("/\\");
        filename = (last_slash != std::string::npos) ? 
                            original_path.substr(last_slash + 1) : 
                            original_path;

        // 构建保存路径
        save_path = result_dir + "/" + filename;

        // 保存处理后的图片
        if (cv::imwrite(save_path, src)) {
            printf("Successfully saved result to: %s\n", save_path.c_str());
        } else {
            printf("Failed to save result to: %s\n", save_path.c_str());
        }

        // 释放OpenCV Mat资源
        src.release();
        resize_src.release();
        dst.release();
        for (auto& channel : channels) {
            channel.release();
        }
        dst_chw.release();
        channels.clear();

ERROR_LOOP:
    // 释放OpenCV Mat资源
    src.release();
    resize_src.release();
    dst.release();
    for (auto& channel : channels) {
        channel.release();
    }
    dst_chw.release();
    channels.clear();

    continue;
    }

ERROR:
    //释放资源
    free_inout_tensor_mem(input);
    free_inout_tensor_mem(output);
    for (i = 0; i < 4; i++) {
        if (nocache_buffer_start[i] != NULL) {
            XMEDIA_API_SYS_MmzFree(u64SrcPhyAddr[i], nocache_buffer_start[i]);
        }
    }
    for (i = 0; i < (int)output.num; i++) {
        if (buff[i] != NULL) {
            free(buff[i]);
        }
    }
    if (graph != NULL) {
        err = xmedia_cl_graph_unload(graph);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_unload err, errno %d\n", err);
            return err;
        }
    }
    if (context != NULL) {
        err = xmedia_cl_release_context(context);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_context err, errno %d\n", err);
            return err;
        }
    }
    if (devices != NULL) {
        err = xmedia_cl_release_device_ids(devices, &num_devices);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_device_ids err, errno %d\n", err);
            return err;
        }
        free(devices);
    }

    err = xmedia_cl_uninit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_uninit err, errno %d\n", err);
        return err;
    }
SYS_EXIT:
    err = xmedia_sys_exit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_sys_exit err, errno %d\n", err);
        return err;
    }

    return ret;
}
