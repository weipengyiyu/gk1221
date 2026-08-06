#include "face_detect.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors fd_anchors = {
    .anchors = {{{6.0f, 7.0f}, {9.0f, 11.0f}, {13.0f, 16.0f}},
               {{18.0f, 23.0f}, {26.0f, 33.0f}, {37.0f, 47.0f}},
               {{54.0f, 67.0f}, {77.0f, 104.0f}, {112.0f, 154.0f}},
               {{174.0f, 238.0f}, {258.0f, 355.0f}, {455.0f, 568.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

// bytetracker id flag
static xmedia_s32 g_fd_tracker_idx = -1;
static xmedia_bool g_fd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_face_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_FACE;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 fd_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    detect_param *param = (detect_param *)handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;
    param->anchors = fd_anchors;

    return detect_init(param, XMEDIA_SVP_ALG_TYPE_FACE, model, param->anchors.layer_num);
}

static xmedia_s32 fd_deinit(xmedia_void *handle)
{
    return detect_deinit((detect_param *) handle);
}

static xmedia_s32 fd_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32 i, j;
    xmedia_s32 ret;
    xmedia_u32 target_num_temp;
    xmedia_svp_detect_result_info result_temp;
    xmedia_float width,height;
    detect_param *param = (detect_param *)handle;

    memset(&result_temp, 0, sizeof(xmedia_svp_detect_result_info));
    ret = detect_process(param, image, &result_temp, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "face detection process error.\n");
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < result_temp.target_num; i++) {
        detect_face_get_class_id(&result_temp.targets[i]);
    }
    target_num_temp = result_temp.target_num;

    // 限制人脸框宽高比例范围在[2/3, 3/2]
    for (i = 0; i < result_temp.target_num; i++) {
        if (result_temp.targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_FACE) {
            width = fabs(result_temp.targets[i].rect.x1 - result_temp.targets[i].rect.x2);
            height = fabs(result_temp.targets[i].rect.y1 - result_temp.targets[i].rect.y2);
            if (((width / height) < SVP_W_RATIO_H_LIMIT_LOW) || ((width / height) > SVP_W_RATIO_H_LIMIT_HIGH)) {
                result_temp.targets[i].detect_score = 0.0f;
                target_num_temp--;
            }
        }
    }
    result->target_num = target_num_temp;

    for (i = 0, j = 0; i < result_temp.target_num; i++) {
        if (result_temp.targets[i].detect_score > SVP_EPSILON) {
            result->targets[j++] = result_temp.targets[i];
            if (j == target_num_temp) {
                break;
            }
        }
    }

    if (result->target_num != 0) {
        ret = svp_send_info_to_venc(param, result, image);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "send venc rect failed ! ret=0x%x \n", ret);
        }
        ret = svp_update_luma(param, result, image);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "ai update luma result failed, ret=0x%x\n", ret);
        }
    }

    memset(&result_temp, 0, sizeof(xmedia_svp_detect_result_info));

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_fd_tracker_idx, g_fd_id_flag);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_bytetracker failed, ret=0x%x\n", ret);
        }
    }

    memset(&result_temp, 0, sizeof(xmedia_svp_detect_result_info));
    if ((result->target_num != 0) && (param->movement_result.svp_movement_enable == XMEDIA_TRUE)) {
        ret = svp_detect_movement(&param->movement_result, result, param);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "movement filter failed, ret=0x%x\n", ret);
        }
        for (i = 0, j = 0; i < result->target_num; i++) {
            if (result->targets[i].detect_score - SVP_EPSILON <= 0) {
                continue;
            }
            result_temp.targets[j++] = result->targets[i];
        }
        result_temp.target_num = j;
        memcpy(result, &result_temp, sizeof(xmedia_svp_detect_result_info));
    }

    if ((result->target_num != 0) && (param->roi.enable == XMEDIA_TRUE)) {
        ret = svp_get_roi_result(param, result, XMEDIA_NULL);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "roi filter failed, ret=0x%x\n", ret);
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 fd_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *)handle, ex_attr);
}

static xmedia_s32 fd_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *)handle, ex_attr);
}

xmedia_s32 detect_face_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "face detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);

    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_mod_init)fd_init;
    mod->deinit = (xmedia_svp_mod_deinit)fd_deinit;
    mod->process = (xmedia_svp_mod_process)fd_process;
    mod->set_attr = (xmedia_svp_mod_setattr)fd_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr)fd_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_face_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);

    return XMEDIA_SUCCESS;
}
