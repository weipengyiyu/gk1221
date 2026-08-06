#include "pack_detect.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors pack_anchors = {
    .anchors = {{{12.0f, 10.0f}, {24.0f, 20.0f}, {39.0f, 35.0f}},
               {{59.0f, 47.0f}, {75.0f, 70.0f}, {113.0f, 87.0f}},
               {{195.0f, 153.0f}, {231.0f, 250.0f}, {344.0f, 324.0f}}},
    .layer_num = LAYER_MIN_NUM,
};

// bytetracker id flag
static xmedia_s32 g_pack_tracker_idx = -1;
static xmedia_bool g_pack_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_pack_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_PACK;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 pack_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *)handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;
    param->anchors = pack_anchors;

    ret = detect_init(param, XMEDIA_SVP_ALG_TYPE_PACK, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 pack_deinit(xmedia_void *handle)
{
    xmedia_s32 ret;
    detect_param *param = (detect_param *)handle;

    ret = detect_deinit(param);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deinit detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 pack_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32 i, j;
    xmedia_s32 ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param *param = (detect_param *)handle;

    ret = detect_process(param, image, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "pack detection process error.\n");
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < result->target_num; i++) {
        detect_pack_get_class_id(&result->targets[i]);
    }

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_pack_tracker_idx, g_pack_id_flag);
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

static xmedia_s32 pack_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *)handle, ex_attr);
}

static xmedia_s32 pack_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *)handle, ex_attr);
}

xmedia_s32 detect_pack_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, " pack detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_mod_init)pack_init;
    mod->deinit = (xmedia_svp_mod_deinit)pack_deinit;
    mod->process = (xmedia_svp_mod_process)pack_process;
    mod->set_attr = (xmedia_svp_mod_setattr)pack_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr)pack_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_pack_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    CFREE(mod->param);

    return XMEDIA_SUCCESS;
}

