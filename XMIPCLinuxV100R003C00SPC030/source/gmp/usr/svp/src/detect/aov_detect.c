#include "aov_detect.h"

// 具体见训练的 .yaml文件中的锚点
// 人形AOV
static xmedia_svp_detect_anchors pd_anchors_aov = {
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
               {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
               {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
               {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_void detect_get_class_id(xmedia_svp_detect_result_info *detect_result, xmedia_svp_alg_type type)
{
    xmedia_u32 i;

    for (i = 0; i < detect_result->target_num; i++) {
        if (type == XMEDIA_SVP_ALG_TYPE_PERSON) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_PERSON;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        }
    }
}

xmedia_s32 aov_detect_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    xmedia_svp_aov_context *xmyolov5n_context = (xmedia_svp_aov_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(xmyolov5n_context == XMEDIA_NULL, "aov_detect_init context err !\n");

    xmyolov5n_context->cfg.task_type = cfg.task_type;
    xmyolov5n_context->cfg.module_num = cfg.module_num;
    xmyolov5n_context->cfg.modules = cfg.modules;

    xmyolov5n_context->detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(xmyolov5n_context->detect_info);

    // 设置默认参数
    set_default_detect_param(xmyolov5n_context->detect_info);
    xmyolov5n_context->detect_info->w = INPUT_DEFAULT_WIDE;
    xmyolov5n_context->detect_info->h = INPUT_DEFAULT_HIGH;
    xmyolov5n_context->detect_info->num = DETECTION_MODEL_SINGLE;
    xmyolov5n_context->detect_info->aov_flag = XMEDIA_TRUE;   // aov model flag

    if (xmyolov5n_context->cfg.modules->alg_type == XMEDIA_SVP_ALG_TYPE_PERSON) {
        xmyolov5n_context->detect_info->anchors = pd_anchors_aov;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "task_type error ! anchor not found!\n");
        goto EXIT;
    }

    CHECK_SVP_COND_GOTO_ERROR((xmyolov5n_context->cfg.modules->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        check_file_exist(xmyolov5n_context->cfg.modules->pathname) != XMEDIA_SUCCESS, EXIT, "model pathname err !\n");

    CHECK_SVP_COND_GOTO_ERROR(cfg.modules == XMEDIA_NULL, EXIT, "aov_person_detect_model is NULL !\n");

    ret = detect_init(xmyolov5n_context->detect_info, xmyolov5n_context->cfg.modules->alg_type,
            cfg.modules, xmyolov5n_context->detect_info->anchors.layer_num);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "detect_init model failed !\n");

    return ret;

EXIT:
    CFREE(xmyolov5n_context->detect_info);

    return XMEDIA_FAILURE;
}

xmedia_s32 aov_detect_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_aov_context *xmyolov5n_context = (xmedia_svp_aov_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(xmyolov5n_context == XMEDIA_NULL, "aov_detect_uninit context err !\n");

    if (xmyolov5n_context->detect_info != XMEDIA_NULL) {
        if (xmyolov5n_context->detect_info->model.user_count != XMEDIA_NULL) {
            ret = detect_deinit(xmyolov5n_context->detect_info);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "xm yolov5n detect deinit failed %#x!\n", ret);
            }
        }
        CFREE(xmyolov5n_context->detect_info);
    }

    return ret;
}

xmedia_s32 aov_detect_set_attr(xmedia_void *context, const xmedia_svp_aov_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_aov_context *xmyolov5n_context = (xmedia_svp_aov_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(xmyolov5n_context == XMEDIA_NULL, "aov_detect_set_attr context err !\n");

    ret = detect_set_attr(xmyolov5n_context->detect_info, &task_attr->detect_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_set_attr failed %#x!\n", ret);
    xmyolov5n_context->detect_info->aov_only_target = task_attr->aov_only_target;

    return ret;
}

xmedia_s32 aov_detect_get_attr(xmedia_void *context, xmedia_svp_aov_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_aov_context *xmyolov5n_context = (xmedia_svp_aov_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(xmyolov5n_context == XMEDIA_NULL, "aov_detect_get_attr context err !\n");

    memcpy(&task_attr->detect_attr, &xmyolov5n_context->detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    task_attr->aov_only_target = xmyolov5n_context->detect_info->aov_only_target;

    return ret;
}

static xmedia_s32 svp_get_aov_only_target(detect_param *param, xmedia_bool *xmedia_is_exist)
{
    xmedia_s32 i, j;
    xmedia_u8 *addr;
    xmedia_u8 thres_u8;
    for (i = 0; i < param->anchors.layer_num; i++) {
        addr = (xmedia_u8 *)param->model.output.tensor[i*2+1].addr;
        thres_u8 = quantize(param->thres_desig, param->quanlize[i*2].scale, param->quanlize[i*2].zp);
        for (j = 0; j < 3; j++) {
            if (addr[j] > thres_u8) {
                *xmedia_is_exist = XMEDIA_TRUE;
                break;
            }
        }
        if (*xmedia_is_exist == XMEDIA_TRUE) {
            break;
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 aov_detect_process(xmedia_void *context, const xmedia_svp_task_input *input,
                                    xmedia_svp_aov_detect_output *aov_output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_bool xmedia_is_exist = XMEDIA_FALSE;
    xmedia_svp_input_image small_img = {0};

    xmedia_svp_aov_context *xmyolov5n_context = (xmedia_svp_aov_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(xmyolov5n_context == XMEDIA_NULL, "aov_detect_process context err !\n");

    detect_param *detect_info = xmyolov5n_context->detect_info;
    memset(aov_output, 0x0, sizeof(xmedia_svp_aov_detect_output));

    small_img.frame = input->frame;
    ret = detect_process(detect_info, &small_img, &aov_output->detect_output, detect_info->anchors);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "xmyolov5n detect process err !\n");

    ret = svp_get_aov_only_target(detect_info, &xmedia_is_exist);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_get_aov_only_target err !\n");

    aov_output->is_exist = xmedia_is_exist;

    if (detect_info->aov_only_target == XMEDIA_FALSE) {
        detect_get_class_id(&aov_output->detect_output, detect_info->type);
#if 0
    printf("###################### [%d] \n", output->target_num);
    if (output->target_num > 0) {
       for (xmedia_s32 i = 0; i < output->target_num; i++) {
          int x1 = (xmedia_s32)roundf(output->targets[i].rect.x1 / 2) * 2;
          int y1 = (xmedia_s32)roundf(output->targets[i].rect.y1 / 2) * 2;
          int x2 = (xmedia_s32)roundf(output->targets[i].rect.x2 / 2) * 2;
          int y2 = (xmedia_s32)roundf(output->targets[i].rect.y2 / 2) * 2;
          printf("##################### x1[%d]y1[%d]x2[%d]y2[%d]s[%.2f]\n",x1,y1,x2,y2,output->targets[i].detect_score);
       }
    }
#endif

#if 0
        if (output->target_num != 0) {
            ret = svp_send_info_to_venc(detect_infor, output, &input_image);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "send venc rect failed ! ret=0x%x \n", ret);
            }
            ret = svp_update_luma(detect_infor, output, &input_image);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "ai update luma output failed, ret=0x%x\n", ret);
            }
        }

        if (detect_infor->tracklet.enable == XMEDIA_TRUE) {
            ret = svp_bytetracker(output, &detect_infor->tracklet, detect_infor, &g_pd_tracker_idx, g_pd_id_flag);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "yolo detector npu bytetracker failed, ret=0x%x\n", ret);
            }
        }

        memset(&result_temp, 0, sizeof(xmedia_svp_yolov5_output));
        if ((output->target_num != 0) && (detect_infor->movement_result.svp_movement_enable == XMEDIA_TRUE)) {
            ret = svp_detect_movement(&detect_infor->movement_result, output, detect_infor);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "movement filter failed, ret=0x%x\n", ret);
            }
            for (i = 0, j = 0; i < output->target_num; i++) {
                if (output->targets[i].detect_score - SVP_EPSILON <= 0) {
                    continue;
                }
                result_temp.targets[j++] = output->targets[i];
            }
            result_temp.target_num = j;
            memcpy(output, &result_temp, sizeof(xmedia_svp_yolov5_output));
        }

        if ((resuoutputlt->target_num != 0) && (detect_infor->roi.enable == XMEDIA_TRUE)) {
            ret = svp_get_roi_result(detect_infor, output, XMEDIA_NULL);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "roi filter failed, ret=0x%x\n", ret);
            }
        }
#endif
    }

    return ret;
}

