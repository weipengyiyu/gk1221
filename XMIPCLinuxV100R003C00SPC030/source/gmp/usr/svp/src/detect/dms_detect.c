#include "dms_detect.h"

static xmedia_s32 g_dms_tracker_idx = -1;
static xmedia_bool g_dms_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = { 0 };
static svp_dms_alarm_report g_dms_alarm = {0};

xmedia_s32 detect_dms_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_dms_context *dms_context = (xmedia_svp_dms_context *)context;

    CHECK_SVP_COND_RETURN_ERROR(dms_context == XMEDIA_NULL, "detect_dms_init context err !\n");

    g_dms_alarm.id = -1;
    dms_context->cfg.task_type = cfg.task_type;
    dms_context->cfg.module_num = cfg.module_num;
    dms_context->cfg.modules = (xmedia_svp_modules *)calloc(1, sizeof(xmedia_svp_modules) * cfg.module_num);
    CHECK_CALLOC_RETURN_ERROR(dms_context->cfg.modules);

    memcpy(dms_context->cfg.modules, cfg.modules, sizeof(xmedia_svp_modules) * cfg.module_num);

    dms_context->info.detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_GOTO_ERROR(dms_context->info.detect_info, EXIT);

    // 68个人脸关键点
    xmedia_s32 *keypoint_len = (xmedia_s32 *)calloc(1, sizeof(xmedia_s32));
    CHECK_CALLOC_GOTO_ERROR(keypoint_len, EXIT);
    *keypoint_len = DMS_KEYPOINT;
    dms_context->info.detect_info->private_data = (xmedia_void *)keypoint_len;

    CHECK_SVP_COND_GOTO_ERROR(cfg.modules == XMEDIA_NULL, EXIT, "dms_detect_model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((cfg.modules->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(cfg.modules->pathname) != XMEDIA_SUCCESS), EXIT,
        "dms_detect_model pathname err!\n");

    ret = yolov8_init(dms_context->info.detect_info, cfg.modules);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "yolov8 init failed %#x!\n", ret);

    // 3个类别
    dms_context->info.detect_info->num = DETECTION_MODEL_MULTI;

    dms_context->info.warn_time = 1;

    return ret;

EXIT:
    detect_dms_uninit(dms_context);
    return XMEDIA_FAILURE;
}

xmedia_s32 detect_dms_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_dms_context *dms_context = (xmedia_svp_dms_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(dms_context == XMEDIA_NULL, "detect_dms_uninit context err !\n");

    if (dms_context->info.detect_info != XMEDIA_NULL) {
        CFREE(dms_context->info.detect_info->private_data);

        if (dms_context->info.detect_info->model.user_count != XMEDIA_NULL &&
            *(dms_context->info.detect_info->model.user_count) == 1) {
            ret = npu_unload_model(&dms_context->info.detect_info->model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "dms_detect unload modle failed ! \n");
            }
        }
        if (dms_context->info.detect_info->model.user_count != XMEDIA_NULL) {
            *(dms_context->info.detect_info->model.user_count) -= 1;
        }
        CFREE(dms_context->info.detect_info);
    }

    CFREE(dms_context->cfg.modules);

    return ret;
}

xmedia_s32 detect_dms_set_attr(xmedia_void *context, const xmedia_svp_dms_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_dms_context *dms_context = (xmedia_svp_dms_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(dms_context == XMEDIA_NULL, "detect_dms_set_attr context err !\n");

    ret = detect_set_attr(dms_context->info.detect_info, &task_attr->detect_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_set_attr failed %#x!\n", ret);

    ret = svp_bytetracker_set_attr(dms_context->info.detect_info, task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_set_attr failed %#x!\n", ret);

    dms_context->info.warn_time = task_attr->warn_time;

    return ret;
}

xmedia_s32 detect_dms_get_attr(xmedia_void *context, xmedia_svp_dms_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_dms_context *dms_context = (xmedia_svp_dms_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(dms_context == XMEDIA_NULL, "detect_dms_get_attr context err !\n");

    memcpy(&task_attr->detect_attr, &dms_context->info.detect_info->attr, sizeof(xmedia_svp_detect_base_attr));

    ret = svp_bytetracker_get_attr(dms_context->info.detect_info, &task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_get_attr failed %#x!\n", ret);

    task_attr->warn_time = dms_context->info.warn_time;

    return ret;
}

xmedia_s32 detect_dms_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_dms_result *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_s32 i = 0, j = 0;
    xmedia_svp_input_image tmp_img = {0};
    xmedia_s32 x1, y1, x2, y2, w, h;

    xmedia_svp_dms_context *dms_context = (xmedia_svp_dms_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(dms_context == XMEDIA_NULL, "detect_dms_process context err !\n");

    tmp_img.frame = input->frame;
    memset(output, 0, sizeof(xmedia_svp_dms_result));
    xmedia_svp_detect_result_info result = {0};
    // 1.检测
    ret = detect_keypoint_process(dms_context->info.detect_info, &tmp_img, &result, &result.keypoints_result);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_keypoint_process failed !\n");

    result.keypoints_result.detect_kpt_num = result.target_num;

    // 2.追踪
    if (dms_context->info.detect_info->tracklet.enable) {
        ret = svp_bytetracker(&result, &(dms_context->info.detect_info->tracklet),
                             dms_context->info.detect_info, &g_dms_tracker_idx,
                             g_dms_id_flag);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "bytetracker failed !\n");
    }

    // 3. 状态分析
    xmedia_s32 index = 0;
    for (i = 0; i < result.target_num; i++) {
        if (result.targets[i].class_type == 0) {
            index = output->face_result.detect_result.target_num;
            output->face_result.detect_result.targets[index] = result.targets[i];
            memcpy(output->face_result.detect_result.keypoints_result.kpt[index], result.keypoints_result.kpt[i],
                sizeof(xmedia_svp_keypoint) * MAX_DETECT_KEYPOINT_NUM);
            xmedia_svp_detect_keypoint_result_info keypoints = result.keypoints_result;
            if (fabsf(keypoints.kpt[i][39].x - keypoints.kpt[i][36].x) != 0) {
                output->face_result.state_result[index].left_ear =
                    (fabsf(keypoints.kpt[i][37].y - keypoints.kpt[i][41].y) +
                    fabsf(keypoints.kpt[i][38].y - keypoints.kpt[i][40].y)) /
                    (2 * fabsf(keypoints.kpt[i][39].x - keypoints.kpt[i][36].x));
            } else {
                // left EAR(eye aspect ratio) denominator is zero, not process
            }
            if (fabsf(keypoints.kpt[i][45].x - keypoints.kpt[i][42].x) != 0) {
                output->face_result.state_result[index].right_ear =
                    (fabsf(keypoints.kpt[i][43].y - keypoints.kpt[i][47].y) +
                    fabsf(keypoints.kpt[i][44].y - keypoints.kpt[i][46].y)) /
                    (2 * fabsf(keypoints.kpt[i][45].x - keypoints.kpt[i][42].x));
            } else {
                // right EAR denominator is zero, not process
            }
            if (fabsf(keypoints.kpt[i][54].x - keypoints.kpt[i][48].x) != 0) {
                output->face_result.state_result[index].out_mar =
                    (fabsf(keypoints.kpt[i][50].y - keypoints.kpt[i][58].y) +
                    fabsf(keypoints.kpt[i][52].y - keypoints.kpt[i][56].y)) /
                    (fabsf(keypoints.kpt[i][54].x - keypoints.kpt[i][48].x));
            } else {
                // out MAR(mouth aspect ratio) denominator is zero, not process
            }
            if (fabsf(keypoints.kpt[i][64].x - keypoints.kpt[i][60].x) != 0) {
                output->face_result.state_result[index].in_mar =
                    (fabsf(keypoints.kpt[i][61].y - keypoints.kpt[i][67].y) +
                    fabsf(keypoints.kpt[i][63].y - keypoints.kpt[i][65].y)) /
                    (fabsf(keypoints.kpt[i][64].x - keypoints.kpt[i][60].x));
            } else {
                // in MAR(mouth aspect ratio) denominator is zero, not process
            }
            output->face_result.detect_result.target_num++;
        } else if (result.targets[i].class_type == 1) {
            index = output->cigar_result.target_num;
            output->cigar_result.targets[index] = result.targets[i];
            output->cigar_result.target_num++;
        } else {
            index = output->phone_result.target_num;
            output->phone_result.targets[index] = result.targets[i];
            output->phone_result.target_num++;
        }
    }

    time_t current_time = time(NULL);
    xmedia_s32 tmp_id = -1, box_area = 0;
    xmedia_bool change_id = XMEDIA_TRUE;

    for (i = 0; i < output->face_result.detect_result.target_num; i++) {
        xmedia_bool cur_frame_phone = XMEDIA_FALSE;
        xmedia_bool cur_frame_smoke = XMEDIA_FALSE;
        x1 = (xmedia_s32)roundf(output->face_result.detect_result.targets[i].rect.x1 / 2) * 2;
        y1 = (xmedia_s32)roundf(output->face_result.detect_result.targets[i].rect.y1 / 2) * 2;
        x2 = (xmedia_s32)roundf(output->face_result.detect_result.targets[i].rect.x2 / 2) * 2;
        y2 = (xmedia_s32)roundf(output->face_result.detect_result.targets[i].rect.y2 / 2) * 2;
        w = ABS(x2 - x1);
        h = ABS(y2 - y1);
        // bbox最大的目标为监控目标
        if (w * h > box_area) {
            box_area = w * h;
            tmp_id = output->face_result.detect_result.targets[i].tracker_id;
        }

        if (output->face_result.detect_result.targets[i].tracker_id != g_dms_alarm.id) {
            continue;
        }

        output->face_result.detect_result.targets[i].special_target = XMEDIA_TRUE;
        change_id = XMEDIA_FALSE;
        // 3.1 疲劳判断逻辑
        if (output->face_result.state_result[i].left_ear < DMS_EYES_THRE &&
            output->face_result.state_result[i].right_ear < DMS_EYES_THRE) {
            if (g_dms_alarm.close_eyes == XMEDIA_FALSE && g_dms_alarm.close_eyes_frame >= DMS_INT_FRAME) {
                g_dms_alarm.close_eyes_start_time = current_time;
                g_dms_alarm.close_eyes = XMEDIA_TRUE;
            }
            if (g_dms_alarm.close_eyes_frame < DMS_INT_FRAME) {
                g_dms_alarm.close_eyes_frame++;
            }
        } else {
            if (g_dms_alarm.close_eyes_frame <= 0) {
                g_dms_alarm.close_eyes = XMEDIA_FALSE;
            }
            if (g_dms_alarm.close_eyes_frame > 0) {
                g_dms_alarm.close_eyes_frame--;
            }
        }

        if (output->face_result.state_result[i].out_mar > DMS_OUT_MOUTH_THRES &&
            output->face_result.state_result[i].in_mar > DMS_IN_MOUTH_THRES) {
            if (g_dms_alarm.yawn == XMEDIA_FALSE && g_dms_alarm.yawn_frame >= DMS_INT_FRAME) {
                g_dms_alarm.yawn_start_time = current_time;
                g_dms_alarm.yawn = XMEDIA_TRUE;
            }
            if (g_dms_alarm.yawn_frame < DMS_INT_FRAME) {
                g_dms_alarm.yawn_frame++;
            }
        } else {
            if (g_dms_alarm.yawn_frame <= 0) {
                g_dms_alarm.yawn = XMEDIA_FALSE;
            }
            if (g_dms_alarm.yawn_frame > 0) {
                g_dms_alarm.yawn_frame--;
            }
        }

        if ((g_dms_alarm.close_eyes == XMEDIA_TRUE &&
            current_time - g_dms_alarm.close_eyes_start_time > dms_context->info.warn_time) ||
            (g_dms_alarm.yawn == XMEDIA_TRUE &&
            current_time - g_dms_alarm.yawn_start_time > dms_context->info.warn_time)) {
            output->face_result.state_result[i].fatigue = XMEDIA_TRUE;
        }

        // 3.2 分心判断，移植到sample端
        // 3.3 手机判断逻辑
        for (j = 0; j < output->phone_result.target_num; j++) {
            if (svp_iou_with_box1(&output->phone_result.targets[j],
                &output->face_result.detect_result.targets[i]) > DMS_PHONE_THRES) {
                if (g_dms_alarm.phone == XMEDIA_FALSE && g_dms_alarm.phone_frame >= DMS_INT_FRAME) {
                    g_dms_alarm.phone_start_time = current_time;
                    g_dms_alarm.phone = XMEDIA_TRUE;
                }
                if (g_dms_alarm.phone_frame < DMS_INT_FRAME) {
                    g_dms_alarm.phone_frame++;
                }
                cur_frame_phone = XMEDIA_TRUE;
                break;
            }
        }

        // 没有手机目标需要把之前的状态置为FALSE
        if (cur_frame_phone == XMEDIA_FALSE) {
            if (g_dms_alarm.phone_frame <= 0) {
                g_dms_alarm.phone = XMEDIA_FALSE;
            }
            if (g_dms_alarm.phone_frame > 0) {
                g_dms_alarm.phone_frame--;
            }
        }

        if (g_dms_alarm.phone == XMEDIA_TRUE && current_time - g_dms_alarm.phone_start_time > dms_context->info.warn_time) {
            output->face_result.state_result[i].phone = XMEDIA_TRUE;
        }

        // 3.4 香烟判断逻辑
        for (j = 0; j < output->cigar_result.target_num; j++) {
            if (svp_iou_with_box1(&output->cigar_result.targets[j],
                &output->face_result.detect_result.targets[i]) > DMS_SMOKE_THRES) {
                if (g_dms_alarm.smoke == XMEDIA_FALSE && g_dms_alarm.smoke_frame >= DMS_INT_FRAME) {
                    g_dms_alarm.smoke_start_time = current_time;
                    g_dms_alarm.smoke = XMEDIA_TRUE;
                }
                if (g_dms_alarm.smoke_frame < DMS_INT_FRAME) {
                    g_dms_alarm.smoke_frame++;
                }
                cur_frame_smoke = XMEDIA_TRUE;
                break;
            }
        }

        // 没有香烟需要把之前的状态置为FALSE
        if (cur_frame_smoke == XMEDIA_FALSE) {
            if (g_dms_alarm.smoke_frame <= 0) {
                g_dms_alarm.smoke = XMEDIA_FALSE;
            }
            if (g_dms_alarm.smoke_frame > 0) {
                g_dms_alarm.smoke_frame--;
            }
        }

        if (g_dms_alarm.smoke == XMEDIA_TRUE && current_time - g_dms_alarm.smoke_start_time > dms_context->info.warn_time) {
            output->face_result.state_result[i].smoke = XMEDIA_TRUE;
        }

    }

    // tmp_id != g_dms_alarm.id需不需要，可能监控的目标不是最大的目标，所以加一层判断
    if (change_id || tmp_id != g_dms_alarm.id) {
        if (g_dms_alarm.id_frame > dms_context->info.detect_info->tracklet.track_age_thres) {
            g_dms_alarm.id = tmp_id;
            g_dms_alarm.id_frame =0;
            // 是否需要清0
            g_dms_alarm.close_eyes_frame = 0;
            g_dms_alarm.close_eyes = XMEDIA_FALSE;
            g_dms_alarm.yawn_frame = 0;
            g_dms_alarm.yawn = XMEDIA_FALSE;
            g_dms_alarm.phone_frame = 0;
            g_dms_alarm.phone = XMEDIA_FALSE;
            g_dms_alarm.smoke_frame = 0;
            g_dms_alarm.smoke = XMEDIA_FALSE;
            g_dms_alarm.distract_frame = 0;
            g_dms_alarm.distract = XMEDIA_FALSE;
        } else {
            g_dms_alarm.id_frame++;
        }
    } else {
        g_dms_alarm.id_frame = 0;
    }

    return ret;
}
