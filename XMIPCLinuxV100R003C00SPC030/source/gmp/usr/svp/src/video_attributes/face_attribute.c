#include "face_attribute.h"
#include "video_attribute_nn.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors va_fd_anchors_four = {
    .anchors = {{{6.0f, 7.0f}, {9.0f, 11.0f}, {13.0f, 16.0f}},
               {{18.0f, 23.0f}, {26.0f, 33.0f}, {37.0f, 47.0f}},
               {{54.0f, 67.0f}, {77.0f, 104.0f}, {112.0f, 154.0f}},
               {{174.0f, 238.0f}, {258.0f, 355.0f}, {455.0f, 568.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_svp_detect_anchors va_hd_anchors_four = {
        .anchors = {{{5.0f, 6.0f}, {8.0f, 9.0f}, {16.0f, 18.0f}},
                   {{25.0f, 25.0f}, {36.0f, 37.0f}, {53.0f, 53.0f}},
                   {{84.0f, 83.0f}, {112.0f, 92.0f}, {174.0f, 143.0f}},
                   {{147.0f, 137.0f}, {162.0f, 194.0f}, {258.0f, 213.0f}}},
        .layer_num = LAYER_NUM_FOUR,
};

/**
 * @brief
 * face video attribute need load 7 models,
 * including person、face、face、keypoint、mask、glasses、age、gender.
 * @param handle 人脸视频结构类别属性
 * @param model 复杂组合模型结构体
 *
 */
static xmedia_s32 va_face_init(xmedia_void *handle, const xmedia_svp_fva_model *model)
{
    xmedia_s32 ret;
    video_attribute_param *param = (video_attribute_param *)handle;

    param->model_num = model->model_num;
    param->alg_type = model->alg_type;
    param->debug_file = XMEDIA_NULL;
    param->luma_thres = 20;
    param->face_attr_cnt_thd = 3;
    param->pose_attr.clockwise_thres = 48.0f; //35.0f;
    param->pose_attr.anticlockwise_thres = 48.0f; //35.0f;
    param->pose_attr.left_thres = 50.0f; //35.0f;
    param->pose_attr.right_thres = 50.0f; //35.0f;
    param->pose_attr.upward_thres = 48.0f; //35.0f;
    param->pose_attr.downward_thres = 55.0f; //40.0f;
    param->fva_timeout_reconfirm = FVA_TIMEOUT_RECONFIRM; // 4s
    param->tracker_age_in = HEAD_TRACKER_AGE_IN;


    if (model->save_debug_file_enable == XMEDIA_TRUE) {
        param->debug_file = fopen("debug_info.log", "a+");
        if (param->debug_file == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fopen filed !\n");
            return XMEDIA_FAILURE;
        }
    }
    // person detect init
    xmedia_svp_modules person_detect_model;
    param->person_detect_attr = (detect_param *)calloc(1, sizeof(detect_param));
    // calloc
    set_default_detect_param(param->person_detect_attr);
    param->person_detect_attr->tracklet.enable = XMEDIA_TRUE;
    param->person_detect_attr->tracklet.high_score_thres = 0.5f;
    param->person_detect_attr->tracklet.activated_tracker_thres = -0.2f;
    param->person_detect_attr->tracklet.tracked_tracker_thres = -0.2f;
    param->person_detect_attr->tracklet.unactivated_tracker_thres = -0.2f;
    param->person_detect_attr->tracklet.track_age_thres = 3;
    param->person_detect_attr->num = DETECTION_MODEL_SINGLE;
    param->person_detect_attr->anchors = va_hd_anchors_four;
    param->person_detect_attr->attr.max_target_num = 5;
    person_detect_model.alg_type = XMEDIA_SVP_ALG_TYPE_HEAD;
    person_detect_model.load_mode = model->model_type;
    person_detect_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    person_detect_model.pathname = model->model_info[0].file.pathname;
    person_detect_model.buf = model->model_info[0].mem.buf;
    person_detect_model.len = model->model_info[0].mem.len;
    ret = detect_init(param->person_detect_attr, person_detect_model.alg_type,
                        &person_detect_model, param->person_detect_attr->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init detcet failed ! \n");
        return XMEDIA_FAILURE;
    }
 
    // face detect init
    xmedia_svp_modules face_detect_model;
    param->face_detect_attr = (detect_param *)calloc(1, sizeof(detect_param));
    set_default_detect_param(param->face_detect_attr);
    param->face_detect_attr->tracklet.enable = XMEDIA_FALSE;
    param->face_detect_attr->num = DETECTION_MODEL_SINGLE;
    param->face_detect_attr->anchors = va_fd_anchors_four;
    param->face_detect_attr->attr.max_target_num = 5;
    face_detect_model.alg_type = XMEDIA_SVP_ALG_TYPE_FACE;
    face_detect_model.load_mode = model->model_type;
    face_detect_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    face_detect_model.pathname = model->model_info[1].file.pathname;
    face_detect_model.buf = model->model_info[1].mem.buf;
    face_detect_model.len = model->model_info[1].mem.len;
    ret = detect_init(param->face_detect_attr, face_detect_model.alg_type,
                        &face_detect_model, param->face_detect_attr->anchors.layer_num);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init detcet failed ! \n");
        return XMEDIA_FAILURE;
    }

    // common keypoint init
    xmedia_svp_modules keypoint_model;
    param->common_model_attr[0] = (common_model_param *)calloc(1, sizeof(common_model_param));
    (param->common_model_attr[0])->cpxmode_single_type = XMEDIA_SVP_CPXMODE_KEYPOINT_TYPE;
    keypoint_model.load_mode = model->model_type;
    keypoint_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    keypoint_model.pathname = model->model_info[2].file.pathname;
    keypoint_model.buf = model->model_info[2].mem.buf;
    keypoint_model.len = model->model_info[2].mem.len;
    ret = common_model_init(param->common_model_attr[0], &keypoint_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init keypoint failed ! \n");
        return XMEDIA_FAILURE;
    }

    // common mask init
    xmedia_svp_modules mask_model;
    param->common_model_attr[1] = (common_model_param *)calloc(1, sizeof(common_model_param));
    (param->common_model_attr[1])->cpxmode_single_type = XMEDIA_SVP_CPXMODE_MASK_TYPE;
    mask_model.load_mode = model->model_type;
    mask_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    mask_model.pathname = model->model_info[3].file.pathname; // 第3个模型
    mask_model.buf = model->model_info[3].mem.buf;
    mask_model.len = model->model_info[3].mem.len;
    ret = common_model_init(param->common_model_attr[1], &mask_model); // 第2个公共模型结构体
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init mask failed ! \n");
        return XMEDIA_FAILURE;
    }

    // common glasses init
    xmedia_svp_modules glasses_model;
    param->common_model_attr[2] = (common_model_param *)calloc(1, sizeof(common_model_param));
    (param->common_model_attr[2])->cpxmode_single_type = XMEDIA_SVP_CPXMODE_GLASSES_TYPE;
    glasses_model.load_mode = model->model_type;
    glasses_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    glasses_model.pathname = model->model_info[4].file.pathname;
    glasses_model.buf = model->model_info[4].mem.buf;
    glasses_model.len = model->model_info[4].mem.len;
    ret = common_model_init(param->common_model_attr[2], &glasses_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init glasses failed ! \n");
        return XMEDIA_FAILURE;
    }

    // common age init
    xmedia_svp_modules age_model;
    param->common_model_attr[3] = (common_model_param *)calloc(1, sizeof(common_model_param));
    (param->common_model_attr[3])->cpxmode_single_type = XMEDIA_SVP_CPXMODE_AGE_TYPE;
    age_model.load_mode = model->model_type;
    age_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    age_model.pathname = model->model_info[5].file.pathname;
    age_model.buf = model->model_info[5].mem.buf;
    age_model.len = model->model_info[5].mem.len;
    ret = common_model_init(param->common_model_attr[3], &age_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init age failed ! \n");
        return XMEDIA_FAILURE;
    }
    
    // common gender init
    xmedia_svp_modules gender_model;
    param->common_model_attr[4] = (common_model_param *)calloc(1, sizeof(common_model_param));
    (param->common_model_attr[4])->cpxmode_single_type = XMEDIA_SVP_CPXMODE_GENDER_TYPE;
    gender_model.load_mode = model->model_type;
    gender_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    gender_model.pathname = model->model_info[6].file.pathname;
    gender_model.buf = model->model_info[6].mem.buf;
    gender_model.len = model->model_info[6].mem.len;
    ret = common_model_init(param->common_model_attr[4], &gender_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "va_face_init gender failed ! \n");
        return XMEDIA_FAILURE;
    }
    SVP_TRACE(MODULE_DBG_NOTICE, "complex model load success !\n");

    return XMEDIA_SUCCESS;
}

static xmedia_s32 va_face_deinit(xmedia_void *handle)
{
    xmedia_s32 ret;
    xmedia_u32 i;
    video_attribute_param *param = (video_attribute_param *)handle;

    for (i = 0; i < 5; i++) {
        if (param->common_model_attr[i] != XMEDIA_NULL) {
            ret = npu_unload_model(&((param->common_model_attr[i])->npu_model));
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "unload [%d] modle failed ! \n", i);
                return XMEDIA_FAILURE;
            }
        }
        free(param->common_model_attr[i]);
    }

    if (param->person_detect_attr != NULL) {
        ret = npu_unload_model(&param->person_detect_attr->model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fr_detect_attr unload modle failed ! \n");
            return XMEDIA_FAILURE;
        }
        free(param->person_detect_attr);
    }
    if (param->face_detect_attr != NULL) {
        ret = npu_unload_model(&param->face_detect_attr->model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fr_detect_attr unload modle failed ! \n");
            return XMEDIA_FAILURE;
        }
        free(param->face_detect_attr);
    }
    if (param->debug_file != XMEDIA_NULL) {
        fclose(param->debug_file);
    }
    SVP_TRACE(MODULE_DBG_NOTICE, "complex model unload success !\n");

    return XMEDIA_SUCCESS;
}

static xmedia_s32 va_face_process(xmedia_void *handle, const xmedia_svp_complex_input *image, xmedia_svp_fva_result_info *result)
{
    xmedia_s32 ret;
    video_attribute_param *param = (video_attribute_param *)handle;

    ret = video_attribute_nn_process(param, image, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "videi attr process failed ! \n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 va_face_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return XMEDIA_SUCCESS;
}

static xmedia_s32 va_face_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return XMEDIA_SUCCESS;
}

xmedia_s32 video_attribute_face_create(xmedia_svp_complex_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "face detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    video_attribute_param *param = (video_attribute_param *)calloc(1, sizeof(video_attribute_param));
    CHECK_CALLOC_RETURN_ERROR(param);

    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_complex_mod_init)va_face_init;
    mod->deinit = (xmedia_svp_complex_mod_deinit)va_face_deinit;
    mod->process = (xmedia_svp_complex_mod_process)va_face_process;
    mod->set_attr = (xmedia_svp_complex_mod_setattr)va_face_set_attr;
    mod->get_attr = (xmedia_svp_complex_mod_getattr)va_face_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 video_attribute_face_destroy(xmedia_svp_complex_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);

    return XMEDIA_SUCCESS;
}
