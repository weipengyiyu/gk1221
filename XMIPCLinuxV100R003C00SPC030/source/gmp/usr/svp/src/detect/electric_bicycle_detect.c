#include "electric_bicycle_detect.h"

static xmedia_svp_detect_anchors ebd_anchors_four = {
    .layer_num = LAYER_NUM_FOUR,
    .anchors = {{{8.0f, 9.0f}, {15.0f, 17.0f}, {19.0f, 29.0f}},
                {{32.0f, 25.0f}, {31.0f, 49.0f}, {56.0f, 42.0f}},
                {{50.0f, 82.0f}, {89.0f, 139.0f}, {95.0f, 71.0f}},
                {{177.0f, 131.0f}, {161.0f, 235.0f}, {313.0f, 307.0f}}},
};

static xmedia_s32  g_ebd_tracker_idx = -1;
static xmedia_bool g_ebd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_electric_bicycle_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_ELECTRIC_BICYCLE;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 ebd_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *) handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;
    param->anchors = ebd_anchors_four;

    ret = detect_init(param, XMEDIA_SVP_ALG_TYPE_HEAD, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ebd_deinit(xmedia_void *handle)
{
    xmedia_s32    ret;
    detect_param *param = (detect_param *) handle;

    ret = detect_deinit(param);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deinit detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 ebd_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32            i, j;
    xmedia_s32            ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param         *param = (detect_param *) handle;

    ret = detect_process(param, image, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "head detection process error.\n");
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < result->target_num; i++) {
        detect_electric_bicycle_get_class_id(&result->targets[i]);
    }

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_ebd_tracker_idx, g_ebd_id_flag);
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

static xmedia_s32 ebd_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *) handle, ex_attr);
}

static xmedia_s32 ebd_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *) handle, ex_attr);
}

xmedia_s32 detect_electric_bicycle_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "electric bicycle detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *) calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *) param;
    mod->init = (xmedia_svp_mod_init) ebd_init;
    mod->deinit = (xmedia_svp_mod_deinit) ebd_deinit;
    mod->process = (xmedia_svp_mod_process) ebd_process;
    mod->set_attr = (xmedia_svp_mod_setattr) ebd_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr) ebd_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_electric_bicycle_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);

    return XMEDIA_SUCCESS;
}
