#include "yolov8.h"

#define MODEL_IN_H 360
#define MODEL_IN_W 640
#define DFL_LEN 16
#define MODEL_LAYER_NUM 3
#define BOX_COORDINATE_NUM 4

typedef struct
{
    xmedia_svp_detect_result bbox;
    xmedia_svp_keypoint kpt[MAX_DETECT_KEYPOINT_NUM];
} xmedia_yolo_detect_result;

static xmedia_s32 grid_h_array[MODEL_LAYER_NUM] = {48, 24, 12};
static xmedia_s32 grid_w_array[MODEL_LAYER_NUM] = {80, 40, 20};
static xmedia_s32 stride_array[MODEL_LAYER_NUM] = {8, 16, 32};

xmedia_s32 yolov8_init(detect_param *param, const xmedia_svp_modules *model)
{
    xmedia_s32 ret, i;

    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;

    if (param->dup_flag == XMEDIA_FALSE) {
        ret = npu_load_model(model, &param->model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "yolo detector npu load model failed\n");
            return XMEDIA_FAILURE;
        }
    }
    for (i = 0; i < param->model.output.num; i++) {
        param->quanlize[i].scale = param->model.output.tensor[i].quant.scale;
        param->quanlize[i].zp = param->model.output.tensor[i].quant.zp;
    }

    param->thres_desig = desigmoid(param->attr.detect_threshold);
    *(param->model.user_count) += 1;
    for (i = 0; i < MODEL_LAYER_NUM; i++) {
      param->output_num += grid_h_array[i] * grid_w_array[i];
    }

    memcpy(&param->model_attr, model, sizeof(xmedia_svp_modules));

    return ret;
}

static inline xmedia_s32 cmp_score_fall(const xmedia_void *lsh, const xmedia_void *rsh)
{
    // 降序排列, 令score最大的box在队列末端
    xmedia_yolo_detect_result *s1 = (xmedia_yolo_detect_result *)lsh;
    xmedia_yolo_detect_result *s2 = (xmedia_yolo_detect_result *)rsh;
    return s1->bbox.detect_score > s2->bbox.detect_score ? -1 : 1;
}

static xmedia_yolo_detect_result* yolo_det_nms(xmedia_yolo_detect_result *vec_bbox, xmedia_u32 vec_bbox_len,
                                                      xmedia_float threshold, xmedia_u32 *picked_bbox_len)
{
    xmedia_u32 i;
    xmedia_u32 j;
    xmedia_svp_detect_result *box_b;
    xmedia_svp_detect_result *box_a;
    xmedia_yolo_detect_result *picked_bbox;
    xmedia_u32 valid_count = 0;

    qsort(vec_bbox, vec_bbox_len, sizeof(xmedia_yolo_detect_result), cmp_score_fall);
    for (i = 0; i < vec_bbox_len; i++) {
        box_a = &vec_bbox[i].bbox;
        if ((box_a->detect_score - SVP_EPSILON) <= 0.0) {
            continue;
        }
        for (j = i + 1; j < vec_bbox_len; j++) {
            box_b = &vec_bbox[j].bbox;
            if ((box_b->detect_score - SVP_EPSILON) <= 0.0) {
                continue;
            }
            xmedia_float box_iou = iou(box_a, box_b);
            if (box_iou >= threshold && box_a->class_type == box_b->class_type) {
                box_b->detect_score = 0.0;
            }
        }
        valid_count++;
    }

    picked_bbox = (xmedia_yolo_detect_result *)malloc(valid_count * sizeof(xmedia_yolo_detect_result));
    if (picked_bbox == XMEDIA_NULL) {
        *picked_bbox_len = 0;
        return XMEDIA_NULL;
    }
    for (i = 0, j = 0; i < vec_bbox_len; i++) {
        if ((vec_bbox[i].bbox.detect_score - SVP_EPSILON) <= 0.0) {
            continue;
        }
        if (j < valid_count) {
            picked_bbox[j++] = vec_bbox[i];
        }
    }
    *picked_bbox_len = valid_count;

    return picked_bbox;
}

inline static int clamp(xmedia_float val, int min, int max) { return val > min ? (val < max ? val : max) : min; }

static xmedia_float sigmoid(xmedia_float x) { return 1.0 / (1.0 + expf(-x)); }

static xmedia_float unsigmoid(xmedia_float y) { return -1.0 * logf((1.0 / y) - 1.0); }

inline static int32_t __clip(xmedia_float val, xmedia_float min, xmedia_float max)
{
    xmedia_float f = val <= min ? min : (val >= max ? max : val);
    return f;
}

static xmedia_u8 qnt_f32_to_affine_u8(xmedia_float f32, int32_t zp, xmedia_float scale)
{
    xmedia_float dst_val = (f32 / scale) + zp;
    xmedia_u8 res = (xmedia_u8)__clip(dst_val, 0, 255);
    return res;
}

static xmedia_float deqnt_affine_u8_to_f32(xmedia_u8 qnt, int32_t zp, xmedia_float scale) { return ((xmedia_float)qnt - (xmedia_float)zp) * scale; }

static void compute_dfl(xmedia_float* tensor, xmedia_float* box){
    for (int b=0; b<BOX_COORDINATE_NUM; b++){
        xmedia_float exp_t[DFL_LEN];
        xmedia_float exp_sum=0;
        xmedia_float acc_sum=0;
        for (int i=0; i< DFL_LEN; i++){
            exp_t[i] = exp(tensor[i+b*DFL_LEN]);
            exp_sum += exp_t[i];
        }

        for (int i=0; i< DFL_LEN; i++){
            acc_sum += exp_t[i]/exp_sum *i;
        }
        box[b] = acc_sum;
    }
}

static xmedia_s32 svp_yolov8_get_detect_result(detect_param *param, xmedia_svp_detect_result_info *result_info,xmedia_svp_detect_keypoint_result_info *keypoints)
{
    xmedia_s32 idx = 0;
    xmedia_s32 index;
    xmedia_s32 *keypoint_len = XMEDIA_NULL;
    if (param->private_data != XMEDIA_NULL) {
        keypoint_len = (xmedia_s32 *)param->private_data;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "yolov8_detect can't find keypoint_len, err\n");
        return  XMEDIA_FAILURE;
    }

    xmedia_yolo_detect_result* result = calloc(1, param->output_num * sizeof(xmedia_yolo_detect_result));
    CHECK_CALLOC_RETURN_ERROR(result);

    for (index = 0; index < MODEL_LAYER_NUM; index++) {
        xmedia_s32 grid_h = grid_h_array[index];
        xmedia_s32 grid_w = grid_w_array[index];
        xmedia_s32 stride = stride_array[index];
        xmedia_s32 box_idx = index * 2;
        xmedia_s32 score_idx = index * 2 + 1;
        xmedia_s32 keypoint_idx = index + 6;

        xmedia_s32 score_zp = param->quanlize[score_idx].zp;
        xmedia_float score_scale = param->quanlize[score_idx].scale;
        xmedia_u8* score_tensor = param->model.output.tensor[score_idx].addr;

        xmedia_s32 box_zp = param->quanlize[box_idx].zp;
        xmedia_float box_scale = param->quanlize[box_idx].scale;
        xmedia_u8* box_tensor = param->model.output.tensor[box_idx].addr;

        xmedia_s32 keypoint_zp = param->quanlize[keypoint_idx].zp;
        xmedia_float keypoint_scale = param->quanlize[keypoint_idx].scale;
        xmedia_u8* keypoint_tensor = param->model.output.tensor[keypoint_idx].addr;

        xmedia_s32 grid_len = grid_h * grid_w;
        xmedia_u8 score_thres_u8 = qnt_f32_to_affine_u8(unsigmoid(param->attr.detect_threshold), score_zp, score_scale);
        for (xmedia_s32 i = 0; i < grid_h; i++)
        {
            for (xmedia_s32 j = 0; j < grid_w; j++)
            {
                xmedia_s32 offset = i * grid_w + j;
                xmedia_s32 max_class_id = -1;

                xmedia_u8 max_score = -score_zp;
                for (xmedia_u8 c = 0; c < param->num; c++)
                {
                    if ((score_tensor[offset] > score_thres_u8) && (score_tensor[offset] > max_score))
                    {
                        max_score = score_tensor[offset];
                        max_class_id = c;
                    }
                    offset += grid_len;
                }

                // compute box
                if (max_score > score_thres_u8)
                {
                    offset = i * grid_w + j;
                    xmedia_float box[BOX_COORDINATE_NUM];
                    xmedia_float before_dfl[DFL_LEN * BOX_COORDINATE_NUM];
                    for (xmedia_u8 k = 0; k < DFL_LEN * BOX_COORDINATE_NUM; k++)
                    {
                        before_dfl[k] = deqnt_affine_u8_to_f32(box_tensor[offset], box_zp, box_scale);
                        offset += grid_len;
                    }
                    compute_dfl(before_dfl, box);

                    xmedia_float x1, y1, x2, y2; // w, h;
                    x1 = (-box[0] + j + 0.5) * stride;
                    y1 = (-box[1] + i + 0.5) * stride;
                    x2 = (box[2] + j + 0.5) * stride;
                    y2 = (box[3] + i + 0.5) * stride;

                    // 目标框面积大小限制
                    if (param->box_area_limit.enable) {
                        xmedia_float box_area = (x2 - x1) * (y2 - y1); // w * h
                        if ((box_area < param->box_area_limit.min_area) || (box_area > param->box_area_limit.max_area)) {
                            continue;
                        }
                    }

                    // 边缘过滤
                    if (param->box_edge_limit.enable) {
                        xmedia_float left_edge, right_edge, top_edge, bottom_edge;
                        left_edge = param->box_edge_limit.w_edge;
                        right_edge = param->w - param->box_edge_limit.w_edge;
                        top_edge = param->box_edge_limit.h_edge;
                        bottom_edge = param->h - param->box_edge_limit.h_edge;

                        if (STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x1)) < left_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->w, x2)) > right_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y1)) < top_edge
                            || STD_MAX(0.0f, STD_MIN((xmedia_float)param->h, y2)) > bottom_edge) {
                            continue;
                        }
                    }

                    result[idx].bbox.rect.x1 = clamp(x1, 0, param->w);
                    result[idx].bbox.rect.y1 = clamp(y1, 0, param->h);
                    result[idx].bbox.rect.x2 = clamp(x2, 0, param->w);
                    result[idx].bbox.rect.y2 = clamp(y2, 0, param->h);
                    //w = x2 - x1;
                    //h = y2 - y1;

                    result[idx].bbox.detect_score = sigmoid(deqnt_affine_u8_to_f32(max_score, score_zp, score_scale));
                    result[idx].bbox.class_type = max_class_id;
                    //objProbs.push_back(sigmoid(deqnt_affine_u8_to_f32(max_score, score_zp, score_scale)));
                    //classId.push_back(max_class_id);

                    // for 17 keypoints (x, y, score)
                    offset = i * grid_w + j;
                    xmedia_float kp_x, kp_y, kp_score;
                    for (xmedia_u8 k = 0; k < *keypoint_len; k++)
                    {
                        kp_x = deqnt_affine_u8_to_f32(keypoint_tensor[offset], keypoint_zp, keypoint_scale);
                        kp_x = clamp((kp_x * 2.0 + j) * stride, 0, MODEL_IN_W);
                        offset += grid_len;
                        kp_y = deqnt_affine_u8_to_f32(keypoint_tensor[offset], keypoint_zp, keypoint_scale);
                        kp_y = clamp((kp_y * 2.0 + i) * stride, 0, MODEL_IN_H);
                        offset += grid_len;
                        kp_score = deqnt_affine_u8_to_f32(keypoint_tensor[offset], keypoint_zp, keypoint_scale);
                        kp_score = sigmoid(kp_score);
                        offset += grid_len;
                        result[idx].kpt[k].x = kp_x; 
                        result[idx].kpt[k].y = kp_y;
                        result[idx].kpt[k].score = kp_score;
                    } 
                    idx++;
                }
            }
        }
    }
    if (idx == 0) {
        CFREE(result);
        result_info->target_num = 0;
        return XMEDIA_SUCCESS;
    } else if (idx == 1) {
        result_info->targets[0] = result[0].bbox;
        result_info->target_num = 1;
        keypoints->detect_kpt_num = 1;
        for (int j = 0 ; j < *keypoint_len ; j++) {
            keypoints->kpt[0][j] = result[0].kpt[j];
        }
        CFREE(result);
        return XMEDIA_SUCCESS;
    }
    xmedia_yolo_detect_result* tmp_result = (xmedia_yolo_detect_result*)calloc(1, idx * sizeof(xmedia_yolo_detect_result));
    xmedia_s32 i = 0, j = 0;
    for (i = 0; i < idx; i++) {
      tmp_result[i] = result[i];
    }
    CFREE(result);
    xmedia_u32 out_box_len = 0;
    xmedia_yolo_detect_result* out_result = yolo_det_nms(tmp_result, idx, param->attr.iou_threshold,&out_box_len);
    for (i = 0; i < out_box_len; i++) {
        result_info->targets[result_info->target_num] = out_result[i].bbox;
        for (j = 0 ; j < *keypoint_len ; j++) {
            keypoints->kpt[keypoints->detect_kpt_num][j] = out_result[i].kpt[j];
        }
        result_info->target_num += 1;
        keypoints->detect_kpt_num += 1;
        if(result_info->target_num >= param->attr.max_target_num) {
           break;
        }
    }
    CFREE(out_result);
    CFREE(tmp_result);
    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_keypoint_process(detect_param *param, const xmedia_svp_input_image *input_image,
                                xmedia_svp_detect_result_info *result, xmedia_svp_detect_keypoint_result_info *keypoints)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if ((param == XMEDIA_NULL) || (input_image == XMEDIA_NULL) || (result == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector run get param:%p input_image:%p, result:%p\n",
                  param, input_image, result);
        return XMEDIA_FAILURE;
    }
    if ((input_image->frame->frame.width != param->w) || (input_image->frame->frame.height != param->h) ||
        (input_image->frame->frame.addr.y_phy_addr == 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "picture size w:%d  h:%d \n",
                     input_image->frame->frame.width,
                     input_image->frame->frame.height);
        return XMEDIA_FAILURE;
    }
    if (input_image->frame->frame.stride.y_stride == 0) {
        SVP_TRACE(MODULE_DBG_NOTICE, "Frame stride:%d err\n",input_image->frame->frame.stride.y_stride);
        return XMEDIA_FAILURE;
    }

    ret = npu_run_model(&param->model, input_image->frame->frame.addr.y_phy_addr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "yolo detector npu forward failed, ret=0x%x\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = svp_yolov8_get_detect_result(param, result, keypoints);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "yolo detector npu process result failed, ret=0x%x\n", ret);
        return XMEDIA_FAILURE;
    }

    if ((result->target_num != 0) && (param->roi.enable == XMEDIA_TRUE)) {
        ret = svp_get_roi_result(param, result, keypoints);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "roi filter failed, ret=0x%x\n", ret);
            return XMEDIA_FAILURE;
        }
    }

    return ret;
}
