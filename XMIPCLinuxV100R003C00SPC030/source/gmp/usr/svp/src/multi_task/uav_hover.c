#include "uav_hover.h"

static xmedia_svp_detect_anchors pd_anchors_four = {
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
               {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
               {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
               {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_svp_detect_anchors hd_anchors_four = {
    .anchors = {{{5.0f, 6.0f}, {8.0f, 9.0f}, {16.0f, 18.0f}},
               {{25.0f, 25.0f}, {36.0f, 37.0f}, {53.0f, 53.0f}},
               {{84.0f, 83.0f}, {112.0f, 92.0f}, {174.0f, 143.0f}},
               {{147.0f, 137.0f}, {162.0f, 194.0f}, {258.0f, 213.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

xmedia_s32 uav_hover_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules *tmp_module = XMEDIA_NULL;
    xmedia_svp_uav_context *uav_context = (xmedia_svp_uav_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(uav_context == XMEDIA_NULL, "uav_hover_init context err !\n");

    uav_context->priv = (svp_uav_distance_param *)calloc(1, sizeof(svp_uav_distance_param));
    CHECK_CALLOC_RETURN_ERROR(uav_context->priv);

    // 求距默认配置参数
    ((svp_uav_distance_param *)(uav_context->priv))->focal_length_px = 500;
    ((svp_uav_distance_param *)(uav_context->priv))->head_width = 15;
    ((svp_uav_distance_param *)(uav_context->priv))->palm_width = 9;

    uav_context->cfg.task_type = cfg.task_type;
    uav_context->cfg.module_num = cfg.module_num;
    uav_context->cfg.modules = (xmedia_svp_modules *)calloc(1, sizeof(xmedia_svp_modules) * cfg.module_num);
    CHECK_CALLOC_GOTO_ERROR(uav_context->cfg.modules, EXIT);
    memcpy(uav_context->cfg.modules, cfg.modules, sizeof(xmedia_svp_modules) * cfg.module_num);

    uav_context->info.head_detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_GOTO_ERROR(uav_context->info.head_detect_info, EXIT);

    set_default_detect_param(uav_context->info.head_detect_info);
    uav_context->info.head_detect_info->w = INPUT_DEFAULT_WIDE;
    uav_context->info.head_detect_info->h = INPUT_DEFAULT_HIGH;
    uav_context->info.head_detect_info->num = DETECTION_MODEL_SINGLE;
    uav_context->info.head_detect_info->anchors = hd_anchors_four;

    // 人头检测模型
    tmp_module = cfg.modules;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "head model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "head model pathname err!\n");

    ret = detect_init(uav_context->info.head_detect_info, tmp_module->alg_type,
        tmp_module, uav_context->info.head_detect_info->anchors.layer_num);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "head init detect model failed !\n");

    uav_context->info.person_detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_GOTO_ERROR(uav_context->info.person_detect_info, EXIT);

    set_default_detect_param(uav_context->info.person_detect_info);
    uav_context->info.person_detect_info->w = INPUT_DEFAULT_WIDE;
    uav_context->info.person_detect_info->h = INPUT_DEFAULT_HIGH;
    uav_context->info.person_detect_info->num = DETECTION_MODEL_SINGLE;
    uav_context->info.person_detect_info->anchors = pd_anchors_four;

    // 人形检测模型
    tmp_module = cfg.modules + 1;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "person model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "person model pathname err!\n");

    ret = detect_init(uav_context->info.person_detect_info, tmp_module->alg_type,
        tmp_module, uav_context->info.person_detect_info->anchors.layer_num);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "person init detect model failed !\n");

    uav_context->info.deepsort_context = (xmedia_svp_deepsort_context *)calloc(1, sizeof(xmedia_svp_deepsort_context));
    CHECK_CALLOC_GOTO_ERROR(uav_context->info.deepsort_context, EXIT);

    // REID模型
    tmp_module = cfg.modules + 2;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "person_feature_model model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "person_feature_model pathname err!\n");

    ret = deepsort_init(uav_context->info.deepsort_context, tmp_module);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "deepsort init failed!!\n");

    uav_context->info.gesture_detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_GOTO_ERROR(uav_context->info.gesture_detect_info, EXIT);

    // 手部检测模型
    tmp_module = cfg.modules + 3;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "gesture_detect_model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "gesture_detect_model pathname err!\n");

    xmedia_s32 *keypoint_len = (xmedia_s32 *)calloc(1, sizeof(xmedia_s32));
    CHECK_CALLOC_GOTO_ERROR(keypoint_len, EXIT);
    *keypoint_len = GESTURE_KEYPOINT_LEN;
    uav_context->info.gesture_detect_info->private_data = (xmedia_void *)keypoint_len;

    ret = yolov8_init(uav_context->info.gesture_detect_info, tmp_module);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "yolov8 init failed %#x!\n", ret);

    uav_context->info.gesture_recognition_info = (recognition_attr *)calloc(1, sizeof(recognition_attr));
    CHECK_CALLOC_GOTO_ERROR(uav_context->info.gesture_recognition_info, EXIT);

    // 手势识别模型
    tmp_module = cfg.modules + 4;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "gesture_recognition_model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "gesture_recognition_model pathname err!\n");

    ret = npu_load_model(tmp_module, &uav_context->info.gesture_recognition_info->npu_model);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "gesture_recognition_model load err!\n");

    *(uav_context->info.gesture_recognition_info->npu_model.user_count) += 1;

    return ret;

EXIT:
    uav_hover_uninit(uav_context);
    return XMEDIA_FAILURE;
}

xmedia_s32 uav_hover_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_uav_context *uav_context = (xmedia_svp_uav_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(uav_context == XMEDIA_NULL, "uav_hover_uninit context err !\n");

    if (uav_context->info.gesture_detect_info != XMEDIA_NULL) {
        CFREE(uav_context->info.gesture_detect_info->private_data);
        if (uav_context->info.gesture_detect_info->model.user_count != XMEDIA_NULL &&
            *(uav_context->info.gesture_detect_info->model.user_count) == 1) {
            ret = npu_unload_model(&uav_context->info.gesture_detect_info->model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "uav gesture_detect unload modle failed ! \n");
            }
        }
        if (uav_context->info.gesture_detect_info->model.user_count != XMEDIA_NULL) {
            *(uav_context->info.gesture_detect_info->model.user_count) =
                *(uav_context->info.gesture_detect_info->model.user_count) - 1;
        }
        CFREE(uav_context->info.gesture_detect_info);
    }

    if (uav_context->info.gesture_recognition_info != XMEDIA_NULL) {
        if (uav_context->info.gesture_recognition_info->npu_model.user_count != XMEDIA_NULL &&
            *(uav_context->info.gesture_recognition_info->npu_model.user_count) == 1) {
            ret = npu_unload_model(&uav_context->info.gesture_recognition_info->npu_model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "uav gesture_recognition unload modle failed ! \n");
            }
        }
        if (uav_context->info.gesture_recognition_info->npu_model.user_count != XMEDIA_NULL) {
            *(uav_context->info.gesture_recognition_info->npu_model.user_count) =
                *(uav_context->info.gesture_recognition_info->npu_model.user_count) - 1;
        }
        CFREE(uav_context->info.gesture_recognition_info);
    }

    if (uav_context->info.deepsort_context != XMEDIA_NULL) {
        if (uav_context->info.deepsort_context->npu_model.user_count != XMEDIA_NULL) {
            ret = deepsort_deinit(uav_context->info.deepsort_context);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "uav deepsort deinit failed %#x!\n", ret);
            }
        }
        CFREE(uav_context->info.deepsort_context);
    }

    if (uav_context->info.person_detect_info != XMEDIA_NULL) {
        if (uav_context->info.person_detect_info->model.user_count != XMEDIA_NULL) {
            ret = detect_deinit(uav_context->info.person_detect_info);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "uav person detect_deinit failed %#x!\n", ret);
            }
        }
        CFREE(uav_context->info.person_detect_info);
    }

    if (uav_context->info.head_detect_info != XMEDIA_NULL) {
        if (uav_context->info.head_detect_info->model.user_count != XMEDIA_NULL) {
            ret = detect_deinit(uav_context->info.head_detect_info);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "uav head detect_deinit failed %#x!\n", ret);
            }
        }
        CFREE(uav_context->info.head_detect_info);
    }

    CFREE(uav_context->cfg.modules);
    CFREE(uav_context->priv);

    return ret;
}

xmedia_s32 uav_hover_set_attr(xmedia_void *context, const xmedia_svp_uav_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_uav_context *uav_context = (xmedia_svp_uav_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(uav_context == XMEDIA_NULL, "uav_hover_set_attr context err !\n");

    ret = detect_set_attr(uav_context->info.person_detect_info, &task_attr->person_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret == XMEDIA_FAILURE, "uav person detect_set_attr failed %#x!\n", ret);

    ret = detect_set_attr(uav_context->info.head_detect_info, &task_attr->head_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret == XMEDIA_FAILURE, "uav head detect_set_attr failed %#x!\n", ret);

    ret = detect_set_attr(uav_context->info.gesture_detect_info, &task_attr->gesture_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret == XMEDIA_FAILURE, "uav gesture detect_set_attr failed %#x!\n", ret);

    uav_context->info.deepsort_context->deepsort_attr.enable = task_attr->deepsort_attr.enable;

    if ((task_attr->deepsort_attr.max_feature_distance <= 0) || (task_attr->deepsort_attr.max_feature_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort max_feature_distance abnormal,Use default!\n");
    } else {
        uav_context->info.deepsort_context->deepsort_attr.max_feature_distance =
            task_attr->deepsort_attr.max_feature_distance;
    }
    if ((task_attr->deepsort_attr.min_feature_distance <= 0) || (task_attr->deepsort_attr.min_feature_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort min_feature_distance abnormal,Use default!\n");
    } else {
        uav_context->info.deepsort_context->deepsort_attr.min_feature_distance =
            task_attr->deepsort_attr.min_feature_distance;
    }
    if ((task_attr->deepsort_attr.max_iou_distance <= 0) || (task_attr->deepsort_attr.max_iou_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort max_iou_distance abnormal,Use default!\n");
    } else {
        uav_context->info.deepsort_context->deepsort_attr.max_iou_distance = task_attr->deepsort_attr.max_iou_distance;
    }
    if (task_attr->deepsort_attr.iou2feature < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort iou2feature abnormal,Use default!\n");
    } else {
        uav_context->info.deepsort_context->deepsort_attr.iou2feature = task_attr->deepsort_attr.iou2feature;
    }
    if (task_attr->deepsort_attr.max_age < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort max_age abnormal,Use default!\n");
    } else {
        uav_context->info.deepsort_context->deepsort_attr.max_age = task_attr->deepsort_attr.max_age;
    }

    if (task_attr->focal_length_px < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "focal_length_px abnormal,Use default!\n");
    } else {
        ((svp_uav_distance_param *)(uav_context->priv))->focal_length_px = task_attr->focal_length_px;
    }

    if (task_attr->head_width_cm < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "head_width_cm abnormal,Use default!\n");
    } else {
        ((svp_uav_distance_param *)(uav_context->priv))->head_width = task_attr->head_width_cm;
    }

    if (task_attr->palm_width_cm < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "head_width_cm abnormal,Use default!\n");
    } else {
        ((svp_uav_distance_param *)(uav_context->priv))->palm_width = task_attr->palm_width_cm;
    }

    return ret;
}


xmedia_s32 uav_hover_get_attr(xmedia_void *context, xmedia_svp_uav_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_uav_context *uav_context = (xmedia_svp_uav_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(uav_context == XMEDIA_NULL, "uav_hover_get_attr context err !\n");

    memcpy(&task_attr->person_attr, &uav_context->info.person_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    memcpy(&task_attr->head_attr, &uav_context->info.head_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    memcpy(&task_attr->gesture_attr, &uav_context->info.gesture_detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    memcpy(&task_attr->deepsort_attr, &uav_context->info.deepsort_context->deepsort_attr,
        sizeof(xmedia_svp_deepsort_attr));
    task_attr->head_width_cm = ((svp_uav_distance_param *)(uav_context->priv))->head_width;
    task_attr->palm_width_cm = ((svp_uav_distance_param *)(uav_context->priv))->palm_width;
    task_attr->focal_length_px = ((svp_uav_distance_param *)(uav_context->priv))->focal_length_px;
    return ret;
}

xmedia_s32 uav_hover_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_uav_result *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 i = 0;
    xmedia_float w = 0;
    xmedia_svp_input_image tmp_img = {0};
    xmedia_svp_detect_result_info person_result;
    xmedia_svp_detect_result_info head_result;
    xmedia_bool head_enable = XMEDIA_FALSE;

    xmedia_svp_uav_context *uav_context = (xmedia_svp_uav_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(uav_context == XMEDIA_NULL, "uav_hover_process context err !\n");

    // 1.人形检测
    tmp_img.frame = input->frame;
    ret = detect_process(uav_context->info.person_detect_info, &tmp_img,
        &person_result, uav_context->info.person_detect_info->anchors);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "uav person detect process err !\n");

    if (person_result.target_num == 0) {
        SVP_TRACE(MODULE_DBG_NOTICE, "This frame have not person\n");
    }

    // 2.人体特征
    if (uav_context->info.deepsort_context->deepsort_attr.enable == XMEDIA_TRUE) {
        ret = deepsort_run(uav_context->info.deepsort_context, &person_result, &tmp_img);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "uav deepsort run err!");

        for (i = 0; i < person_result.target_num; i++) {
            if (person_result.targets[i].special_target == XMEDIA_TRUE) {
                output->track_result = person_result.targets[i];
                break;
            }
        }
    }

    if (output->track_result.special_target == XMEDIA_TRUE) {
        // 3.人头检测
        ret = detect_process(uav_context->info.head_detect_info, &tmp_img,
            &head_result, uav_context->info.head_detect_info->anchors);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "uav head detect process err !\n");

        // 测算在跟踪目标的区域内的人
        if (head_result.target_num > 0) {
            for (i = 0; i < head_result.target_num; i++) {
                if (svp_iou_with_box1(&head_result.targets[i], &output->track_result) >= UAV_IOU_THRES) {
                    output->head_result = head_result.targets[i];
                    output->head_result.special_target = XMEDIA_TRUE;
                    head_enable = XMEDIA_TRUE;
                }
            }
        }

        if (head_enable == XMEDIA_TRUE) {
            // 计算距离公式 distance = (HEAD_WIDTH_CM x FOCAL_LENGTH_PX) / HEAD_WIDTH_PX;
            w = fabsf(output->head_result.rect.x2 - output->head_result.rect.x1);
            if (w > 0) {
                output->head_distance = (((svp_uav_distance_param *)(uav_context->priv))->head_width *
                    ((svp_uav_distance_param *)(uav_context->priv))->focal_length_px) / w;
            } else {
                SVP_TRACE(MODULE_DBG_ERR, "head w is zero!\n");
                return XMEDIA_FAILURE;
            }
       } else {
            SVP_TRACE(MODULE_DBG_NOTICE, "There is not head in track roi !\n");
       }
    }

    // 4.手势识别
    xmedia_void *input_data_big_viraddr = XMEDIA_NULL;
    xmedia_u64 best_img_PhyAddr = 0;
    xmedia_svp_input_image *best_img_small = XMEDIA_NULL;
    xmedia_svp_detect_result_info gesture_result;
    xmedia_float angle;

    // 4.1.手检测
    memset(&gesture_result, 0, sizeof(xmedia_svp_detect_result_info));
    ret = detect_keypoint_process(uav_context->info.gesture_detect_info, &tmp_img,
        &gesture_result, &gesture_result.keypoints_result);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_keypoint_process failed !\n");

    gesture_result.keypoints_result.detect_kpt_num = gesture_result.target_num;
    tmp_img.frame = input->frame + 1;
    input_data_big_viraddr = xmedia_mmz_map(tmp_img.frame->frame.addr.y_phy_addr,
        tmp_img.frame->frame.width * tmp_img.frame->frame.height * 3 / 2, XMEDIA_FALSE);
    CHECK_SVP_COND_RETURN_ERROR(input_data_big_viraddr == XMEDIA_NULL, "input_data_big_viraddr mmap failed\n");

    best_img_small = malloc(sizeof(xmedia_svp_input_image));
    CHECK_CALLOC_GOTO_ERROR(best_img_small, EXIT);

    memset(best_img_small, 0, sizeof(xmedia_svp_input_image));
    best_img_small->frame = malloc(sizeof(xmedia_video_frame_info));
    CHECK_CALLOC_GOTO_ERROR(best_img_small->frame, EXIT);

    memset(best_img_small->frame, 0, sizeof(xmedia_video_frame_info));
    xmedia_s32 stride_t = (GESTURE_BEST_OUTPUT_IMG_WIDE + 15) / 16 * 16;

    best_img_PhyAddr = xmedia_mmz_alloc(XMEDIA_NULL, "best_frame_buf", stride_t * GESTURE_BEST_OUTPUT_IMG_WIDE * 3 / 2);
    CHECK_SVP_COND_GOTO_ERROR(best_img_PhyAddr == 0, EXIT , "Best frame mmz alloc failed! \n");

    best_img_small->frame->frame.width = GESTURE_BEST_OUTPUT_IMG_WIDE;
    best_img_small->frame->frame.height = GESTURE_BEST_OUTPUT_IMG_HIGH;
    best_img_small->frame->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    best_img_small->frame->frame.stride.y_stride = stride_t;
    best_img_small->frame->frame.stride.c_stride = stride_t;
    best_img_small->frame->frame.addr.y_phy_addr = best_img_PhyAddr;
    best_img_small->frame->frame.addr.c_phy_addr = best_img_PhyAddr + stride_t * GESTURE_BEST_OUTPUT_IMG_WIDE;

    // 4.2 手识别
    for (i = 0; i < gesture_result.target_num; i++) {
        angle = calculate_angle(gesture_result.keypoints_result.kpt[i][0].x,
                                gesture_result.keypoints_result.kpt[i][0].y,
                                gesture_result.keypoints_result.kpt[i][1].x,
                                gesture_result.keypoints_result.kpt[i][1].y);

        ret = alg_crop_gesture_fast(&tmp_img, input_data_big_viraddr,
                                    &gesture_result.targets[i].rect,
                                    best_img_small->frame, angle, i,
                                    gesture_result.target_num);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT , "alg_crop_gesture_fast failed! \n");

        ret = npu_run_model(&uav_context->info.gesture_recognition_info->npu_model, best_img_PhyAddr);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT , "gesture run model failed! \n");

        xmedia_u8 *addr;
        xmedia_float arr[GESTURE_CLASS] = { 0 };
        xmedia_float result_arr[GESTURE_CLASS] = { 0 };
        addr = (xmedia_u8 *)uav_context->info.gesture_recognition_info->npu_model.output.tensor[0].addr;

        for (xmedia_u8 m = 0; m < GESTURE_CLASS; m++) {
            arr[m] = dequantize(
                addr[m],
                uav_context->info.gesture_recognition_info->npu_model.output.tensor[0].quant.scale,
                uav_context->info.gesture_recognition_info->npu_model.output.tensor[0].quant.zp);
        }

        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        xmedia_float max_v = 0;
        xmedia_u8 max_id = 0;
        for (xmedia_u8 m = 0; m < GESTURE_CLASS; m++) {
            if (result_arr[m] > max_v) {
                max_v = result_arr[m];
                max_id = m;
            }
        }

        if (max_id == GESTURE_PALM && max_v >= GESTURE_THRES) {
            output->gesture_result = gesture_result.targets[i];
            // 计算距离公式 distance = (HEAD_WIDTH_CM x FOCAL_LENGTH_PX) / HEAD_WIDTH_PX;
            w = fabsf(output->gesture_result.rect.x2 - output->gesture_result.rect.x1);
            if (w > 0) {
                output->gesture_distance = (((svp_uav_distance_param *)(uav_context->priv))->palm_width *
                    ((svp_uav_distance_param *)(uav_context->priv))->focal_length_px) / w;
            } else {
                SVP_TRACE(MODULE_DBG_ERR, "gesture w is zero!\n");
                goto EXIT;
            }
            output->is_hover = XMEDIA_TRUE;
            break;
        }
    }

    if (best_img_PhyAddr != 0) {
        xmedia_mmz_free(best_img_PhyAddr);
    }
    if (input_data_big_viraddr != XMEDIA_NULL) {
        xmedia_mmz_unmap(input_data_big_viraddr);
    }
    CFREE(best_img_small->frame);
    CFREE(best_img_small);

    return ret;

EXIT:
    if (best_img_PhyAddr != 0) {
        xmedia_mmz_free(best_img_PhyAddr);
    }
    if (input_data_big_viraddr != XMEDIA_NULL) {
        xmedia_mmz_unmap(input_data_big_viraddr);
    }
    CFREE(best_img_small->frame);
    CFREE(best_img_small);

    return XMEDIA_FAILURE;
}