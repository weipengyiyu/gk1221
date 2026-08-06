#include "non_motorized_vehicle_detect.h"

static xmedia_svp_detect_anchors nmv_anchors_three = {
    .layer_num = LAYER_MIN_NUM,
    .anchors = {{{16.0f, 13.0f}, {30.0f, 24.0f}, {48.0f, 37.0f}},
                {{75.0f, 59.0f}, {117.0f, 99.0f}, {181.0f, 161.0f}},
                {{298.0f, 243.0f}, {197.0f, 384.0f}, {327.0f, 579.0f}}},
};

static xmedia_s32  g_nmv_tracker_idx = -1;
static xmedia_bool g_nmv_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

static xmedia_void detect_non_motorized_vehicle_get_class_id(xmedia_svp_detect_result *detect_result)
{
    if (detect_result->class_type == 0) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_BIKE;
    } else if (detect_result->class_type == 1) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_BIKER;
    } else if (detect_result->class_type == 2) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MOTOR;
    } else if (detect_result->class_type == 3) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MOTORER;
    } else if (detect_result->class_type == 4) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_TRICYCLE;
    } else if (detect_result->class_type == 5) {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_TRICYCLER;
    } else {
        detect_result->class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
    }
}

static xmedia_s32 nmv_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *) handle;
    set_default_detect_param(param);
    param->w = INPUT_DEFAULT_WIDE;
    param->h = INPUT_DEFAULT_HIGH;
    param->num = DETECTION_MODEL_SIX;
    param->anchors = nmv_anchors_three;

    ret = detect_init(param, XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE, model, param->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "init detect model failed !\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 nmv_deinit(xmedia_void *handle)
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

static xmedia_s32 nmv_process(xmedia_void *handle, const xmedia_svp_input_image *image_small,
                                xmedia_svp_detect_result_info *result)
{
    xmedia_u32  i, j;
    xmedia_s32  ret;
    xmedia_svp_detect_result_info result_temp;
    detect_param *param = (detect_param *) handle;
    /*
    void * input_data_small;
    input_data_small = (xmedia_void*)xmedia_mmz_map(image_small->frame->frame.addr.y_phy_addr,
                                                    (image_small->frame->frame.stride.y_stride) *
                                                    (image_small->frame->frame.height) * 3/2,
                                                    XMEDIA_FALSE);
    FILE *fp_002 = fopen("small_face_360p.bin", "wb");
    fwrite(input_data_small, 640*360*3/2, 1, fp_002);
    fclose(fp_002);
    */
    ret = detect_process(param, image_small, result, param->anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "nmv detection process error.\n");
        return XMEDIA_FAILURE;
    }
    
    for (i = 0; i < result->target_num; i++) {
        detect_non_motorized_vehicle_get_class_id(&result->targets[i]);
    }

    if (param->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(result, &param->tracklet, param, &g_nmv_tracker_idx, g_nmv_id_flag);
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

static xmedia_s32 nmv_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *) handle, ex_attr);
}

static xmedia_s32 nmv_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *) handle, ex_attr);
}

xmedia_s32 detect_non_motorized_vehicle_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "non_motorized vehicle detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

  //  g_nmv_tracker_idx = -1;
  //  memset(g_nmv_id_flag, 0, sizeof(xmedia_bool) * XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);

    detect_param *param = (detect_param *) calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *) param;
    mod->init = (xmedia_svp_mod_init) nmv_init;
    mod->deinit = (xmedia_svp_mod_deinit) nmv_deinit;
    mod->process = (xmedia_svp_mod_process) nmv_process;
    mod->set_attr = (xmedia_svp_mod_setattr) nmv_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr) nmv_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_non_motorized_vehicle_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);
  //  g_nmv_tracker_idx = -1;
  //  memset(g_nmv_id_flag, 0, sizeof(xmedia_bool) * XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT);

    return XMEDIA_SUCCESS;
}
