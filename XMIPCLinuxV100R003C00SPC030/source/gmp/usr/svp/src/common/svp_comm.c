#include "svp_comm.h"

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

xmedia_void set_default_detect_param(detect_param *param)
{
    xmedia_s32 i;

    if (param) {
        param->w = INPUT_DEFAULT_WIDE;
        param->h = INPUT_DEFAULT_HIGH;
        param->num = DETECTION_MODEL_MAX;
        param->attr.detect_threshold = DEFAULT_DETECT_THRESHOLD;
        param->attr.iou_threshold = DEFAULT_IOU_THRESHOLD;
        param->attr.max_target_num = XMEDIA_SVP_MAX_TARGET_NUM;
        param->attr.classifier_threshold = DEFAULT_CLASSIFIER_THRESHOLD;
        param->thres_desig = desigmoid(param->attr.detect_threshold);
        param->dup_flag = XMEDIA_FALSE;
        param->aov_flag = XMEDIA_FALSE;
        param->aov_only_target = XMEDIA_FALSE;
        param->box_area_limit.enable = XMEDIA_FALSE;
        param->box_area_limit.max_area = MAX_BOX_LIMIT_AREA;
        param->box_area_limit.min_area = 0;
        param->box_edge_limit.enable = XMEDIA_FALSE;
        param->box_edge_limit.w_edge = 0;
        param->box_edge_limit.h_edge = 0;
        memset(&param->tracklet, 0, sizeof(svp_tracklet));
        param->tracklet.enable = XMEDIA_TRUE;
        param->tracklet.high_score_thres = SVP_TRACKER_HIGH_SCORE_THRESHOLD;
        param->tracklet.activated_tracker_thres = SVP_ACTIVATED_TRACKER_THRESHOLD;
        param->tracklet.tracked_tracker_thres = SVP_TRACKED_TRACKER_THRESHOLD;
        param->tracklet.unactivated_tracker_thres = SVP_UNACTIVATED_TRACKER_THRESHOLD;
        param->tracklet.track_age_thres = SVP_TRACK_AGE_THRESHOLD;
        memset(&param->movement_result, 0, sizeof(svp_movement_result));
        param->movement_result.svp_movement_enable = XMEDIA_FALSE;
        param->movement_result.to_motion_thres = SVP_TO_MOTION_THRES;
        param->movement_result.to_stillness_thres = SVP_TO_STILLNESS_THRES;
        param->movement_result.movement_fps_thres = SVP_MOVEMENT_FPS_THRES;
        param->movement_result.num = (XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);
        param->roi.enable = XMEDIA_FALSE;
        for (i = 0; i < XMEDIA_SVP_MAX_VENC_CHN_NUM; i++) {
            param->low_bitrate_enable[i] = XMEDIA_FALSE;
        }
        for (i = 0; i < XMEDIA_SVP_MAX_VI_PIPE_NUM; i++) {
            param->smart_ae_enable[i] = XMEDIA_FALSE;
        }
        for (i = 0;i < XMEDIA_SVP_MAX_TARGET_NUM; i++) {
            memset(&param->record_result.stable_targets[i].rect, 0,
                            sizeof(param->record_result.stable_targets[i].rect));
        }
    }
}

static xmedia_void svp_cal_venc_info(detect_param *param, xmedia_svp_detect_result_info *result,
                                            xmedia_venc_svc_rect_info *obj_array,
                                            const xmedia_venc_chn_attr *pstchnattr,
                                            const xmedia_svp_input_image *input_image)
{
    xmedia_s32 i, j;
    xmedia_u32 x, y, w, h;

    for(i = 0, j = 0;i < result->target_num; i++) {
        if (result->targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_PERSON) {
            obj_array->detect_type[j] = SVC_RECT_TYPE_PEOPLE;
        } else if (result->targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_FACE) {
            obj_array->detect_type[j] = SVC_RECT_TYPE_FACE;
        } else {
            continue;
        }

        w = (xmedia_u32)fabs(result->targets[i].rect.x1 - result->targets[i].rect.x2);
        h = (xmedia_u32)fabs(result->targets[i].rect.y1 - result->targets[i].rect.y2);
        x = (xmedia_u32)(STD_MIN(fabs(result->targets[i].rect.x1), fabs(result->targets[i].rect.x2)));
        y = (xmedia_u32)(STD_MIN(fabs(result->targets[i].rect.y1), fabs(result->targets[i].rect.y2)));

        obj_array->rect_attr[j].width =  w * (pstchnattr->venc_attr.pic_width / param->w);
        obj_array->rect_attr[j].height = h * (pstchnattr->venc_attr.pic_height / param->h);
        obj_array->rect_attr[j].x =      x * (pstchnattr->venc_attr.pic_width / param->w);
        obj_array->rect_attr[j].y =      y * (pstchnattr->venc_attr.pic_height / param->h);
        j++;
    }

    obj_array->rect_num = result->target_num;
    obj_array->base_resolution.width = pstchnattr->venc_attr.pic_width;
    obj_array->base_resolution.height = pstchnattr->venc_attr.pic_height;
    obj_array->pts = input_image->frame->frame.pts;
    return;
}

xmedia_s32 svp_send_info_to_venc(detect_param *param, xmedia_svp_detect_result_info *result,
                                            const xmedia_svp_input_image *input_image)
{
    xmedia_venc_svc_rect_info venc_rect;
    xmedia_venc_chn_attr chn_attr;
    xmedia_s32 venc_chn;
    xmedia_s32 ret;

    for (venc_chn = 0; venc_chn < XMEDIA_SVP_MAX_VENC_CHN_NUM; venc_chn++) {
        if (param->low_bitrate_enable[venc_chn] == XMEDIA_TRUE) {
            ret = xmedia_venc_get_chn_attr(venc_chn, &chn_attr);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "VENC_CHN_GETCHNATTR fail! ret=0x%x \n", ret);
                return  XMEDIA_FAILURE;
            }
            svp_cal_venc_info(param, result, &venc_rect, &chn_attr, input_image);
            ret = xmedia_venc_send_svc_region(venc_chn, &venc_rect);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "VENC_CHN_SEND_IVPREGION fail! ret=0x%x \n", ret);
                return  XMEDIA_FAILURE;
            }
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_u32 svp_interpolate(xmedia_u32 mid,  xmedia_u32 left,  xmedia_u32 l_value,  xmedia_u32 right,
                                        xmedia_u32 r_value)
{
    xmedia_u32 value = 0;
    xmedia_u32 k;

    if (mid <= left) {
        value = l_value;
        return value;
    }

    if (mid >= right) {
        value = r_value;
        return value;
    }

    k = (right - left);
    value = (((right - mid) * l_value + (mid - left) * r_value + (k >> 1)) / SVP_DIV_0_TO_1(k));

    return value;
}

static xmedia_void svp_predict_fd_luma(xmedia_u8 *buf_virt_y, const xmedia_svp_input_image *input_image,
                                                svp_rect *rect, xmedia_u32 *luma, xmedia_u32 *pixel_num)
{
    xmedia_u8 *mem_content  = XMEDIA_NULL;
    xmedia_u8 *mem_uv_content = XMEDIA_NULL;
    xmedia_u8 *buf_virt_uv = XMEDIA_NULL;
    xmedia_u8 *row_content = XMEDIA_NULL;
    xmedia_u8 *row_uv_content = XMEDIA_NULL;
    xmedia_u32 v_val = 0;
    xmedia_u32 u_val = 0;
    xmedia_u32 luma_of_one_rect = 0;
    xmedia_u32 pixel_num_of_one_rect = 0;
    xmedia_u32 w;
    xmedia_u32 h;
    xmedia_u32 stride;

    stride = input_image->frame->frame.stride.y_stride;
    buf_virt_uv = buf_virt_y + stride * (input_image->frame->frame.height);

    for (h = rect->top; h < rect->bottom; h++) {
        row_content = buf_virt_y + h * stride;
        row_uv_content = buf_virt_uv + (h >> SVP_MOV_ACCURACY_ONE) * stride;
        for (w = rect->left; w < rect->right; w++) {
            mem_content = row_content + w;
            mem_uv_content = row_uv_content + ((w >> SVP_MOV_ACCURACY_ONE) << SVP_MOV_ACCURACY_ONE);
            v_val = *mem_uv_content;
            mem_uv_content++;
            u_val = *mem_uv_content;
            if ((v_val > SVP_SKIN_COLOR_MIN_V_VALUE) && (v_val < SVP_SKIN_COLOR_MAX_V_VALUE)
                && (u_val > SVP_SKIN_COLOR_MIN_U_VALUE) && (u_val < SVP_SKIN_COLOR_MAX_U_VALUE)) {
                luma_of_one_rect += *mem_content;
                pixel_num_of_one_rect++;
            }
        }
    }
    *luma = luma_of_one_rect;
    *pixel_num = pixel_num_of_one_rect;
}

static xmedia_void svp_cal_topk_rect_luma(xmedia_u8 *buf_virt_y, const xmedia_svp_input_image *input_image,
                                                    xmedia_svp_detect_result_info *result, xmedia_u32 *topk_total_luma,
                                                    xmedia_u32 *topk_total_pixel_num)
{
    xmedia_s32 j = 0;
    xmedia_u32 size = 0;
    xmedia_u32 luma = 0;
    xmedia_u32 sum_luma = 0;
    xmedia_u32 sum_size = 0;
    xmedia_u8 topk_rect_num;
    xmedia_u32 width = 0;
    xmedia_u32 height = 0;
    xmedia_u32 height_width_ratio = 0;
    svp_rect predict_rect;

    topk_rect_num = STD_MIN(result->target_num, SVP_MAX_CAL_LUMA_RECT_NUM);

    for (j = 0; j < topk_rect_num; j++) {
        width = (xmedia_u32)(fabs(result->targets[j].rect.x1 - result->targets[j].rect.x2));
        height = (xmedia_u32)(fabs(result->targets[j].rect.y1 - result->targets[j].rect.y2));
        predict_rect.left = (xmedia_u32)(result->targets[j].rect.x1);
        predict_rect.top = (xmedia_u32)(result->targets[j].rect.y1);

        if ((width > SVP_MAX_FRAME_WIDTH) || (height > SVP_MAX_FRAME_HEIGHT) ||
            (predict_rect.left > SVP_MAX_FRAME_WIDTH) || (predict_rect.top > SVP_MAX_FRAME_HEIGHT)) {
            break;
        }

        if ((width < SVP_MIN_RECT_WIDTH) || (height < SVP_MIN_RECT_HEIGHT)) {
            continue;
        }

        height_width_ratio = (height << SVP_FACE_IN_PEO_ACCURACY) / SVP_DIV_0_TO_1(width);
        height_width_ratio = svp_interpolate(height_width_ratio, SVP_HW_RATIO_MIN, SVP_HEIGHT_WIDTH_RATIO_MIN,
                                SVP_HW_RATIO_MAX, SVP_HEIGHT_WIDTH_RATIO_MAX);
        predict_rect.bottom = (height << SVP_FACE_IN_PEO_ACCURACY) / SVP_DIV_0_TO_1(height_width_ratio);
        predict_rect.bottom = predict_rect.top + (predict_rect.bottom > height ? height : predict_rect.bottom);
        predict_rect.right = predict_rect.left + width;

        svp_predict_fd_luma(buf_virt_y, input_image, &predict_rect, &luma, &size);

        if (size > SVP_FACE_PIXEL_NUM) {
            sum_luma += luma;
            sum_size += size;
        }
    }
    *topk_total_luma = sum_luma;
    *topk_total_pixel_num = sum_size;
}

xmedia_s32 svp_cal_pd_fd_luma(detect_param *param, const xmedia_svp_input_image *input_image,
                                                xmedia_svp_detect_result_info *result, xmedia_isp_smart_info *roi_info)
{
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    xmedia_u32 frame_size;
    xmedia_u8 *buf_virt_y = XMEDIA_NULL;
    xmedia_u32 sum_luma = 0;
    xmedia_u32 sum_size = 0;

    frame_size = ((input_image->frame->frame.stride.y_stride) * (input_image->frame->frame.height) * SVP_YUV_SIZE)
        >> SVP_MOV_ACCURACY_ONE;
    if (frame_size == 0) {
        SVP_TRACE(MODULE_DBG_NOTICE, "mmap frame size can not be 0\n");
        return XMEDIA_FAILURE;
    }
    buf_virt_y = (xmedia_u8 *)xmedia_mmz_map(input_image->frame->frame.addr.y_phy_addr, frame_size, XMEDIA_FALSE);
    if (buf_virt_y == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "mmap failed\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < param->num; i++) {
        if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON) {
            svp_cal_topk_rect_luma(buf_virt_y, input_image, result, &sum_luma, &sum_size);
        }
    }

    if (sum_size != 0) {
        roi_info->roi[SVP_FACE_INDEX].available = XMEDIA_TRUE;
        roi_info->roi[SVP_FACE_INDEX].luma = (sum_luma + (sum_size >> SVP_MOV_ACCURACY_ONE)) / sum_size;
    }

    if (buf_virt_y != XMEDIA_NULL) {
        ret = xmedia_mmz_unmap(buf_virt_y);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "unmap fail\n");
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void svp_get_cal_luma_coef(xmedia_u8 type, svp_rect_cut_coef *rect_cut_coef,
                                                    xmedia_svp_alg_type *alg_type)
{
    if (type == SVP_MODEL_TYPE_FACE) {
        rect_cut_coef->x_coef = SVP_FACE_RECT_FD_X_COEF;
        rect_cut_coef->y_coef = SVP_FACE_RECT_FD_Y_COEF;
        rect_cut_coef->w_coef = SVP_FACE_RECT_FD_W_COEF;
        rect_cut_coef->h_coef = SVP_FACE_RECT_FD_H_COEF;
        *alg_type = XMEDIA_SVP_ALG_TYPE_FACE;
    } else {
        rect_cut_coef->x_coef = SVP_FACE_RECT_PD_X_COEF;
        rect_cut_coef->y_coef = SVP_FACE_RECT_PD_Y_COEF;
        rect_cut_coef->w_coef = SVP_FACE_RECT_PD_W_COEF;
        rect_cut_coef->h_coef = SVP_FACE_RECT_PD_H_COEF;
        *alg_type = XMEDIA_SVP_ALG_TYPE_PERSON;
    }
}

static xmedia_void svp_cut_rect(const xmedia_svp_input_image *input_image, xmedia_svp_detect_result_info *result,
                                        svp_rect_cut_coef *rect_cut_coef, xmedia_video_rect *rect, xmedia_u32 *rect_num,
                                        xmedia_u64 *size_total, xmedia_u8 type)
{
    xmedia_u32 j = 0;
    xmedia_u32 x = 0;
    xmedia_u32 y = 0;
    xmedia_u32 w = 0;
    xmedia_u32 h = 0;
    xmedia_u64 face_size_total = 0;
    xmedia_u32 face_num = 0;
    xmedia_video_rect *rect_cfg;

    rect_cfg = rect;
    for (j = 0; j < result->target_num; j++) {
        if (result->targets->class_type != type) {
            continue;
        }
        if (face_num >= SVP_MAX_CAL_LUMA_RECT_NUM) {
            break;
        }
        w = (xmedia_u32)(fabs(result->targets[j].rect.x1 - result->targets[j].rect.x2));
        h = (xmedia_u32)(fabs(result->targets[j].rect.y1 - result->targets[j].rect.y2));
        x = (xmedia_u32)result->targets[j].rect.x1;
        y = (xmedia_u32)result->targets[j].rect.y1;

        if ((w < SVP_MIN_RECT_WIDTH) || (h < SVP_MIN_RECT_HEIGHT)) {
            continue;
        }

        rect_cfg->x = ((x + w * rect_cut_coef->x_coef / SVP_FACE_RECT_BASE_COEF)
            >> SVP_MOV_ACCURACY_ONE) << SVP_MOV_ACCURACY_ONE;
        rect_cfg->y = ((y + h * rect_cut_coef->y_coef / SVP_FACE_RECT_BASE_COEF)
            >> SVP_MOV_ACCURACY_ONE) << SVP_MOV_ACCURACY_ONE;
        rect_cfg->width = ((w * rect_cut_coef->w_coef / SVP_FACE_RECT_BASE_COEF)
            >> SVP_MOV_ACCURACY_ONE) << SVP_MOV_ACCURACY_ONE;
        rect_cfg->height = ((h * rect_cut_coef->h_coef / SVP_FACE_RECT_BASE_COEF)
            >> SVP_MOV_ACCURACY_ONE) << SVP_MOV_ACCURACY_ONE;

        face_size_total += rect_cfg->width * rect_cfg->height;
        rect_cfg++;
        face_num++;
    }
    *size_total = face_size_total;
    *rect_num = face_num;
}

xmedia_s32 svp_cal_luma_by_vgs(detect_param *param, const xmedia_svp_input_image *input_image,
    xmedia_video_rect *rect, xmedia_u32 rect_num, xmedia_u64 *luma_single)
{
    xmedia_s32 ret;
    xmedia_s32 vgs_handle = -1;
    xmedia_vgs_frame_info vgs_task;
    xmedia_video_rect *rect_cfg;
    xmedia_u64 *luma_single_cfg;

    rect_cfg = rect;
    luma_single_cfg = luma_single;
    memcpy(&(vgs_task.img_in), input_image->frame, sizeof(xmedia_video_frame_info));
    memcpy(&(vgs_task.img_out), input_image->frame, sizeof(xmedia_video_frame_info));
    ret = xmedia_vgs_create_job(&vgs_handle);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "Vgs begin job fail, Error(%#x)\n", ret);
    }
    ret = xmedia_vgs_add_task_luma(vgs_handle,  &vgs_task, rect_cfg, rect_num, luma_single_cfg);
    if  (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "VGS AddLumaTask fail, Error(%#x)\n", ret);
    }

    ret = xmedia_vgs_submit_job(vgs_handle);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "VGS submit fail, Error(%#x)\n", ret);
        xmedia_vgs_cancel_job(vgs_handle);
        return ret;
    }
    ret = xmedia_vgs_wait_job(vgs_handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "VGS wait job fail, Error(%#x)\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 svp_cal_luma(detect_param *param, const xmedia_svp_input_image *input_image,
                                    xmedia_svp_detect_result_info *result, xmedia_u8 type,  xmedia_isp_smart_info *roi_info)
{
    xmedia_u32 i = 0;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u64 luma_total = 0;
    xmedia_u64 size_total = 0;
    xmedia_video_rect *rect;
    xmedia_u64 *luma_single;
    xmedia_u64 *luma_single_cfg;
    xmedia_u32 rect_num = 0;
    svp_rect_cut_coef rect_cut_coef;
    xmedia_svp_alg_type alg_type;

    if (type >= SVP_SMART_CLASS_MAX) {
        return ret;
    }

    rect = (xmedia_video_rect *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_video_rect));
    luma_single = (xmedia_u64 *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_u64));
    luma_single_cfg = luma_single;

    svp_get_cal_luma_coef(type, &rect_cut_coef, &alg_type);

    if (param->type == alg_type) {
        svp_cut_rect(input_image, result, &rect_cut_coef, rect, &rect_num, &size_total, (xmedia_u8)alg_type);
    }

    if  (rect_num == 0) {
        free(luma_single);
        free(rect);
        return ret;
    }

    ret = svp_cal_luma_by_vgs(param, input_image, rect, rect_num, luma_single);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "vgs cal luma fail, Error(%#x)\n", ret);
    }
    for  (i = 0; i < rect_num; i++) {
        luma_total += *luma_single_cfg;
        luma_single_cfg++;
    }
    free(luma_single);
    free(rect);

    if (size_total != 0) {
        roi_info->roi[type].available = XMEDIA_TRUE;
        roi_info->roi[type].luma = (luma_total + (size_total >> SVP_MOV_ACCURACY_ONE)) / size_total;
    }
    return ret;
}

xmedia_s32 svp_update_luma(detect_param *param, xmedia_svp_detect_result_info *result,
                                    const xmedia_svp_input_image *input_image)
{
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    xmedia_u32 svp_vipipe = 0;
    xmedia_isp_smart_info smart_info;

    if (input_image == NULL) {
        return XMEDIA_SUCCESS;
    }

    for (svp_vipipe = 0; svp_vipipe < XMEDIA_SVP_MAX_VI_PIPE_NUM; svp_vipipe++) {
        if (param->smart_ae_enable[svp_vipipe] == XMEDIA_TRUE) {
            if ((input_image->frame->frame.width < param->w) || (input_image->frame->frame.height < param->h)
                || (input_image->frame->frame.stride.y_stride < param->w)
                || (input_image->frame->frame.addr.y_phy_addr == 0)) {
                SVP_TRACE(MODULE_DBG_ERR, "Frame data w:%d  h:%d s:%u \n", input_image->frame->frame.width,
                            input_image->frame->frame.height, input_image->frame->frame.stride.y_stride);
                return XMEDIA_FAILURE;
            }
            for (i = 0; i < SVP_SMART_CLASS_MAX; i++) {
                smart_info.roi[i].enable = XMEDIA_FALSE;
                smart_info.roi[i].available = XMEDIA_FALSE;
                smart_info.roi[i].luma = 0;
            }

            if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON) {
                ret = svp_cal_luma(param, input_image, result, SVP_MODEL_TYPE_PEOPLE, &smart_info);
                if (ret != XMEDIA_SUCCESS) {
                    SVP_TRACE(MODULE_DBG_NOTICE, "cal isp info fail\n");
                    return XMEDIA_FAILURE;
                }
                smart_info.roi[SVP_FACE_INDEX].enable = XMEDIA_FALSE;
                smart_info.roi[SVP_PEOPLE_INDEX].enable = XMEDIA_TRUE;
                xmedia_isp_set_smart_info(svp_vipipe, &smart_info);
            } else if (param->type == XMEDIA_SVP_ALG_TYPE_FACE) {
                ret = svp_cal_luma(param, input_image, result, SVP_MODEL_TYPE_FACE, &smart_info);
                if (ret != XMEDIA_SUCCESS) {
                    SVP_TRACE(MODULE_DBG_NOTICE, "cal isp info fail\n");
                    return XMEDIA_FAILURE;
                }
                smart_info.roi[SVP_FACE_INDEX].enable = XMEDIA_TRUE;
                smart_info.roi[SVP_PEOPLE_INDEX].enable = XMEDIA_FALSE;
                xmedia_isp_set_smart_info(svp_vipipe, &smart_info);
            }
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_float cal_mix_rate(xmedia_svp_rect* region_rect, xmedia_svp_rect* result_rect)
{
    xmedia_float mix_area, result_area;

    mix_area = STD_MAX(0.0f, STD_MIN(region_rect->x2, result_rect->x2) - STD_MAX(region_rect->x1, result_rect->x1)) *
               STD_MAX(0.0f, STD_MIN(region_rect->y2, result_rect->y2) - STD_MAX(region_rect->y1, result_rect->y1));
    if ((mix_area - SVP_EPSILON) <= 0.0f) {
        return 0.0f;
    }

    result_area = STD_MAX(0.0f, result_rect->x2 - result_rect->x1) * STD_MAX(0.0f, result_rect->y2 - result_rect->y1);
    if (mix_area / result_area > 1) {
        return 1.0f;
    }

    return (mix_area / result_area);
}

xmedia_s32 svp_get_roi_result(detect_param *param, xmedia_svp_detect_result_info *result, xmedia_void *other_result)
{
    xmedia_u32 i, j;
    xmedia_svp_rect roi[param->roi.region_num];
    xmedia_svp_rect* region_rect = param->roi.region_rect;
    xmedia_svp_detect_result temp_result = {0};
    xmedia_svp_detect_keypoint_result_info *keypoint_result = XMEDIA_NULL;
    xmedia_u32 result_num = 0;
    xmedia_float mix_rate;

    if ((param == XMEDIA_NULL) || (result == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "param or result is null!\n");
        return XMEDIA_FAILURE;
    }

    if (result->target_num == 0) {
        return XMEDIA_SUCCESS;
    }

    if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT || param->type == XMEDIA_SVP_ALG_TYPE_GESTURE) {
        keypoint_result = (xmedia_svp_detect_keypoint_result_info *)other_result;
    }

    for (i = 0; i < param->roi.region_num; i++) {
        roi[i].x1 = STD_MAX(region_rect[i].x1, 0);
        roi[i].x2 = STD_MIN(region_rect[i].x2, INPUT_DEFAULT_WIDE);
        roi[i].y1 = STD_MAX(region_rect[i].y1, 0);
        roi[i].y2 = STD_MIN(region_rect[i].y2, INPUT_DEFAULT_HIGH);
    }

    for (i = 0; i < result->target_num; i++) {
        for (j = 0; j < param->roi.region_num; j++) {
            mix_rate = cal_mix_rate(&roi[j], &result->targets[i].rect);
            if (mix_rate > param->roi.roi_thres) {
                temp_result = result->targets[i];
                result->targets[result_num] = temp_result;
                if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT || param->type == XMEDIA_SVP_ALG_TYPE_GESTURE) {
                    memcpy(keypoint_result->kpt[result_num], keypoint_result->kpt[i],
                        MAX_DETECT_KEYPOINT_NUM * sizeof(xmedia_svp_keypoint));
                }
                result_num++;
                break;
            }
        }
    }

    if (result->target_num > result_num) {
        for (i = result_num; i < result->target_num; i++) {
            memset(&result->targets[i], 0, sizeof(xmedia_svp_detect_result));
            if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT || param->type == XMEDIA_SVP_ALG_TYPE_GESTURE) {
                memset(keypoint_result->kpt[i], 0, MAX_DETECT_KEYPOINT_NUM * sizeof(xmedia_svp_keypoint));
            }
        }
    }

    result->target_num = result_num;
    if (param->type == XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT || param->type == XMEDIA_SVP_ALG_TYPE_GESTURE) {
        keypoint_result->detect_kpt_num = result_num;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_vgs_resize(const xmedia_video_frame_info *input_frame, xmedia_video_frame_info *output_frame)
{
    xmedia_s32 ret;
    xmedia_s32 vgs_handle;
    xmedia_vgs_frame_info vgs_task;

    memset(&vgs_task, 0, sizeof(vgs_task));
    ret = xmedia_vgs_init();
    if(ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_vgs_init failed !\n");
        return ret;
    }

    ret = xmedia_vgs_create_job(&vgs_handle);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_ERR, "XMEDIA_API_VGS_BeginJob failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    memcpy(&vgs_task.img_in, input_frame, sizeof(xmedia_video_frame_info));
    memcpy(&vgs_task.img_out, output_frame, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_add_task_scale(vgs_handle, &vgs_task, XMEDIA_VIDEO_SCALE_MODE_NORMAL);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(vgs_handle);
        SVP_TRACE(MODULE_DBG_ERR, "XMEDIA_API_VGS_AddScaleTask failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(vgs_handle);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(vgs_handle);
        SVP_TRACE(MODULE_DBG_ERR, "vgs submit failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(vgs_handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vgs wait job failed %#x!\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void svp_img_transfer(const svp_cv_image *img, xmedia_video_frame_info *frame_info, xmedia_u64 phy_addr,
                                            xmedia_void *vir_addr) {
    xmedia_u32 stride;

    memset(frame_info, 0, sizeof(xmedia_video_frame_info));

    frame_info->frame.width = img->width;
    frame_info->frame.height = img->hight;
    frame_info->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;

    stride = (img->width + 15) / 16 * 16;

    frame_info->frame.stride.y_stride = stride;
    frame_info->frame.stride.c_stride= stride;

    frame_info->frame.addr.y_phy_addr = phy_addr;
    frame_info->frame.addr.c_phy_addr = phy_addr + stride * img->hight;

    return;
}

xmedia_s32 svp_img_resize(const svp_cv_image *input_img, svp_cv_image *output_img) 
{
    xmedia_s32 i;
    xmedia_s32 ret;
    xmedia_u32 stride;
    xmedia_u32 input_len;
    xmedia_u32 output_len;
    xmedia_u64 input_phyaddr;
    xmedia_u64 output_phyaddr;
    xmedia_void *input_viraddr;
    xmedia_void *output_viraddr;
    xmedia_video_frame_info input_frame;
    xmedia_video_frame_info output_frame;

    if ((XMEDIA_NULL == input_img) || (XMEDIA_NULL == output_img)) {
        SVP_TRACE(MODULE_DBG_ERR, "input or output is NULL!\n");
        return XMEDIA_FAILURE;
    }

    stride = (input_img->width + 15) / 16 * 16;
    input_len = stride * input_img->hight * 3 / 2;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "svp_input_img", &input_phyaddr, &input_viraddr, input_len);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_ERR, "svp_mmz_alloc_and_map failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    if (input_img->width < stride) {
        xmedia_s32 y_line_start = 0;
        xmedia_s32 uv_line_start = stride * input_img->hight;
        xmedia_s32 y_index = 0;
        xmedia_s32 uv_index = 0;

        for (i = 0; i < input_img->hight; i++) {
            memcpy((xmedia_char *)input_viraddr + y_line_start, input_img->img_buffer[0] + y_index, input_img->width);
            y_line_start += stride;
            y_index += input_img->width;

            if (0 == (i & 1)) {
                memcpy((xmedia_char *)input_viraddr + uv_line_start,input_img->img_buffer[1] + uv_index,
                        input_img->width);
                uv_line_start += stride;
                uv_index += input_img->width;
            }
        }
    } else {
        memcpy((xmedia_char *)input_viraddr, input_img->img_buffer[0], input_img->width * input_img->hight);
        memcpy((xmedia_char *)input_viraddr + input_img->width * input_img->hight, input_img->img_buffer[1],
               input_img->width * input_img->hight / 2);
    }

    svp_img_transfer(input_img, &input_frame, input_phyaddr, input_viraddr);

    output_len = output_img->width * output_img->hight * 3 / 2;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "svp_output_img", &output_phyaddr, &output_viraddr, output_len);
    if (XMEDIA_SUCCESS != ret) {
        svp_mmz_unmap_and_free(input_phyaddr, input_viraddr);
        SVP_TRACE(MODULE_DBG_ERR, "svp_mmz_alloc_and_map failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    svp_img_transfer(output_img, &output_frame, output_phyaddr, output_viraddr);

    ret = svp_vgs_resize(&input_frame, &output_frame);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_ERR, "svp_vgs_resize failed!\n");
        svp_mmz_unmap_and_free(input_phyaddr, input_viraddr);
        svp_mmz_unmap_and_free(output_phyaddr, output_viraddr);
 
        return XMEDIA_FAILURE;
    }

    memcpy(output_img->img_buffer[0], (xmedia_char *)output_viraddr, output_img->width * output_img->hight);
    memcpy(output_img->img_buffer[1], (xmedia_char *)output_viraddr + output_img->width * output_img->hight,
           output_img->width * output_img->hight / 2);

    svp_mmz_unmap_and_free(input_phyaddr, input_viraddr);
    svp_mmz_unmap_and_free(output_phyaddr, output_viraddr);

    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_img_crop(const svp_cv_image *input_img, svp_cv_image *output_img, xmedia_u32 x1, xmedia_u32 y1,
                                xmedia_u32 x2, xmedia_u32 y2)
{
    xmedia_s32 i;
    xmedia_s32 input_stride;
    xmedia_s32 y_index;
    xmedia_s32 uv_index;
    xmedia_s32 crop_y_line_start;
    xmedia_s32 crop_uv_line_start;

    if ((XMEDIA_NULL == input_img) || (XMEDIA_NULL == output_img)) {
        SVP_TRACE(MODULE_DBG_ERR, "input or output is NULL!\n");
        return XMEDIA_FAILURE;
    }

    if ((x1 >= x2) || (y1 >= y2) || (x2 > input_img->width) || (y2 > input_img->hight)) {
        SVP_TRACE(MODULE_DBG_ERR, "input w&h[%d %d] corp[(%d, %d), (%d, %d)] is ill!\n",
                        input_img->width, input_img->hight, x1, y1, x2, y2);
        return XMEDIA_FAILURE;
    }

    input_stride = input_img->width;
    crop_y_line_start = y1 * input_stride;
    crop_uv_line_start = y1 * input_stride / 2;

    output_img->width = x2 - x1;
    output_img->hight = y2 - y1;

    y_index = 0;
    uv_index = 0;
    for (i = 0; i < output_img->hight; i++) {
        memcpy(output_img->img_buffer[0] + y_index,
        input_img->img_buffer[0] + crop_y_line_start + x1, output_img->width);
        crop_y_line_start += input_stride;
        y_index += output_img->width;

        if (0 == (i & 1)) {
            memcpy(output_img->img_buffer[1] + uv_index,
                   input_img->img_buffer[1] + crop_uv_line_start + x1, output_img->width);
            crop_uv_line_start += input_stride;
            uv_index += output_img->width;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ive_sobel_uninit(ive_sobel_attr *sobel_attr)
{
    if (sobel_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "null ptr, ive_sobel_uninit failed ! \n");
    }

    if (sobel_attr->dst_img.au64viraddr[0] != 0) {
        (xmedia_void)svp_mmz_unmap_and_free(sobel_attr->dst_img.au64phyaddr[0],
                                           (xmedia_void *)(xmedia_ulong)sobel_attr->dst_img.au64viraddr[0]);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ive_sobel_init(ive_sobel_attr *sobel_attr)
{
    xmedia_s32 ret;
    xmedia_u32 sobel_output_size = 0;
    xmedia_s8 as8Mask[25] = {0, 0, 0, 0, 0,
                             0, -1, 0, 1, 0,
                             0, -2, 0, 2, 0,
                             0, -1, 0, 1, 0,
                             0, 0, 0, 0, 0};

    sobel_attr->stSobelCtrl.en_out_ctrl = XMEDIA_IVE_SOBEL_OUT_CTRL_HOR;
    memcpy(sobel_attr->stSobelCtrl.as8_mask, as8Mask, 25);
    sobel_attr->dst_img.en_type = XMEDIA_IVE_IMAGE_TYPE_S16C1;
    sobel_attr->dst_img.u32width = FR_ADAPT_SOBEL_INPUT;
    sobel_attr->dst_img.u32height = FR_ADAPT_SOBEL_INPUT;
    sobel_attr->dst_img.au32stride[0] = FR_ADAPT_SOBEL_INPUT;
    sobel_attr->sobel_thres = FR_IVE_SOBLE_DEFAULT;
    sobel_output_size = sobel_attr->dst_img.u32width * sobel_attr->dst_img.u32height * 2;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "sobel_buf", &sobel_attr->dst_img.au64phyaddr[0],
                                (xmedia_void **)&sobel_attr->dst_img.au64viraddr[0], sobel_output_size);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_mmz_alloc_and_map  failed ! \n");
        return ret;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ive_sobel_proc(ive_sobel_attr *sobel_attr, svp_cv_image input_img,
                           xmedia_u64 src_phyaddr, xmedia_s32 *ave_gradient)
{
    xmedia_s32 ret;
    xmedia_ive_handle ive_handle;
    xmedia_bool bBlock = XMEDIA_TRUE;
    xmedia_bool bFinish = XMEDIA_FALSE;
    xmedia_bool bInstant = XMEDIA_TRUE;
    xmedia_ive_src_image_s src_img;
    xmedia_s16 *p;
    xmedia_s32 sum = 0;
    xmedia_s32 area_size;

    src_img.en_type = XMEDIA_IVE_IMAGE_TYPE_U8C1;
    src_img.u32width = FR_ADAPT_SOBEL_INPUT;
    src_img.u32height = FR_ADAPT_SOBEL_INPUT;
    src_img.au32stride[0] = FR_ADAPT_SOBEL_INPUT;
    src_img.au64viraddr[0] = (xmedia_ulong)input_img.img_buffer[0];
    src_img.au64phyaddr[0] = src_phyaddr;
    area_size = FR_ADAPT_SOBEL_INPUT * FR_ADAPT_SOBEL_INPUT;

    ret = xmedia_ive_sobel(&ive_handle, &src_img, &sobel_attr->dst_img, NULL, &sobel_attr->stSobelCtrl, bInstant);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "XMEDIA_API_IVE_Sobel failed !\n");
    }

    ret = xmedia_ive_query(ive_handle, &bFinish, bBlock);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret)
    {
        usleep(100);
        ret = xmedia_ive_query(ive_handle, &bFinish, bBlock);
    }
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "XMEDIA_API_IVE_Sobel failed !\n");
        return XMEDIA_FAILURE;
    }

    p = (xmedia_s16 *)(xmedia_ulong)sobel_attr->dst_img.au64viraddr[0];
    for (int i = 0; i < src_img.u32width * src_img.u32height; i++) {
        sum += abs(p[i]);
    }
    *ave_gradient = sum / area_size;

    return XMEDIA_SUCCESS;
}

xmedia_s32 ive_crop(svp_ive_img src_img, svp_ive_img dst_img, xmedia_u32 w_offset, xmedia_u32 h_offset)
{
    xmedia_s32 ret;
    xmedia_ive_handle ive_handle;
    xmedia_ive_data_s     st_src_dma;
    xmedia_ive_dst_data_s st_dst_dma;
    xmedia_ive_dma_ctrl_s dma_ctrl;
    xmedia_bool b_instant = XMEDIA_FALSE;
    xmedia_bool b_block = XMEDIA_TRUE;
    xmedia_bool b_finish = XMEDIA_FALSE;
    // dma y
    st_src_dma.u32width  = dst_img.width;
    st_src_dma.u32height = dst_img.hight;
    st_src_dma.u32stride  = src_img.width;
    st_src_dma.u64phyaddr = src_img.img_addr + (w_offset + h_offset * st_src_dma.u32stride);
    st_src_dma.u64viraddr = 0;

    st_dst_dma.u32width  = dst_img.width;
    st_dst_dma.u32height = dst_img.hight;
    st_dst_dma.u32stride = dst_img.width;
    st_dst_dma.u64phyaddr = dst_img.img_addr;
    st_dst_dma.u64viraddr = 0;

    dma_ctrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;
    b_instant = XMEDIA_FALSE;
    ret = xmedia_ive_dma(&ive_handle, &st_src_dma, &st_dst_dma, &dma_ctrl, b_instant);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_ive_dma failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret)
    {
        usleep(100);
        ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    }

    xmedia_ive_data_s     st_src_dma_2;
    xmedia_ive_dst_data_s st_dst_dma_2;
    // dma uv
    st_src_dma_2.u32width  = dst_img.width;
    st_src_dma_2.u32height = dst_img.hight / 2;
    st_src_dma_2.u32stride  = src_img.width;
    st_src_dma_2.u64phyaddr = src_img.img_addr + (src_img.hight * st_src_dma_2.u32stride) +
        (w_offset + h_offset / 2 * st_src_dma.u32stride);
    st_src_dma_2.u64viraddr = 0;

    st_dst_dma_2.u32width  = dst_img.width;
    st_dst_dma_2.u32height = dst_img.hight / 2;
    st_dst_dma_2.u32stride = dst_img.width;
    st_dst_dma_2.u64phyaddr = dst_img.img_addr + (dst_img.width * dst_img.hight);
    st_dst_dma_2.u64viraddr = 0;

    dma_ctrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;
    b_instant = XMEDIA_TRUE;
    ret = xmedia_ive_dma(&ive_handle, &st_src_dma_2, &st_dst_dma_2, &dma_ctrl, b_instant);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_ive_dma failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret)
    {
        usleep(100);
        ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_ive_padding(svp_ive_img src_img, svp_ive_img dst_img, xmedia_u32 right, xmedia_u32 top)
{
    xmedia_s32 ret;
    xmedia_ive_handle ive_handle;
    xmedia_ive_dma_ctrl_s dma_ctrl;
    xmedia_bool b_instant = XMEDIA_FALSE;
    xmedia_bool b_block = XMEDIA_TRUE;
    xmedia_bool b_finish = XMEDIA_FALSE;

    // dma y
    xmedia_ive_data_s     st_src_dma;
    xmedia_ive_dst_data_s st_dst_dma;

    st_src_dma.u32width  = src_img.width;
    st_src_dma.u32height = src_img.hight;
    st_src_dma.u32stride  = src_img.width;
    st_src_dma.u64phyaddr = src_img.img_addr;
    st_src_dma.u64viraddr = 0;

    st_dst_dma.u32width  = src_img.width;
    st_dst_dma.u32height = src_img.hight;
    st_dst_dma.u32stride = dst_img.width;
    st_dst_dma.u64phyaddr = dst_img.img_addr + (top * st_dst_dma.u32stride + right);
    st_dst_dma.u64viraddr = 0;

    dma_ctrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;
    b_instant = XMEDIA_FALSE;
    ret = xmedia_ive_dma(&ive_handle, &st_src_dma, &st_dst_dma, &dma_ctrl, b_instant);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_ive failed!\n");
        return XMEDIA_FAILURE;
    }

    ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret)
    {
        usleep(100);
        ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    }

    // dma uv
    xmedia_ive_data_s     st_src_dma_2;
    xmedia_ive_dst_data_s st_dst_dma_2;

    st_src_dma_2.u32width  = src_img.width;
    st_src_dma_2.u32height = src_img.hight / 2;
    st_src_dma_2.u32stride  = src_img.width;
    st_src_dma_2.u64phyaddr = src_img.img_addr + (src_img.hight * st_src_dma_2.u32stride);
    st_src_dma_2.u64viraddr = 0;

    st_dst_dma_2.u32width  = src_img.width;
    st_dst_dma_2.u32height = src_img.hight / 2;
    st_dst_dma_2.u32stride = dst_img.width;
    st_dst_dma_2.u64phyaddr = dst_img.img_addr + (dst_img.hight * st_dst_dma_2.u32stride) + (right + top / 2 * st_dst_dma_2.u32stride);
    st_dst_dma_2.u64viraddr = 0;

    dma_ctrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;
    b_instant = XMEDIA_TRUE;
    ret = xmedia_ive_dma(&ive_handle, &st_src_dma_2, &st_dst_dma_2, &dma_ctrl, b_instant);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_ive failed!\n");
        return XMEDIA_FAILURE;
    }

    ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret)
    {
        usleep(100);
        ret = xmedia_ive_query(ive_handle, &b_finish, b_block);
    }

    return XMEDIA_SUCCESS;
}


xmedia_s8 intersection(Line l1, Line l2)
{
    //快速排斥实验
    if ((l1.x1 > l1.x2 ? l1.x1 : l1.x2) < (l2.x1 < l2.x2 ? l2.x1 : l2.x2) ||
        (l1.y1 > l1.y2 ? l1.y1 : l1.y2) < (l2.y1 < l2.y2 ? l2.y1 : l2.y2) ||
        (l2.x1 > l2.x2 ? l2.x1 : l2.x2) < (l1.x1 < l1.x2 ? l1.x1 : l1.x2) ||
        (l2.y1 > l2.y2 ? l2.y1 : l2.y2) < (l1.y1 < l1.y2 ? l1.y1 : l1.y2))
    {
        return -1;
    }

    //跨立实验
    if ((((l1.x1 - l2.x1)*(l2.y2 - l2.y1) - (l1.y1 - l2.y1)*(l2.x2 - l2.x1))*
        ((l1.x2 - l2.x1)*(l2.y2 - l2.y1) - (l1.y2 - l2.y1)*(l2.x2 - l2.x1))) > 0 ||
        (((l2.x1 - l1.x1)*(l1.y2 - l1.y1) - (l2.y1 - l1.y1)*(l1.x2 - l1.x1))*
        ((l2.x2 - l1.x1)*(l1.y2 - l1.y1) - (l2.y2 - l1.y1)*(l1.x2 - l1.x1))) > 0)
    {
        return -1;
    }
    return 0;
}

xmedia_s32 copy_result_data(xmedia_svp_detect_result_info* svp_result,xmedia_svp_detect_result_info copydata)
{
    for (xmedia_u8 t = 0; t < copydata.target_num; t++)
    {
        svp_result->targets[svp_result->target_num] = copydata.targets[t];
        svp_result->target_num++;
    }
    return XMEDIA_SUCCESS;
}

//计算向量叉
xmedia_double cross_product(xmedia_vector v1,xmedia_vector v2)
{
    return v1.x * v2.y - v2.x * v1.y;
}

//向量点乘
xmedia_float dot_product(xmedia_vector v1,xmedia_vector v2)
{
    return v1.x * v2.x + v1.y* v2.y;
}

xmedia_float svp_iou_with_box1(xmedia_svp_detect_result *box1, xmedia_svp_detect_result *box2)
{
    xmedia_float area1;
    xmedia_float mix_area;

    mix_area = STD_MAX(0.0f, STD_MIN(box1->rect.x2, box2->rect.x2) -
                          STD_MAX(box1->rect.x1, box2->rect.x1)) *
               STD_MAX(0.0f, STD_MIN(box1->rect.y2, box2->rect.y2) -
                          STD_MAX(box1->rect.y1, box2->rect.y1));
    if ((mix_area - SVP_EPSILON) <= 0.0f) {
        return 0.0f;
    }
    area1 = (box1->rect.x2 - box1->rect.x1) * (box1->rect.y2 - box1->rect.y1);

    return (mix_area / area1);
}
