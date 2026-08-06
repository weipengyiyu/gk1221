#include "person_detect.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors pd_anchors_four = {
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
               {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
               {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
               {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

#if 0
static xmedia_svp_detect_anchors pd_anchors_min = {
    .anchors = {{{10.0f, 23.0f}, {16.0f, 39.0f}, {23.0f, 56.0f}},
               {{34.0f, 79.0f}, {55.0f, 116.0f}, {93.0f, 178.0f}},
               {{153.0f, 252.0f}, {238.0f, 344.0f}, {389.0f, 397.0f}}},
    .layer_num = LAYER_MIN_NUM,
};
#endif

// bytetracker id flag
static xmedia_s32 g_pd_tracker_idx = -1;
static xmedia_bool g_pd_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_person_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_PERSON;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 pd_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *)handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SINGLE;
    param->anchors = pd_anchors_four;
    //param->anchors = pd_anchors_min;

    ret = detect_init(param, model->alg_type, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return ret;
}

static xmedia_s32 pd_deinit(xmedia_void *handle)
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

static xmedia_s32 pd_process(xmedia_void *handle, const xmedia_svp_input_image *image, xmedia_svp_detect_result_info *result)
{
    xmedia_u32 i, j;
    xmedia_s32 ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param *param = (detect_param *)handle;

    ret = detect_process(param, image, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "person detection process error.\n");
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < result->target_num; i++) {
        detect_person_get_class_id(&result->targets[i]);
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

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_pd_tracker_idx, g_pd_id_flag);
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

static xmedia_s32 pd_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *)handle, ex_attr);
}

static xmedia_s32 pd_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *)handle, ex_attr);
}

xmedia_s32 detect_person_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "person detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_mod_init)pd_init;
    mod->deinit = (xmedia_svp_mod_deinit)pd_deinit;
    mod->process = (xmedia_svp_mod_process)pd_process;
    mod->set_attr = (xmedia_svp_mod_setattr)pd_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr)pd_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_person_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);

    return XMEDIA_SUCCESS;
}
