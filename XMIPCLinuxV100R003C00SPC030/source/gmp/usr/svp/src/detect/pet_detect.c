#include "pet_detect.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors pet_anchors = {
    .anchors = {{{19.0f, 16.0f}, {38.0f, 33.0f}, {49.0f, 36.0f}},
               {{67.0f, 68.0f}, {98.0f, 73.0f}, {134.0f, 137.0f}},
               {{262.0f, 116.0f}, {218.0f, 219.0f}, {374.0f, 187.0f}},
               {{357.0f, 318.0f}, {543.0f, 229.0f}, {598.0f, 345.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

// add bytetracker id flag
static xmedia_s32 g_ptd_tracker_idx = -1;
static xmedia_bool g_ptd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_pet_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_PET;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 pet_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *)handle;

    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;
    param->anchors = pet_anchors;

    memset(&param->tracklet, 0, sizeof(svp_tracklet));

    ret = detect_init(param, XMEDIA_SVP_ALG_TYPE_PET, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 pet_deinit(xmedia_void *handle)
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

static xmedia_s32 pet_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32 i, j;
    xmedia_s32 ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param *param = (detect_param *)handle;

    ret = detect_process(param, image, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "pet detection process error.\n");
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < result->target_num; i++) {
        detect_pet_get_class_id(&result->targets[i]);
    }

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_ptd_tracker_idx, g_ptd_id_flag);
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

static xmedia_s32 pet_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *)handle, ex_attr);
}

static xmedia_s32 pet_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *)handle, ex_attr);
}

xmedia_s32 detect_pet_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "pet detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);

    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_mod_init)pet_init;
    mod->deinit = (xmedia_svp_mod_deinit)pet_deinit;
    mod->process = (xmedia_svp_mod_process)pet_process;
    mod->set_attr = (xmedia_svp_mod_setattr)pet_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr)pet_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_pet_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }

    free(mod->param);

    return XMEDIA_SUCCESS;
}
