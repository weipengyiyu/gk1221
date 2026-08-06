#include "fireworks_detect.h"

static xmedia_svp_detect_anchors fwd_anchors_four = {
    .layer_num = LAYER_NUM_FOUR,
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
                {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
                {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
                {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
};

static xmedia_s32  g_fwd_tracker_idx = -1;
static xmedia_bool g_fwd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_fireworks_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_FIREWORKS_FIRE;
    } else if (detect_result->class_type == 1) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_FIREWORKS_SMOKE;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 fwd_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *) handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_DOUBLE;
    param->anchors = fwd_anchors_four;

    ret = detect_init(param, XMEDIA_SVP_ALG_TYPE_FIREWORKS, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 fwd_deinit(xmedia_void *handle)
{
    xmedia_s32 ret;
    detect_param *param = (detect_param *) handle;

    ret = detect_deinit(param);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deinit detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 fwd_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32 i, j;
    xmedia_s32 ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param *param = (detect_param *) handle;

    ret = detect_process(param, image, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "fireworks detection process error.\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < result->target_num; i++) {
        detect_fireworks_get_class_id(&result->targets[i]);
    }

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_fwd_tracker_idx, g_fwd_id_flag);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "yolo detector npu bytetracker failed, ret=0x%x\n", ret);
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

static xmedia_s32 fwd_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *) handle, ex_attr);
}

static xmedia_s32 fwd_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *) handle, ex_attr);
}

xmedia_s32 detect_fireworks_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "fireworks detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    g_fwd_tracker_idx = -1;
    memset(g_fwd_id_flag, 0, sizeof(xmedia_bool) * XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);

    detect_param *param = (detect_param *) calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *) param;
    mod->init = (xmedia_svp_mod_init) fwd_init;
    mod->deinit = (xmedia_svp_mod_deinit) fwd_deinit;
    mod->process = (xmedia_svp_mod_process) fwd_process;
    mod->set_attr = (xmedia_svp_mod_setattr) fwd_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr) fwd_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_fireworks_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);
    g_fwd_tracker_idx = -1;
    memset(g_fwd_id_flag, 0, sizeof(xmedia_bool) * XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);

    return XMEDIA_SUCCESS;
}
