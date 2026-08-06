#include "svp_comm.h"
#include "svp_bytetracker.h"
#include "svp_deepsort.h"

static xmedia_float chi2inv95[9] = {3.8415, 5.9915, 7.8147, 9.4877, 11.070, 12.592, 14.067, 15.507, 16.919};

xmedia_s32 deepsort_init(xmedia_svp_deepsort_context *deepsort_context, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    // deepsort默认属性参数设置
    deepsort_context->deepsort_attr.enable = XMEDIA_TRUE;
    deepsort_context->deepsort_attr.iou2feature = 3;
    deepsort_context->deepsort_attr.min_feature_distance = 0.1;
    deepsort_context->deepsort_attr.max_feature_distance = 0.28;
    deepsort_context->deepsort_attr.max_iou_distance = 0.5;
    deepsort_context->deepsort_attr.max_age = 300;

    // 后续修改 ds_model_width/height 还没有赋值
    deepsort_context->deepsort_model_width = DS_MODEL_INPUT_WIDTH;
    deepsort_context->deepsort_model_height = DS_MODEL_INPUT_HIGH;
    deepsort_context->input_ds_model_img.width = deepsort_context->deepsort_model_width;
    deepsort_context->input_ds_model_img.hight = deepsort_context->deepsort_model_height;
    deepsort_context->track_num = 0;
    deepsort_context->track_id_idx = 0;
    memset(deepsort_context->track_id_arry, 0, sizeof(xmedia_bool) * XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);

    ret = npu_load_model(model, &deepsort_context->npu_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort model load failed\n");
        return XMEDIA_FAILURE;
    }

    *(deepsort_context->npu_model.user_count) = *(deepsort_context->npu_model.user_count) + 1;
    SVP_TRACE(MODULE_DBG_DEBUG, "deepsort model init, user_count:%d\n", *(deepsort_context->npu_model.user_count));
    return XMEDIA_SUCCESS;
}

xmedia_s32 deepsort_deinit(xmedia_svp_deepsort_context *deepsort_context)
{
    for (xmedia_s32 i = 0; i < deepsort_context->track_num; i++) {
        CFREE(deepsort_context->tracks[i]);
    }

    if (*(deepsort_context->npu_model.user_count) == 1) {
        *(deepsort_context->npu_model.user_count) = *(deepsort_context->npu_model.user_count) - 1;
        return npu_unload_model(&deepsort_context->npu_model);
    }

    *(deepsort_context->npu_model.user_count) = *(deepsort_context->npu_model.user_count) - 1;
    SVP_TRACE(MODULE_DBG_DEBUG, "deepsort model deinit, user_count: %d\n", *(deepsort_context->npu_model.user_count));

    return XMEDIA_SUCCESS;
}

xmedia_void deepsort_get_model_result(xmedia_npu_model* npu_model, xmedia_float *vector)
{
    xmedia_s32 i;
    xmedia_u8 *addr;
    xmedia_float tmp = 0.0f;

    addr = (xmedia_u8 *)npu_model->output.tensor[0].addr;
    for (i = 0; i < DS_MODEL_FEATURE_NUM; i++) {
        vector[i] = dequantize(addr[i], npu_model->output.tensor[0].quant.scale, npu_model->output.tensor[0].quant.zp);
        tmp += (vector[i] * vector[i]);
    }

    tmp = (xmedia_float)sqrt((xmedia_float)tmp);
    for (i = 0; i < DS_MODEL_FEATURE_NUM; i++) {
        vector[i] /= tmp;
    }

}

xmedia_s32 deepsort_get_person_features(xmedia_svp_deepsort_context *deepsort_context,
    xmedia_svp_detect_result_info *detect_targets, const xmedia_svp_input_image *input_img,
    deepsort_cur_features *cur_features)
{
    xmedia_u32 i;
    xmedia_s32 ret;
    xmedia_void *input_data;
    xmedia_float w_ratio, h_ratio;
    xmedia_s32 c_x1, c_y1, c_x2, c_y2;
    svp_cv_image input_crop_img, output_crop_img;

    input_data = (xmedia_void *)xmedia_mmz_map(input_img->frame->frame.addr.y_phy_addr,
        (input_img->frame->frame.stride.y_stride) * (input_img->frame->frame.height) * 3 / 2, XMEDIA_FALSE);
    if (input_data == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "deepsort_get_person_features input data mmap failed\n");
        return XMEDIA_FAILURE;
    }

    input_crop_img.img_buffer[0] = (xmedia_char *)input_data;
    input_crop_img.img_buffer[1] =
        (xmedia_char *)input_data + (input_img->frame->frame.width * input_img->frame->frame.height);
    input_crop_img.width = input_img->frame->frame.width;
    input_crop_img.hight = input_img->frame->frame.height;

    //w_ratio = input_img->frame->frame.width / deepsort_context->detect_model_width;
    //h_ratio = input_img->frame->frame.height / deepsort_context->detect_model_height;
    w_ratio = 1;
    h_ratio = 1;

    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "input_ds_model_img", &deepsort_context->input_ds_model_img_phy,
                                (xmedia_void **)&(deepsort_context->input_ds_model_img.img_buffer[0]),
                                deepsort_context->deepsort_model_width *
                                deepsort_context->deepsort_model_height * 3 / 2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input_ds_model_img svp_mmz_alloc_and_map failed! \n");
        goto EXIT_GET_PERSON_FEATURES;
    }

    deepsort_context->input_ds_model_img.img_buffer[1] =
                                deepsort_context->input_ds_model_img.img_buffer[0] +
                                deepsort_context->deepsort_model_width *
                                deepsort_context->deepsort_model_height;

    for (i = 0, cur_features->detection_num = 0; i < detect_targets->target_num; i++) {
        if ((detect_targets->targets[i].rect.x2 - detect_targets->targets[i].rect.x1) < VGS_LIMIT_MIN_INIMG_W ||
            (detect_targets->targets[i].rect.y2 - detect_targets->targets[i].rect.y1) < VGS_LIMIT_MIN_INIMG_H) {
            continue;
        }
        // cropping requires 2-byte alignment
        c_x1 = (xmedia_s32) round(detect_targets->targets[i].rect.x1 * w_ratio / 2) * 2;
        c_y1 = (xmedia_s32) round(detect_targets->targets[i].rect.y1 * h_ratio / 2) * 2;
        c_x2 = (xmedia_s32) round(detect_targets->targets[i].rect.x2 * w_ratio / 2) * 2;
        c_y2 = (xmedia_s32) round(detect_targets->targets[i].rect.y2 * h_ratio / 2) * 2;

        output_crop_img.img_buffer[0] = (xmedia_char *)calloc(1, (c_x2 - c_x1) * (c_y2 - c_y1) * 3 / 2);
        CHECK_CALLOC_GOTO_ERROR(output_crop_img.img_buffer[0], EXIT_GET_PERSON_FEATURES);
        output_crop_img.img_buffer[1] = output_crop_img.img_buffer[0] + ((c_x2 - c_x1) * (c_y2 - c_y1));

        ret = svp_img_crop(&input_crop_img, &output_crop_img, c_x1, c_y1, c_x2, c_y2);
        if (ret != XMEDIA_SUCCESS) {
            CFREE(output_crop_img.img_buffer[0]);
            SVP_TRACE(MODULE_DBG_NOTICE, "ai_img_crop failed! \n");
            goto EXIT_GET_PERSON_FEATURES;
        }
#if 0
        xmedia_s32 c_w, c_h;
        xmedia_u32 pad_top, pad_left;
        c_w = c_x2 - c_x1;
        c_h = c_y2 - c_y1;

        if ((c_w == deepsort_context->deepsort_model_width) && (c_h == deepsort_context->deepsort_model_height)) {
        // direct send npu，no need to resize/padding
            memcpy(deepsort_context->input_ds_model_img.img_buffer[0], output_crop_img.img_buffer[0],
                    deepsort_context->deepsort_model_width * deepsort_context->deepsort_model_height * 3 / 2);
        } else if (((c_w == deepsort_context->deepsort_model_width) &&
            (c_h < deepsort_context->deepsort_model_height)) || ((c_h == deepsort_context->deepsort_model_height) &&
            (c_w < deepsort_context->deepsort_model_width))) {
        //only padding
            pad_left  = ((deepsort_context->input_ds_model_img.width - output_crop_img.width) / 2 + 1) / 2 * 2;
            pad_top   = ((deepsort_context->input_ds_model_img.hight - output_crop_img.hight) / 2 + 1) / 2 * 2;
            ret = ai_img_padding(&output_crop_img, &deepsort_context->input_ds_model_img, pad_top, 0, pad_left, 0);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "ai_img_padding failed! \n");
                return XMEDIA_FAILURE;
            }
        } else {
        // first resize,then padding
            xmedia_cv_image output_resize_buf;
            xmedia_u32 resize_width; /* 缩放后宽度 */
            xmedia_u32 resize_hight; /* 缩放后长度 */
            xmedia_float resize_ratio_w = (xmedia_float)c_w / (xmedia_float)deepsort_context->deepsort_model_width;
            xmedia_float resize_ratio_h = (xmedia_float)c_h / (xmedia_float)deepsort_context->deepsort_model_height;
            resize_width = (resize_ratio_w >= resize_ratio_h) ? out_width : in_width / resize_ratio_h;
            resize_hight = (resize_ratio_w >= resize_ratio_h) ? in_hight / resize_ratio_w : out_hight;
            output_resize_buf.width = (resize_width + 1) / 2 * 2;
            output_resize_buf.hight = (resize_hight + 1) / 2 * 2;
            // 考虑是否提前申请 mallc 大小:128x128
            output_resize_buf.img_buffer[0] = (char *)malloc(output_resize_buf.width * output_resize_buf.hight * 3 / 2);
            if (NULL == output_resize_buf.img_buffer[0]) {
                printf("output_resize_buf malloc memory failed! \n");
                return XMEDIA_FAILURE;
            }
            output_resize_buf.img_buffer[1] =
                output_resize_buf.img_buffer[0] + output_resize_buf.width * output_resize_buf.hight;

            ret = ai_img_resize(&output_crop_img, &output_resize_buf);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "ai_img_resize fail\n");
                return XMEDIA_FAILURE;
            }

            // 缩放时按长边比率缩，故缩后图像一定有一边小于或等于输出图像边长
            pad_left  = ((deepsort_context->input_ds_model_img.width - output_resize_buf.width) / 2 + 1) / 2 * 2;
            pad_top   = ((deepsort_context->input_ds_model_img.hight - output_resize_buf.hight) / 2 + 1) / 2 * 2;
            ret = ai_img_padding(&output_resize_buf, &deepsort_context->input_ds_model_img, 0, bottom, 0, right);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "ai_img_padding failed! \n");
                return XMEDIA_FAILURE;
            }
            free(output_resize_buf.img_buffer[0]);
            output_resize_buf.img_buffer[0] = NULL;
        }
#else
        ret = svp_img_resize(&output_crop_img, &deepsort_context->input_ds_model_img);
        if (ret != XMEDIA_SUCCESS) {
            CFREE(output_crop_img.img_buffer[0]);
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_img_resize fail\n");
            goto EXIT_GET_PERSON_FEATURES;
        }

#endif

        CFREE(output_crop_img.img_buffer[0]);
        output_crop_img.img_buffer[0] = XMEDIA_NULL;

        ret = npu_run_model(&deepsort_context->npu_model, deepsort_context->input_ds_model_img_phy);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_img_resize fail\n");
            goto EXIT_GET_PERSON_FEATURES;
        }
        (xmedia_void)deepsort_get_model_result(&deepsort_context->npu_model,
            cur_features->vector[cur_features->detection_num]);
        cur_features->rect[cur_features->detection_num] = detect_targets->targets[i].rect;
        cur_features->detection_num++;
    }

    if (input_data != XMEDIA_NULL) {
        ret = xmedia_mmz_unmap(input_data);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "data unmap fail\n");
        }
    }

    if (deepsort_context->input_ds_model_img.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(deepsort_context->input_ds_model_img_phy,
            deepsort_context->input_ds_model_img.img_buffer[0]);
        deepsort_context->input_ds_model_img.img_buffer[1] = XMEDIA_NULL;
    }
    return XMEDIA_SUCCESS;

EXIT_GET_PERSON_FEATURES:
    if (input_data != XMEDIA_NULL) {
        ret = xmedia_mmz_unmap(input_data);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "data unmap fail\n");
        }
    }

    if (deepsort_context->input_ds_model_img.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(deepsort_context->input_ds_model_img_phy,
            deepsort_context->input_ds_model_img.img_buffer[0]);
        deepsort_context->input_ds_model_img.img_buffer[1] = XMEDIA_NULL;
    }
    return XMEDIA_FAILURE;
}

xmedia_s32 get_tracker_id(xmedia_svp_deepsort_context *deepsort_context)
{
    xmedia_u32 i;
    xmedia_s32 idx = deepsort_context->track_id_idx;

    for (i = 0; i < XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT; i++) {
        idx++;
        idx %= XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT;
        if (deepsort_context->track_id_arry[idx] == XMEDIA_FALSE) {
            deepsort_context->track_id_arry[idx] = XMEDIA_TRUE;
            deepsort_context->track_id_idx = idx;
            return idx;
        }
    }
    SVP_TRACE(MODULE_DBG_ERR, "no idle IDs! \n");
    return -1;
}

static xmedia_s32 kalman_compute_motion_nov(deepsort_kalman_measure measure,
    deepsort_kalman_filter* kalman_filter)
{
    xmedia_u32 i;

    if (kalman_filter == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    memset(kalman_filter->Q, 0, sizeof(kalman_filter->Q));
    kalman_filter->Q[0][0] = SVP_STD_POSITION * measure.h;
    kalman_filter->Q[1][1] = SVP_STD_POSITION * measure.h;
    kalman_filter->Q[2][2] = 1e-2;
    kalman_filter->Q[3][3] = SVP_STD_POSITION * measure.h;
    kalman_filter->Q[4][4] = SVP_STD_VELOCITY * measure.h;
    kalman_filter->Q[5][5] = SVP_STD_VELOCITY * measure.h;
    kalman_filter->Q[6][6] = 1e-5;
    kalman_filter->Q[7][7] = SVP_STD_VELOCITY * measure.h;

    for (i = 0; i < 8; i++) {
        kalman_filter->Q[i][i] *= kalman_filter->Q[i][i];
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_matrix_inverse_dim4(xmedia_float matrix[4][4], xmedia_float matrix_inverse[4][4])
{
    xmedia_float det = 0; // 行列式
    xmedia_float adjoint_matrix[4][4];
    xmedia_u32 i, j;

    // 求矩阵行列式
    for (i = 0; i < 4; i++) {
        det += (matrix[0][i] * (matrix[1][(i+1)%4] * matrix[2][(i+2)%4] * matrix[3][(i+3)%4]
                - matrix[1][(i+3)%4] * matrix[2][(i+2)%4] * matrix[3][(i+1)%4]));
    }

    if (det == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "singular matrix\n");
        return XMEDIA_FAILURE;
    }

    // 求伴随矩阵
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            adjoint_matrix[i][j] = (matrix[(i+1)%4][(j+1)%4] * matrix[(i+2)%4][(j+2)%4] * matrix[(i+3)%4][(j+3)%4])
                                    - (matrix[(i+1)%4][(j+3)%4] * matrix[(i+2)%4][(j+2)%4] * matrix[(i+3)%4][(j+1)%4]);
        }
    }

    // 矩阵求逆
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            matrix_inverse[i][j] = adjoint_matrix[j][i] / det;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_matrix_add(xmedia_float* matrix1, xmedia_float* matrix2, xmedia_float* matrix3,
    xmedia_u32 row, xmedia_u32 col)
{
    xmedia_u32 i;
    xmedia_u32 size = row * col;

    if (matrix1 == XMEDIA_NULL || matrix2 == XMEDIA_NULL || matrix3 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    if (row == XMEDIA_NULL || col == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "wrong matrix dim\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < size; i++) {
        *(matrix3 + i) = *(matrix1 + i) + *(matrix2 + i);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_matrix_subtract(xmedia_float* matrix1, xmedia_float* matrix2, xmedia_float* matrix3,
    xmedia_u32 row, xmedia_u32 col)
{
    xmedia_u32 i;
    xmedia_u32 size = row * col;

    if (matrix1 == XMEDIA_NULL || matrix2 == XMEDIA_NULL || matrix3 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    if (row == XMEDIA_NULL || col == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "wrong matrix dim\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < size; i++) {
        *(matrix3 + i) = *(matrix1 + i) - *(matrix2 + i);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_matrix_transpose(xmedia_float* matrix, xmedia_float* matrix_transpose,
    xmedia_u32 row, xmedia_u32 col)
{
    xmedia_u32 i, j;

    if (matrix == XMEDIA_NULL || matrix_transpose == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    if (row == XMEDIA_NULL || col == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "wrong matrix dim\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < row; i++) {
        for (j = 0; j < col; j++) {
            *(matrix_transpose + j * row + i) = *(matrix + i * col + j);
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_matrix_mul(xmedia_float* matrix1, xmedia_float* matrix2, xmedia_float* matrix3,
    xmedia_u32 row1, xmedia_u32 row2, xmedia_u32 col1, xmedia_u32 col2)
{
    xmedia_u32 i;//行
    xmedia_u32 j;//列
    xmedia_u32 k;//行列中，第k个元素相乘

    if (matrix1 == XMEDIA_NULL || matrix2 == XMEDIA_NULL || matrix3 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    if (col1 != row2 || row1 == XMEDIA_NULL || row2 == XMEDIA_NULL || col1 == XMEDIA_NULL || col2 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "wrong matrix dim\n");
        return XMEDIA_FAILURE;
    }

    memset(matrix3, 0, row1 * col2 * sizeof(xmedia_float));

    for (i = 0; i < row1; i++) {
        for (j = 0; j < col2; j++) {
            for (k = 0; k < col1; k++) {
                if (fabs(*(matrix1 + i * col1 + k)) < SVP_EPSILON || fabs(*(matrix2 + k * col2 + j)) < SVP_EPSILON) {
                    continue;
                } else {
                    *(matrix3 + i * col2 + j) += *(matrix1 + i * col1 + k) * *(matrix2 + k * col2 + j);
                }
            }
        }
    }
    return XMEDIA_SUCCESS;
}

// matrix1正定，matrix1 = matrix2 * (matrix2)T
static xmedia_s32 kalman_matrix_cholesky_decomposition(xmedia_float *matrix1, xmedia_float *matrix2,
    xmedia_u32 row)
{
    xmedia_u32 i;//行
    xmedia_u32 j;//列
    xmedia_u32 k;

    if (matrix1 == XMEDIA_NULL || matrix2 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "choleskyDecomposition get null ptr\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < row; i++) {
        for (j = 0; j <= i; j++) {
            if (i == j) {
                xmedia_float sum = 0;
                for (k = 0; k < j; k++) {
                    sum += *(matrix2 + j * row + k) * *(matrix2 + j * row + k);
                }
                *(matrix2 + j * row + j) = sqrt(*(matrix1 + j * row + j) - sum);
            } else {
                xmedia_float sum = 0;
                for (k = 0; k < j; k++) {
                    sum += *(matrix2 + i * row + k) * *(matrix2 + j * row + k);
                }
                *(matrix2 + i * row + j) = (1.0 / *(matrix2 + j * row + j) * (*(matrix1 + i * row + j) - sum));
            }
        }
    }

    return XMEDIA_SUCCESS;
}

// 解决下三角矩阵方程 matrix1 * matrix3 = matrix2
static xmedia_s32 kalman_matrix_solve_triangular(xmedia_float *matrix1, xmedia_float *matrix2,
    xmedia_float *matrix3, xmedia_u32 rows)
{
    xmedia_u32 i;//行
    xmedia_u32 j;//列

    if (matrix1 == XMEDIA_NULL || matrix2 == XMEDIA_NULL || matrix3 == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "choleskyDecomposition get null ptr\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < rows; i++) {
        xmedia_float sum = 0;
        // 计算前向替换中的和
        for (j = 0; j < i; j++) {
            sum += *(matrix1 + i * rows + j) * *(matrix3 + j);
        }
        *(matrix3 + i) = (*(matrix2 + i) - sum) / *(matrix1 + i * rows + i);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 kalman_compute_measure_nov(deepsort_kalman_measure measure,
    deepsort_kalman_filter* kalman_filter)
{
    xmedia_u32 i;

    if (kalman_filter == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    memset(kalman_filter->R, 0, sizeof(kalman_filter->R));
    kalman_filter->R[0][0] = SVP_STD_POSITION * measure.h;
    kalman_filter->R[1][1] = SVP_STD_POSITION * measure.h;
    kalman_filter->R[2][2] = 1e-1;
    kalman_filter->R[3][3] = SVP_STD_POSITION * measure.h;
    for (i = 0; i < 4; i++) {
        kalman_filter->R[i][i] *= kalman_filter->R[i][i];
    }
    return XMEDIA_SUCCESS;
}

static xmedia_svp_rect kalman_measure2rect(deepsort_kalman_measure measure)
{
    xmedia_svp_rect rect;
    xmedia_float weight;

    weight = measure.a * measure.h;

    rect.x1 = STD_MAX(0.0f, measure.x - weight / 2);
    rect.x2 = measure.x + weight / 2;
    rect.y1 = STD_MAX(0.0f, measure.y - measure.h / 2);
    rect.y2 = measure.y + measure.h / 2;

    return rect;
}

static deepsort_kalman_measure kalman_rect2measure(xmedia_svp_rect rect)
{
    deepsort_kalman_measure measure;

    measure.x = (rect.x1 + rect.x2) / 2.0;
    measure.y = (rect.y1 + rect.y2) / 2.0;
    measure.h = (rect.y2 - rect.y1) < SVP_EPSILON ? SVP_EPSILON : (rect.y2 - rect.y1); //防止除以0
    measure.a = (rect.x2 - rect.x1) / measure.h;

    return measure;
}

static xmedia_s32 deepsort_kalman_filter_init(deepsort_kalman_filter* kalman_filter,
    xmedia_svp_rect init_rect)
{
    xmedia_u32 i;
    deepsort_kalman_measure init_state;

    init_state = kalman_rect2measure(init_rect);

    if (kalman_filter == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    xmedia_float temp[8][8] = {{1, 0, 0, 0, 1, 0, 0, 0},
                               {0, 1, 0, 0, 0, 1, 0, 0},
                               {0, 0, 1, 0, 0, 0, 1, 0},
                               {0, 0, 0, 1, 0, 0, 0, 1},
                               {0, 0, 0, 0, 1, 0, 0, 0},
                               {0, 0, 0, 0, 0, 1, 0, 0},
                               {0, 0, 0, 0, 0, 0, 1, 0},
                               {0, 0, 0, 0, 0, 0, 0, 1}};

    memcpy(&kalman_filter->F[0][0], &temp[0][0], sizeof(temp));

    memset(kalman_filter->H, 0, sizeof(kalman_filter->H));
    for (i = 0; i < 4; i++) {
        kalman_filter->H[i][i] = 1;
    }

    memset(kalman_filter->P, 0, sizeof(kalman_filter->P));
    kalman_filter->P[0][0] = 2 * SVP_STD_POSITION * init_state.h;
    kalman_filter->P[1][1] = 2 * SVP_STD_POSITION * init_state.h;
    kalman_filter->P[2][2] = 1e-2;
    kalman_filter->P[3][3] = 2 * SVP_STD_POSITION * init_state.h;
    kalman_filter->P[4][4] = 10 * SVP_STD_VELOCITY * init_state.h;
    kalman_filter->P[5][5] = 10 * SVP_STD_VELOCITY * init_state.h;
    kalman_filter->P[6][6] = 1e-5;
    kalman_filter->P[7][7] = 10 * SVP_STD_VELOCITY * init_state.h;
    for (i = 0; i < 8; i++) {
        kalman_filter->P[i][i] *= kalman_filter->P[i][i];
    }

    memset(kalman_filter->state, 0, sizeof(kalman_filter->state));
    kalman_filter->state[0][0] = init_state.x;
    kalman_filter->state[1][0] = init_state.y;
    kalman_filter->state[2][0] = init_state.a;
    kalman_filter->state[3][0] = init_state.h;

    return XMEDIA_SUCCESS;

}

static xmedia_s32 kalman_predict_start(xmedia_deepsort_track *track_data)
{
    xmedia_s32 ret;
    deepsort_kalman_measure measure;
    xmedia_float temp_state[8][1];
    xmedia_float temp_P[8][8];
    xmedia_float F_transpose[8][8];

    track_data->age++;
    track_data->time_since_update++;
    track_data->lost_count++;

    // 计算运动噪声
    measure.x = track_data->kalman_filter.state[0][0];
    measure.y = track_data->kalman_filter.state[1][0];
    measure.a = track_data->kalman_filter.state[2][0];
    measure.h = track_data->kalman_filter.state[3][0];

    ret = kalman_compute_motion_nov(measure, &track_data->kalman_filter);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "compute_motion_nov failed\n");
        return XMEDIA_FAILURE;
    }

    // 更新状态 x'(k) = F * x(k-1)
    // state_ = F_ * state_;
    ret = kalman_matrix_mul(&track_data->kalman_filter.F[0][0], &track_data->kalman_filter.state[0][0],
        &temp_state[0][0], 8, 8, 8, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_transpose(&track_data->kalman_filter.F[0][0], &F_transpose[0][0], 8, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_transpose failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&temp_P[0][0], &F_transpose[0][0], &track_data->kalman_filter.P[0][0], 8, 8, 8, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_add(&track_data->kalman_filter.P[0][0], &track_data->kalman_filter.Q[0][0],
        &track_data->kalman_filter.P[0][0], 8, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_add failed\n");
        return XMEDIA_FAILURE;
    }

    measure.x = track_data->kalman_filter.state[0][0];
    measure.y = track_data->kalman_filter.state[1][0];
    measure.a = track_data->kalman_filter.state[2][0];
    measure.h = track_data->kalman_filter.state[3][0];

    track_data->predicted_rect = kalman_measure2rect(measure);

    return ret;
}

xmedia_s32 deepsort_kalman_filter_predict(xmedia_svp_deepsort_context *deepsort_context)
{

    xmedia_s32 ret;

    for (xmedia_u32 i = 0; i < deepsort_context->track_num; i++) {
        ret = kalman_predict_start(deepsort_context->tracks[i]);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "predict start failed! \n");
            return XMEDIA_FAILURE;
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 deepsort_kalman_filter_update(xmedia_deepsort_track* tracker, xmedia_svp_rect* result_rect,
    xmedia_float *detection_feature, xmedia_u32 n_init)
{
    xmedia_s32 ret;
    deepsort_kalman_measure measure;
    xmedia_float H_transpose[8][4];
    xmedia_float P_Ht[8][4];
    xmedia_float H_P_Ht[4][4];
    xmedia_float matrix_4x4[4][4];
    xmedia_float matrix_inversed[4][4];
    xmedia_float matrix_4x1[4][1];
    xmedia_float state_temp[8][1];
    xmedia_float K_H[8][8];
    xmedia_float K_H_P[8][8];

    tracker->lost_count = 0;
    tracker->time_since_update = 0;
    // 防止越界
    if (tracker->hits <= n_init) {
        tracker->hits++;
    }

    // 多少帧匹配上了，变成确定态
    if (tracker->state == SVP_TRACKER_STATE_TENTATIVE && tracker->hits > n_init) {
        tracker->state = SVP_TRACKER_STATE_CONFIRMED;
    }

    memcpy(tracker->now_feature, detection_feature, sizeof(xmedia_float) * DS_MODEL_FEATURE_NUM);

    measure = kalman_rect2measure(*result_rect);
    xmedia_float kf_measurement[4][1] = {{measure.x}, {measure.y}, {measure.a}, {measure.h}};

    // 计算测量噪声R
    measure.x = tracker->kalman_filter.state[0][0];
    measure.y = tracker->kalman_filter.state[1][0];
    measure.a = tracker->kalman_filter.state[2][0];
    measure.h = tracker->kalman_filter.state[3][0];

    ret = kalman_compute_measure_nov(measure, &tracker->kalman_filter);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "compute_measure_nov failed\n");
        return XMEDIA_FAILURE;
    }

    // 计算Kalman增益，K = P * H * inv(H * P * H_t + R)
    ret = kalman_matrix_transpose(&tracker->kalman_filter.H[0][0], &H_transpose[0][0], 4, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_transpose failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.P[0][0], &H_transpose[0][0], &P_Ht[0][0], 8, 8, 8, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.H[0][0], &P_Ht[0][0], &H_P_Ht[0][0], 4, 8, 8, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_add(&H_P_Ht[0][0], &tracker->kalman_filter.R[0][0], &matrix_4x4[0][0], 4, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_add failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_inverse_dim4(matrix_4x4, matrix_inversed);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_inverse_dim4 failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&P_Ht[0][0], &matrix_inversed[0][0], &tracker->kalman_filter.K[0][0], 8, 4, 4, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    //更新状态值 x(k) = x‘(k) + K * (z(k) - H * x‘(k))
    //state_ = state_ + K * (measure - H_ * state_);
    ret = kalman_matrix_mul(&tracker->kalman_filter.H[0][0], &tracker->kalman_filter.state[0][0], &matrix_4x1[0][0],
                        4, 8, 8, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_subtract(&kf_measurement[0][0], &matrix_4x1[0][0], &matrix_4x1[0][0], 4, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_subtract failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.K[0][0], &matrix_4x1[0][0], &state_temp[0][0], 8, 4, 4, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_add(&tracker->kalman_filter.state[0][0], &state_temp[0][0],
        &tracker->kalman_filter.state[0][0], 8, 1);

    //更新协方差矩阵 P = P - K * H * P
    //P_ = P_ - K * H_ * P_;
    ret = kalman_matrix_mul(&tracker->kalman_filter.K[0][0], &tracker->kalman_filter.H[0][0], &K_H[0][0], 8, 4, 4, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret =kalman_matrix_mul(&K_H[0][0], &tracker->kalman_filter.P[0][0], &K_H_P[0][0], 8, 8, 8, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_subtract(&tracker->kalman_filter.P[0][0], &K_H_P[0][0], &tracker->kalman_filter.P[0][0], 8, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_subtract failed\n");
        return XMEDIA_FAILURE;
    }

    tracker->rect = *result_rect;

    return XMEDIA_SUCCESS;
}

xmedia_s32 deepsort_kalman_filter_gating_distance(xmedia_deepsort_track* tracker,
    xmedia_svp_rect* result_rect, xmedia_float *squared_maha)
{
    xmedia_s32 ret;
    deepsort_kalman_measure measure;
    xmedia_float H_transpose[8][4];
    xmedia_float P_Ht[8][4];
    xmedia_float H_P_Ht[4][4];
    xmedia_float matrix_4x4[4][4]; // project_convariance
    xmedia_float matrix_4x1[4][1]; // project_mena
    xmedia_float matrix_cholesky[4][4];
    xmedia_float matrix_d[4][1];
    xmedia_float matrix_triangular[4][1];

    measure = kalman_rect2measure(*result_rect);

    // 计算测量噪声R
    measure.x = tracker->kalman_filter.state[0][0];
    measure.y = tracker->kalman_filter.state[1][0];
    measure.a = tracker->kalman_filter.state[2][0];
    measure.h = tracker->kalman_filter.state[3][0];

    ret = kalman_compute_measure_nov(measure, &tracker->kalman_filter);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "compute_measure_nov failed\n");
        return XMEDIA_FAILURE;
    }

    // 计算Kalman增益，K = P * H * inv(H * P * H_t + R)
    ret = kalman_matrix_transpose(&tracker->kalman_filter.H[0][0], &H_transpose[0][0], 4, 8);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_transpose failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.P[0][0], &H_transpose[0][0], &P_Ht[0][0], 8, 8, 8, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.H[0][0], &P_Ht[0][0], &H_P_Ht[0][0], 4, 8, 8, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_add(&H_P_Ht[0][0], &tracker->kalman_filter.R[0][0], &matrix_4x4[0][0], 4, 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_add failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_mul(&tracker->kalman_filter.H[0][0], &tracker->kalman_filter.state[0][0], &matrix_4x1[0][0],
                        4, 8, 8, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_cholesky_decomposition(&matrix_4x4[0][0], &matrix_cholesky[0][0], 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "kalman_matrix_cholesky_decomposition failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_subtract(&tracker->kalman_filter.state[0][0], &matrix_4x1[0][0], &matrix_d[0][0], 4, 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "kalman_matrix_subtract failed\n");
        return XMEDIA_FAILURE;
    }

    ret = kalman_matrix_solve_triangular(&matrix_cholesky[0][0], &matrix_d[0][0], &matrix_triangular[0][0], 4);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "kalman_matrix_solve_triangular failed\n");
        return XMEDIA_FAILURE;
    }

    *squared_maha = 0;
    for (xmedia_u32 i = 0; i < 4; i++) {
        *squared_maha += matrix_triangular[i][0] * matrix_triangular[i][0];
    }

    return ret;
}

xmedia_s32 deepsort_hungarian_matching(xmedia_float* iou_marix, xmedia_u32 row, xmedia_u32 col,
    xmedia_s32* assignment)
{
    // 无tracklet
    if (row == 0) {
        return XMEDIA_SUCCESS;
    }

    xmedia_float dist_matrix_in[row * col];
    xmedia_u32 i, j;
    xmedia_s32 ret;

    if (iou_marix == XMEDIA_NULL || assignment == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector init get null ptr\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < row; i++) {
        for (j = 0; j < col; j++) {
            dist_matrix_in[i + row * j] = *(iou_marix + i * col + j);
        }
    }

    ret = assignment_optimal(assignment, dist_matrix_in, row, col);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "assignment_optimal failed\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}


// 矩阵归一化
static xmedia_void normalize_mat(xmedia_float *matrix1, xmedia_float *matrix2, xmedia_u32 rows, xmedia_u32 cols)
{
    xmedia_s32 i,j;

    for(i = 0; i < rows; i++) {
        xmedia_float norm = 0;
        for (j = 0; j < cols; j++) {
            norm += *(matrix1 + i * cols + j) * *(matrix1 + i * cols + j);
        }
        norm = sqrt(norm);

        for (j = 0; j < cols; j++) {
            *(matrix2 + i * cols + j) = *(matrix1 + i * cols + j)/norm;
        }
    }
}

// 计算两个矩阵的点积
static xmedia_void dot_product_mat(xmedia_float *mat1, xmedia_float *mat2, xmedia_float *result,
    xmedia_u32 rows1, xmedia_u32 rows2, xmedia_u32 cols)
{
    xmedia_s32 i,j,k;

    for (i = 0; i < rows1; i++) {
        for (j = 0; j < rows2; j++) {
            *(result + i * rows2 + j) = 0;
            for (k = 0; k < cols; k++) {
               *(result + i * rows2 + j) += *(mat1 + i * cols + k) * *(mat2 + j * cols + k);
            }
        }
    }
}

static xmedia_float hmiou(xmedia_svp_rect *box1, xmedia_svp_rect *box2)
{
    xmedia_float area1;
    xmedia_float area2;
    xmedia_float mix_w;
    xmedia_float mix_h;
    xmedia_float mix_area;

    mix_w = STD_MIN(box1->x2, box2->x2) - STD_MAX(box1->x1, box2->x1);
    mix_h = STD_MIN(box1->y2, box2->y2) - STD_MAX(box1->y1, box2->y1);

    mix_area = abs(mix_w * mix_h);
    if (mix_w < 0 || mix_h < 0)
        mix_area = -mix_area;

    area1 = (box1->x2 - box1->x1) * (box1->y2 - box1->y1);
    area2 = (box2->x2 - box2->x1) * (box2->y2 - box2->y1);

    return (mix_area / (area1 + area2 - mix_area));
}


static xmedia_s32 compute_consine_distance(xmedia_float *track_feature, xmedia_float* cur_feature,
    xmedia_float* distance, xmedia_u32 track_row, xmedia_u32 cur_row)
{
    xmedia_s32 i,j;
    if(track_feature == XMEDIA_NULL || cur_feature == XMEDIA_NULL || distance == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "compute_distance parameter is NULL \n");
        return XMEDIA_FAILURE;
    }

    xmedia_float track_feature_tmp[track_row][DS_MODEL_FEATURE_NUM];
    xmedia_float cur_feature_tmp[cur_row][DS_MODEL_FEATURE_NUM];
    normalize_mat(track_feature, &track_feature_tmp[0][0], track_row, DS_MODEL_FEATURE_NUM); // (M,128)
    normalize_mat(cur_feature, &cur_feature_tmp[0][0], cur_row, DS_MODEL_FEATURE_NUM); // (N, 128)

    // 计算点积矩阵
    dot_product_mat(&track_feature_tmp[0][0], &cur_feature_tmp[0][0],
        distance, track_row, cur_row, DS_MODEL_FEATURE_NUM);

    // 计算余弦距离矩阵
    for (i = 0; i < track_row; i++) {
        for (j = 0; j < cur_row; j++) {
            *(distance + i * cur_row + j) = 1.0 - *(distance + i * cur_row + j);
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 min_cost_matching(xmedia_float *cost_matrix, xmedia_u32 rows, xmedia_u32 cols,
    xmedia_float max_distance, xmedia_s32 *unmatch_detection_idx, xmedia_s32 *unmatch_track_idx,
    xmedia_s32 *matches, deepsort_cur_features *cur_features)
{
    if (cost_matrix == XMEDIA_NULL || unmatch_detection_idx == XMEDIA_NULL || unmatch_track_idx == XMEDIA_NULL ||
        matches == XMEDIA_NULL || cur_features == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "min_cost_matching parameter is NULL \n");
        return XMEDIA_FAILURE;
    }
    xmedia_s32 i,j,k,ret;

    for (i = 0; i < rows; i++) {
        for (j = 0; j < cols; j++) {
            *(cost_matrix + i * cols + j) =
                *(cost_matrix + i * cols + j) > max_distance ? max_distance + 1e-5 : *(cost_matrix + i * cols + j);
        }
    }

    xmedia_s32 row_idx[rows], col_idx[cols];
    memset(row_idx, UNUSE_STATE, sizeof(xmedia_s32) * rows);
    memset(col_idx, UNUSE_STATE, sizeof(xmedia_s32) * cols);

    // todo 线性分配linerar_assignment
    // !!!! 特征匈牙利匹配当竖列只有1或行列只有1时是怎么处理的？
    ret = deepsort_hungarian_matching(cost_matrix, rows, cols, row_idx);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "features hungarian matching failed\n");
        return XMEDIA_FAILURE;
    }

    xmedia_float cost_matrix2[cols][rows];
    ret = kalman_matrix_transpose(cost_matrix, &cost_matrix2[0][0], rows, cols);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "matrix_mul failed\n");
        return XMEDIA_FAILURE;
    }

    ret = deepsort_hungarian_matching(&cost_matrix2[0][0], cols, rows, col_idx);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "features hungarian matching failed\n");
        return XMEDIA_FAILURE;
    }

    // 生成匹配、未匹配的跟踪和检测,存放索引
    xmedia_s32 unmatch_tmp_detection[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_s32 unmatch_tmp_track[DS_MAX_TRACE_NUM];
    memset(unmatch_tmp_detection, UNUSE_STATE, sizeof(xmedia_s32) * XMEDIA_SVP_MAX_TARGET_NUM);
    memset(unmatch_tmp_track, UNUSE_STATE, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM);
    xmedia_s32 unmatch_num_detection = 0;
    xmedia_s32 unmatch_num_track = 0;

    // 更新没有匹配上的数组
    for (i = 0; i < rows; i++) {
        if (row_idx[i] == UNUSE_STATE) {
            unmatch_tmp_track[unmatch_num_track++] = unmatch_track_idx[i];
        }
    }

    for (i = 0; i < cols; i++) {
        if (col_idx[i] == UNUSE_STATE) {
            unmatch_tmp_detection[unmatch_num_detection++] = unmatch_detection_idx[i];
        }
    }

    // 更新匹配数组
    for (i = 0; i < rows; i++) {
        if(row_idx[i] == UNUSE_STATE) {
            continue;
        }
        // 线性匹配上的，但是距离不满足也相当于没匹配上
        if (*(cost_matrix + i * cols + row_idx[i]) > max_distance) {
            printf("xxxxxxxx match fail ,distance > max_distance\n");
            unmatch_tmp_track[unmatch_num_track++] = unmatch_track_idx[i];
            unmatch_tmp_detection[unmatch_num_detection++] = unmatch_detection_idx[row_idx[i]];
        } else {
            for (k = 0; k < DS_MAX_TRACE_NUM; k++) {
                if(*(matches + k * 2 + 0) == UNUSE_STATE) {
                    printf("match success !!!!!!!!!\n");
                    *(matches + k * 2 + 0) = unmatch_track_idx[i];
                    *(matches + k * 2 + 1) = unmatch_detection_idx[row_idx[i]];
                    break;
                }
            }
        }
    }

    // 更新没有匹配目标和轨迹
    cur_features->unmatch_detection_num = unmatch_num_detection;
    memcpy(unmatch_detection_idx, unmatch_tmp_detection,sizeof(xmedia_s32) * XMEDIA_SVP_MAX_TARGET_NUM);
    memcpy(unmatch_track_idx, unmatch_tmp_track, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM);
    return XMEDIA_SUCCESS;
}

xmedia_s32 deepsort_new_tracker(xmedia_svp_deepsort_context *deepsort_context,
    xmedia_svp_rect *rect, xmedia_float *features)
{
    xmedia_s32 ret;
    xmedia_u32 i;
    xmedia_deepsort_track* new_track = (xmedia_deepsort_track *)calloc(1, sizeof(xmedia_deepsort_track));
    CHECK_CALLOC_RETURN_ERROR(new_track);
    new_track->age = 1;
    new_track->hits = 1;
    new_track->time_since_update = 0;
    new_track->lost_count = 0;
    new_track->state = SVP_TRACKER_STATE_TENTATIVE;
    new_track->rect = *rect;
    new_track->id = get_tracker_id(deepsort_context);
    deepsort_context->feature_distance = deepsort_context->deepsort_attr.min_feature_distance;

    for (i = 0; i < DS_MATCH_FEATURE_NUM; i++) {
        memcpy(new_track->track_feature[i], features, sizeof(xmedia_float) * DS_MODEL_FEATURE_NUM);
    }

    ret = deepsort_kalman_filter_init(&(new_track->kalman_filter), *rect);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort_kalman_filter_init failed\n");
        CFREE(new_track);
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < DS_MAX_TRACE_NUM; i++) {
        if (deepsort_context->tracks[i] == XMEDIA_NULL) {
            deepsort_context->tracks[i] = new_track;
            deepsort_context->track_num++;
            break;
        }
    }

    if(i >= DS_MAX_TRACE_NUM) {
        CFREE(new_track);
        SVP_TRACE(MODULE_DBG_ERR, "deepsort track num is greater than the max value\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 deepsort_delete_tracker(xmedia_svp_deepsort_context *deepsort_context,
    xmedia_u32 index)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if (deepsort_context == XMEDIA_NULL || deepsort_context->tracks[index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort delete track ptr is null\n");
        return XMEDIA_FAILURE;
    }

    CFREE(deepsort_context->tracks[index]);
    deepsort_context->track_num--;
    deepsort_context->start_num = 0;

    return ret;
}

xmedia_s32 deepsort_run(xmedia_svp_deepsort_context *deepsort_context,
    xmedia_svp_detect_result_info *detect_targets, const xmedia_svp_input_image *input_img)
{
    xmedia_s32 ret;
    xmedia_u32 i = 0, j, n, m;
    deepsort_cur_features *cur_features;

    if ((deepsort_context == XMEDIA_NULL) || detect_targets == XMEDIA_NULL || (input_img == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort run get deepsort_context:%p detect_targets= %p, input_img:%p\n",
                                   deepsort_context, detect_targets, input_img);
        return XMEDIA_FAILURE;
    }

    if ((deepsort_context->track_num == 0) && (detect_targets->target_num == 0)) {
        return XMEDIA_SUCCESS;
    }

    // 1.获取特征
    cur_features = (deepsort_cur_features*)malloc(sizeof(deepsort_cur_features));
    CHECK_CALLOC_RETURN_ERROR(cur_features);
    ret = deepsort_get_person_features(deepsort_context, detect_targets, input_img, cur_features);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort_get_person_features error\n");
        goto EXIT_RUN_FEATURES;
    }

    deepsort_context->enable = XMEDIA_TRUE;
    if (deepsort_context->start_num <= deepsort_context->deepsort_attr.iou2feature) {
        deepsort_context->start_num++;
    }

    // 2.tracker predict
    ret = deepsort_kalman_filter_predict(deepsort_context);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort_kalman_filter_predict \n");
        goto EXIT_RUN_FEATURES;
    }

    // 3.update tracker
    // 划分轨迹为确认轨迹和未确认轨迹
    xmedia_s32 confirmed_tracks_idx[DS_MAX_TRACE_NUM]; // 存放确认轨迹的index
    xmedia_s32 unconfirmed_tracks_idx[DS_MAX_TRACE_NUM]; // 存放没有确认轨迹的index
    xmedia_s32 matches[DS_MAX_TRACE_NUM][2]; // 存放匹配上的轨迹与目标index
    memset(confirmed_tracks_idx, UNUSE_STATE, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM);
    memset(unconfirmed_tracks_idx, UNUSE_STATE, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM);
    memset(matches, UNUSE_STATE, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM * 2);

    xmedia_s32 c_idx = 0, uc_idx = 0;
    for (i = 0; i < deepsort_context->track_num; i++) {
        if (deepsort_context->tracks[i] == XMEDIA_NULL) {
            break;
        }

        if (deepsort_context->tracks[i]->state == SVP_TRACKER_STATE_CONFIRMED) {
            confirmed_tracks_idx[c_idx++] = i;
        } else {
            unconfirmed_tracks_idx[uc_idx++] = i;
        }
    }
    deepsort_context->confirmed_track_num = c_idx;

    xmedia_s32 unmatch_detection_idx[XMEDIA_SVP_MAX_TARGET_NUM]; // 存放没有匹配目标的index，刚开始目标都没匹配
    memset(unmatch_detection_idx, UNUSE_STATE, sizeof(xmedia_s32) * XMEDIA_SVP_MAX_TARGET_NUM);
    for (i = 0; i < cur_features->detection_num; i++) {
        detect_targets->targets[i].tracker_id = 0;
        unmatch_detection_idx[i] = i;
    }

    cur_features->unmatch_detection_num = cur_features->detection_num;
    // 3.1 级联匹配: 确定态的轨迹与所有的目标
    for (xmedia_s32 level = 0; (level < deepsort_context->deepsort_attr.max_age) &&
        (deepsort_context->confirmed_track_num > 0); level++) {
        if (cur_features->unmatch_detection_num == 0) {
            break;
        }

        // 记录属于该level级别轨迹的idx
        xmedia_s32 track_idx_l[DS_MAX_TRACE_NUM];
        memset(track_idx_l, UNUSE_STATE, sizeof(xmedia_s32) * DS_MAX_TRACE_NUM);

        // 从确认态的轨迹进入级联匹配
        for (i = 0, j = 0; i < deepsort_context->confirmed_track_num; i++) {
            if (deepsort_context->tracks[confirmed_tracks_idx[i]]->time_since_update == (1 + level)) {
                track_idx_l[j++] = confirmed_tracks_idx[i];
            }
        }

        // 没有匹配到此level
        if (track_idx_l[0] == UNUSE_STATE) {
            continue;
        }

        xmedia_s32 track_level_num = j;
        xmedia_float min_cost_matrix[track_level_num][cur_features->unmatch_detection_num];
        //xmedia_float max_cost_matrix[track_level_num][cur_features->unmatch_detection_num];
        //xmedia_float avg_cost_matrix[track_level_num][cur_features->unmatch_detection_num];
        // 计算此level的轨迹与目标余弦距离
        for (i = 0; i < track_level_num; i++) {
            if (track_idx_l[i] == UNUSE_STATE) {
                break;
            }

            xmedia_float distance[DS_MATCH_FEATURE_NUM][cur_features->unmatch_detection_num];
            ret = compute_consine_distance(&(deepsort_context->tracks[track_idx_l[i]]->track_feature[0][0]),
                &(cur_features->vector[0][0]), &distance[0][0], DS_MATCH_FEATURE_NUM,
                cur_features->unmatch_detection_num);

            for (n = 0; n < cur_features->unmatch_detection_num; n++) {
                xmedia_float mx = 0, mi = 1 ,avg = 0; // 计算每个目标余弦距离的最大值，最小值，平均值
                for (m = 0; m < DS_MATCH_FEATURE_NUM; m++) {
                    avg += distance[m][n];
                    mx = STD_MAX(mx, distance[m][n]);
                    mi = STD_MIN(mi, distance[m][n]);
                }
                min_cost_matrix[i][n] = STD_MAX(0, mi);
                //max_cost_matrix[i][n] = STD_MAX(0, mx);
                //avg_cost_matrix[i][n] = STD_MAX(0, avg / DS_MATCH_FEATURE_NUM);
            }
        }

        // linear_assignment.gate_cost_matrix
        xmedia_float gating_threshold = chi2inv95[3];
        xmedia_float gating_distance = 0;
        for (i = 0; i < track_level_num; i++) {
            for (j = 0; j < cur_features->unmatch_detection_num; j++) {
                ret = deepsort_kalman_filter_gating_distance(deepsort_context->tracks[track_idx_l[i]],
                    &(cur_features->rect[j]), &gating_distance);
                if (ret != XMEDIA_SUCCESS) {
                    SVP_TRACE(MODULE_DBG_ERR, "deepsort_kalman_filter_gating_distance error\n");
                    goto EXIT_RUN_FEATURES;
                }

                if(gating_distance > gating_threshold) {
                   min_cost_matrix[i][j] = INFTY_COST;
                }
            }
        }
        // min_cost_matching
        printf("cascade match coming !!!!\n");
        ret = min_cost_matching(&min_cost_matrix[0][0], track_level_num, cur_features->unmatch_detection_num,
            deepsort_context->feature_distance, unmatch_detection_idx, track_idx_l, &matches[0][0], cur_features);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "cascade min_cost_matching error\n");
            goto EXIT_RUN_FEATURES;
        }

        // 如果time_since_update == 1存在有没有匹配上的确定态轨迹，需要进入IOU匹配
        if ((level + 1) == 1) {
            for(i = 0; i < DS_MAX_TRACE_NUM; i++) {
                if (track_idx_l[i] == UNUSE_STATE) {
                    break;
                } else {
                    unconfirmed_tracks_idx[uc_idx++] = track_idx_l[i];
                }
            }
        }
    }

    // 3.2 IOU匹配:级联匹配中time_since_update == 1没有匹配上的确定态轨迹 + 不确定态轨迹 与剩余的目标
    if (uc_idx != 0 && cur_features->unmatch_detection_num != 0) {
        xmedia_float iou_cost_matrix[uc_idx][cur_features->unmatch_detection_num];
        for (i = 0; i < uc_idx; i++) {
            // 过滤掉该轨迹的iou匹配，正常来说后续还有可能匹配上;
            // 这样的操作是为了后续将轨迹删除或更新轨迹特征，目前还没有新建新轨迹;
            if (deepsort_context->tracks[unconfirmed_tracks_idx[i]]->time_since_update > 1 &&
                deepsort_context->tracks[unconfirmed_tracks_idx[i]]->state == SVP_TRACKER_STATE_CONFIRMED) {
                for (j = 0; j < cur_features->unmatch_detection_num; j++) {
                    iou_cost_matrix[i][j] = INFTY_COST;
                }
                continue;
            }

            for (j = 0; j < cur_features->unmatch_detection_num; j++) {
                iou_cost_matrix[i][j] = 1.0 - hmiou(&(deepsort_context->tracks[unconfirmed_tracks_idx[i]]->rect),
                    &(cur_features->rect[unmatch_detection_idx[j]]));
            }
        }

        // min_cost_matching
        printf("iou match coming !!!!\n");
        if (deepsort_context->start_num > deepsort_context->deepsort_attr.iou2feature) {
            deepsort_context->enable = XMEDIA_FALSE;
            // iou匹配说明级联匹配特征不够，增大特征匹配阈值
            deepsort_context->feature_distance = deepsort_context->deepsort_attr.max_feature_distance;
        }

        ret = min_cost_matching(&iou_cost_matrix[0][0], uc_idx, cur_features->unmatch_detection_num,
            deepsort_context->deepsort_attr.max_iou_distance, unmatch_detection_idx, unconfirmed_tracks_idx,
            &matches[0][0], cur_features);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "iou min_cost_matching error\n");
            goto EXIT_RUN_FEATURES;
        }
    }

    // 3.3 处理匹配上的轨迹和目标
    for (i = 0; i < DS_MAX_TRACE_NUM; i++) {
        if (matches[i][0] == UNUSE_STATE) {
            break;
        }

        // 画图用
        detect_targets->targets[matches[i][1]].special_target = XMEDIA_TRUE;
        detect_targets->targets[matches[i][1]].tracker_id = deepsort_context->tracks[matches[i][0]]->id;

        ret = deepsort_kalman_filter_update(deepsort_context->tracks[matches[i][0]],
            &(cur_features->rect[matches[i][1]]),cur_features->vector[matches[i][1]],
            deepsort_context->deepsort_attr.iou2feature);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "deepsort_kalman_filter_update error\n");
            goto EXIT_RUN_FEATURES;
        }
    }

    // 3.4 处理没有匹配上的轨迹
    xmedia_u32 tmp_track_num = deepsort_context->track_num;
    for (i = 0; i < tmp_track_num; i++) {
        if (deepsort_context->tracks[i]->state == SVP_TRACKER_STATE_CONFIRMED &&
            deepsort_context->tracks[i]->time_since_update > deepsort_context->deepsort_attr.max_age) {
            deepsort_context->tracks[i]->state = SVP_TRACKER_STATE_TENTATIVE;
            // 删除轨迹策略
            ret = deepsort_delete_tracker(deepsort_context, i);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "deepsort_delete_tracker error\n");
                goto EXIT_RUN_FEATURES;
            }
        }
    }

    // 3.5 处理没有匹配上的目标
    for (i = 0; i < cur_features->unmatch_detection_num; i++) {
        // 目前保证只有一条轨迹
        if (deepsort_context->track_num == 1) {
            break;
        }
        printf("new track !!!!!!!!!!\n");
        ret = deepsort_new_tracker(deepsort_context, &(cur_features->rect[unmatch_detection_idx[i]]),
            cur_features->vector[unmatch_detection_idx[i]]);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "deepsort_new_tracker error\n");
            goto EXIT_RUN_FEATURES;
        }
    }

    // 4 更新特征
    for (i = 0; i < deepsort_context->confirmed_track_num; i++) {
        if (deepsort_context->tracks[confirmed_tracks_idx[i]] != XMEDIA_NULL) {
            xmedia_float feature_distance[1][1];
            ret = compute_consine_distance(deepsort_context->tracks[confirmed_tracks_idx[i]]->now_feature,
                &(deepsort_context->tracks[confirmed_tracks_idx[i]]->track_feature[0][0]),
                &feature_distance[0][0], 1, 1);
            xmedia_s32 index = (xmedia_s32)(feature_distance[0][0] / 0.05) + 1;
            if (feature_distance[0][0] >= 1) {
                index = (xmedia_s32)(1 / 0.05);
            }

            if (deepsort_context->enable &&
                (feature_distance[0][0] < deepsort_context->deepsort_attr.max_feature_distance)) {
                deepsort_context->feature_distance = deepsort_context->deepsort_attr.min_feature_distance;
                memcpy(deepsort_context->tracks[confirmed_tracks_idx[i]]->track_feature[index],
                    deepsort_context->tracks[confirmed_tracks_idx[i]]->now_feature,
                    sizeof(xmedia_float) * (DS_MODEL_FEATURE_NUM));
            } else {
                memcpy(deepsort_context->tracks[confirmed_tracks_idx[i]]->track_feature[index],
                    deepsort_context->tracks[confirmed_tracks_idx[i]]->now_feature,
                    sizeof(xmedia_float) * (DS_MODEL_FEATURE_NUM / 2));
            }
        }
    }

    CFREE(cur_features);
    return XMEDIA_SUCCESS;

EXIT_RUN_FEATURES:
    CFREE(cur_features);
    return XMEDIA_FAILURE;
}
