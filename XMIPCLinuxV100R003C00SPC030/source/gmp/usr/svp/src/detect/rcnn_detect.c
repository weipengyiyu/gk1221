#include "rcnn_detect.h"

static xmedia_svp_detect_anchors cd_anchors = {
    .anchors = {{{4.0f, 3.0f}, {9.0f, 7.0f}, {12.0f, 9.0f}},
               {{20.0f, 14.0f}, {24.0f, 18.0f}, {41.0f, 28.0f}},
               {{60.0f, 44.0f}, {91.0f, 94.0f}, {104.0f, 51.0f}},
               {{174.0f, 90.0f}, {219.0f, 181.0f}, {457.0f, 310.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_svp_detect_anchors pd_anchors_four = {
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
               {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
               {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
               {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_svp_detect_anchors pet_anchors = {
    .anchors = {{{19.0f, 16.0f}, {38.0f, 33.0f}, {49.0f, 36.0f}},
               {{67.0f, 68.0f}, {98.0f, 73.0f}, {134.0f, 137.0f}},
               {{262.0f, 116.0f}, {218.0f, 219.0f}, {374.0f, 187.0f}},
               {{357.0f, 318.0f}, {543.0f, 229.0f}, {598.0f, 345.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

static xmedia_svp_detect_anchors person_nmv_anchors_four = {
    .anchors = {{{5.0f, 10.0f}, {8.0f, 19.0f}, {14.0f, 28.0f}},
               {{22.0f, 48.0f}, {30.0f, 79.0f}, {53.0f, 128.0f}},
               {{61.0f, 70.0f}, {91.0f, 197.0f}, {128.0f, 284.0f}},
               {{144.0f, 86.0f}, {185.0f, 178.0f}, {227.0f, 302.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

// 后面放context里面
typedef struct {
    xmedia_u8 rcnn_count;
    xmedia_npu_model model;
} xmedia_svp_rcnn_model;

static xmedia_svp_rcnn_model rcnn_model = {0};

static xmedia_void detect_get_rcnn_class_id(xmedia_svp_detect_result_info *detect_result,
    xmedia_svp_alg_type type)
{
    for (xmedia_s32 i = 0; i < detect_result->target_num; i++) {
        if (type == XMEDIA_SVP_ALG_TYPE_PERSON) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_PERSON;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        } else if (type == XMEDIA_SVP_ALG_TYPE_CAR) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_CAR;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        } else if (type == XMEDIA_SVP_ALG_TYPE_PET) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_PET;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        } else if (type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_BIKER;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        } else {
            SVP_TRACE(MODULE_DBG_ERR, "rcnn does not support this type[%d]\n", type);
        }
    }
}

xmedia_s32 rcnn_detect_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules *tmp_module = XMEDIA_NULL;
    xmedia_svp_rcnn_context *rcnn_context = (xmedia_svp_rcnn_context *)context;

    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_init context err !\n");

    rcnn_context->cfg.task_type = cfg.task_type;
    rcnn_context->cfg.module_num = cfg.module_num;
    rcnn_context->cfg.modules = (xmedia_svp_modules *)calloc(cfg.module_num, sizeof(xmedia_svp_modules));
    CHECK_CALLOC_RETURN_ERROR(rcnn_context->cfg.modules);

    memcpy(rcnn_context->cfg.modules, cfg.modules, sizeof(xmedia_svp_modules) * cfg.module_num);

    // 检测模型
    tmp_module = cfg.modules;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "detect model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "detect model pathname err!\n");

    rcnn_context->info.detect_info = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_GOTO_ERROR(rcnn_context->info.detect_info, EXIT);
    set_default_detect_param(rcnn_context->info.detect_info);
    rcnn_context->info.detect_info->w = INPUT_DEFAULT_WIDE;
    rcnn_context->info.detect_info->h = INPUT_DEFAULT_HIGH;
    rcnn_context->info.detect_info->num = DETECTION_MODEL_SINGLE;
    if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PERSON) {
        rcnn_context->info.detect_info->anchors = pd_anchors_four;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_CAR) {
        rcnn_context->info.detect_info->anchors = cd_anchors;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PET) {
        rcnn_context->info.detect_info->anchors = pet_anchors;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV) {
        rcnn_context->info.detect_info->anchors = person_nmv_anchors_four;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "rcnn does not support this type[%d]\n", tmp_module->alg_type);
        goto EXIT;
    }

    ret = detect_init(rcnn_context->info.detect_info, tmp_module->alg_type,
        tmp_module, rcnn_context->info.detect_info->anchors.layer_num);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "detect init model failed !\n");

    // 二阶段模型
    tmp_module = cfg.modules + 1;
    CHECK_SVP_COND_GOTO_ERROR(tmp_module == XMEDIA_NULL, EXIT, "rcnn_model is NULL !\n");

    CHECK_SVP_COND_GOTO_ERROR((tmp_module->load_mode == XMEDIA_SVP_MODEL_FILE) &&
        (check_file_exist(tmp_module->pathname) != XMEDIA_SUCCESS),
        EXIT, "rcnn_model pathname err!\n");

    if (rcnn_model.rcnn_count == 0) {
        ret = npu_load_model(tmp_module, &rcnn_model.model);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "rcnn_model load err!\n");
    }

    rcnn_model.rcnn_count += 1;
    rcnn_context->info.detect_info->attr.classifier_threshold = CLASSIFY_DEFAULT_THR;
    rcnn_context->info.tracker_idx = -1;
    rcnn_context->info.id_flag = (xmedia_bool *)calloc(XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT,
        sizeof(xmedia_bool));
    CHECK_CALLOC_GOTO_ERROR(rcnn_context->info.id_flag, EXIT);

    rcnn_context->info.resize_phyaddr = xmedia_mmz_alloc(XMEDIA_NULL, "img_resize",
        RECO_FRAME_SIZE * RECO_FRAME_SIZE * 3 / 2);
    CHECK_SVP_COND_GOTO_ERROR(rcnn_context->info.resize_phyaddr == 0, EXIT, "img_resize mmz alloc fail !\n");

    return ret;

EXIT:
    rcnn_detect_uninit(rcnn_context);
    return XMEDIA_FAILURE;
}

xmedia_s32 rcnn_detect_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_context *rcnn_context = (xmedia_svp_rcnn_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_uninit context err !\n");

    if (rcnn_context->info.resize_phyaddr != 0) {
        xmedia_mmz_free(rcnn_context->info.resize_phyaddr);
    }

    if (rcnn_model.rcnn_count == 1) {
        ret = npu_unload_model(&rcnn_model.model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "rcnn unload model failed ! \n");
        }
    } else if (rcnn_model.rcnn_count == 0) {
        SVP_TRACE(MODULE_DBG_ERR, "rcnn unload model failed ! rcnn_count err \n");
        return XMEDIA_FAILURE;
    }

    rcnn_model.rcnn_count -= 1;

    if (rcnn_context->info.detect_info != XMEDIA_NULL) {
        if (rcnn_context->info.detect_info->model.user_count != XMEDIA_NULL) {
            ret = detect_deinit(rcnn_context->info.detect_info);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "detect_deinit failed %#x!\n", ret);
            }
        }
        CFREE(rcnn_context->info.detect_info);
    }

    CFREE(rcnn_context->info.id_flag);
    CFREE(rcnn_context->cfg.modules);

    return ret;
}

xmedia_s32 rcnn_detect_set_attr(xmedia_void *context, const xmedia_svp_rcnn_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_context *rcnn_context = (xmedia_svp_rcnn_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_set_attr context err !\n");

    ret = detect_set_attr(rcnn_context->info.detect_info, &task_attr->base_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_set_attr failed %#x!\n", ret);

    ret = svp_bytetracker_set_attr(rcnn_context->info.detect_info, task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_set_attr failed %#x!\n", ret);

    return ret;
}

xmedia_s32 rcnn_detect_get_attr(xmedia_void *context, xmedia_svp_rcnn_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_context *rcnn_context = (xmedia_svp_rcnn_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_get_attr context err !\n");

    memcpy(&task_attr->base_attr, &rcnn_context->info.detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    ret = svp_bytetracker_get_attr(rcnn_context->info.detect_info, &task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_get_attr failed %#x!\n", ret);

    return ret;
}

xmedia_s32 rcnn_detect_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_detect_result_info *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 x1, y1, x2, y2, w, h, padding_size;
    xmedia_u64 crop_phyaddr = 0;
    xmedia_u64 *crop_viraddr = XMEDIA_NULL;
    xmedia_u64 padding_phyaddr = 0;
    xmedia_u64 *padding_viraddr = XMEDIA_NULL;
    xmedia_svp_detect_result_info tmp_result = {0};
    xmedia_svp_rcnn_context *rcnn_context = (xmedia_svp_rcnn_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_process context err !\n");

    xmedia_svp_input_image small_img;
    small_img.frame = input->frame;
    ret = detect_process(rcnn_context->info.detect_info, &small_img,
        output, rcnn_context->info.detect_info->anchors);
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "detect process err !\n");

    detect_get_rcnn_class_id(output, rcnn_context->info.detect_info->type);

    for(xmedia_u8 i = 0; i < output->target_num; i++) {
        svp_ive_img crop_src_img, crop_dst_img, padding_dst_img;
        crop_src_img.width = input->frame->frame.width;
        crop_src_img.hight = input->frame->frame.height;
        crop_src_img.img_addr = input->frame->frame.addr.y_phy_addr;

        x1 = (xmedia_s32)roundf(output->targets[i].rect.x1 / 2) * 2;
        y1 = (xmedia_s32)roundf(output->targets[i].rect.y1 / 2) * 2;
        x2 = (xmedia_s32)roundf(output->targets[i].rect.x2 / 2) * 2;
        y2 = (xmedia_s32)roundf(output->targets[i].rect.y2 / 2) * 2;
        w = SVP_ALIGN_UP(abs(x2 - x1), SVP_ALIGN_BYTE);
        h = SVP_ALIGN_UP(abs(y2 - y1), SVP_ALIGN_BYTE);
        padding_size = STD_MAX(w, h);
        if(w < VGS_LIMIT_MIN_INIMG_W || h < VGS_LIMIT_MIN_INIMG_W) {
            continue;
        }

        ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "img_crop", &crop_phyaddr,
                                   (xmedia_void **)&crop_viraddr, w * h * 3/2);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "mmz_alloc and map error !!\n");

        crop_dst_img.width = w;
        crop_dst_img.hight = h;
        crop_dst_img.img_addr = crop_phyaddr;
        ret = ive_crop(crop_src_img, crop_dst_img, x1, y1);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "ive_crop error !!\n");

        ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "img_padding", &padding_phyaddr,
                                   (xmedia_void **)&padding_viraddr, padding_size* padding_size * 3/2);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "mmz_alloc and map error !!\n");

        padding_dst_img.width = padding_size;
        padding_dst_img.hight = padding_size;
        padding_dst_img.img_addr = padding_phyaddr;
         /* Y:0xff 背景全部涂为白色 */
        memset((xmedia_void*)padding_viraddr, 0xff, padding_dst_img.width * padding_dst_img.hight);
        /* UV:0x80 固定透明色 */
        memset(((xmedia_void*)padding_viraddr + padding_dst_img.width * padding_dst_img.hight), 0x80,
            padding_dst_img.width * padding_dst_img.hight / 2);

        x1 = (padding_size - w) / 2;
        y1 = (padding_size - h) / 2;
        ret = svp_ive_padding(crop_dst_img, padding_dst_img, x1, y1);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_ive_padding error !!\n");

        xmedia_video_frame_info input_resize_frame = {0};
        xmedia_video_frame_info output_resize_frame = {0};
        input_resize_frame.frame.width = padding_dst_img.width;
        input_resize_frame.frame.height = padding_dst_img.hight;
        input_resize_frame.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        input_resize_frame.frame.stride.y_stride = padding_dst_img.width;
        input_resize_frame.frame.stride.c_stride = padding_dst_img.width;
        input_resize_frame.frame.addr.y_phy_addr = padding_phyaddr;
        input_resize_frame.frame.addr.c_phy_addr =
            padding_dst_img.img_addr + padding_dst_img.width * padding_dst_img.hight;

        output_resize_frame.frame.width = RECO_FRAME_SIZE;
        output_resize_frame.frame.height = RECO_FRAME_SIZE;
        output_resize_frame.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        output_resize_frame.frame.stride.y_stride = RECO_FRAME_SIZE;
        output_resize_frame.frame.stride.c_stride = RECO_FRAME_SIZE;
        output_resize_frame.frame.addr.y_phy_addr = rcnn_context->info.resize_phyaddr;
        output_resize_frame.frame.addr.c_phy_addr =
            rcnn_context->info.resize_phyaddr + RECO_FRAME_SIZE * RECO_FRAME_SIZE;

        ret = svp_vgs_resize(&input_resize_frame, &output_resize_frame);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_vgs_resize error !!\n");

#if 0
        if (access("crop.bin", 0) == 0) {
            remove("crop.bin");
        }
        FILE *fp_000 = fopen("crop.bin", "wb");
        printf("w :%d h :%d\n",w, h);
        fwrite(crop_viraddr, w*h*3/2, 1, fp_000);
        fclose(fp_000);

        if (access("padding.bin", 0) == 0) {
            remove("padding.bin");
        }
        FILE *fp_001 = fopen("padding.bin", "wb");
        printf("padding :%d\n",padding_size);
        fwrite(padding_viraddr, padding_size*padding_size*3/2, 1, fp_001);
        fclose(fp_001);

        if (access("resize.bin", 0) == 0) {
            remove("resize.bin");
        }
        FILE *fp_002 = fopen("resize.bin", "wb");
        fwrite(resize_viraddr, RECO_FRAME_SIZE*RECO_FRAME_SIZE*3/2, 1, fp_002);
        fclose(fp_002);
#endif
        svp_mmz_unmap_and_free(padding_phyaddr, padding_viraddr);
        svp_mmz_unmap_and_free(crop_phyaddr, crop_viraddr);

        ret = npu_run_model(&rcnn_model.model, rcnn_context->info.resize_phyaddr);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "npu_run_model error !!\n");

        xmedia_u8 *addr;
        xmedia_float arr[CLASSIFY_COUNT] = {0};
        xmedia_float result_arr[CLASSIFY_COUNT] = {0};
        addr = (xmedia_u8 *)rcnn_model.model.output.tensor[0].addr;
        for (xmedia_u8 m = 0; m < CLASSIFY_COUNT; m++) {
            arr[m] = dequantize(addr[m], rcnn_model.model.output.tensor[0].quant.scale,
                 rcnn_model.model.output.tensor[0].quant.zp);
        }

        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        if (rcnn_context->info.detect_info->type == XMEDIA_SVP_ALG_TYPE_PERSON) {
            if (result_arr[SVP_CLASS_RCNN_PERSON] >= rcnn_context->info.detect_info->attr.classifier_threshold ||
                result_arr[SVP_CLASS_RCNN_BIKER] >= rcnn_context->info.detect_info->attr.classifier_threshold ||
                result_arr[SVP_CLASS_RCNN_MOTORER] >= rcnn_context->info.detect_info->attr.classifier_threshold ||
                result_arr[SVP_CLASS_RCNN_TRICYCLER] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_PERSON];
                tmp_result.target_num++;
            }
        } else if (rcnn_context->info.detect_info->type == XMEDIA_SVP_ALG_TYPE_CAR) {
            if (result_arr[SVP_CLASS_RCNN_CAR] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_CAR];
                tmp_result.target_num++;
            }
        } else if (rcnn_context->info.detect_info->type == XMEDIA_SVP_ALG_TYPE_PET) {
            if (result_arr[SVP_CLASS_RCNN_PET] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_PET];
                tmp_result.target_num++;
            }
        } else if (rcnn_context->info.detect_info->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV) {
            if (result_arr[SVP_CLASS_RCNN_BIKER] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_BIKER];
                tmp_result.targets[tmp_result.target_num].class_type = XMEDIA_SVP_CLASS_TYPE_BIKER;
                tmp_result.target_num++;
            } else if (result_arr[SVP_CLASS_RCNN_MOTORER] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_MOTORER];
                tmp_result.targets[tmp_result.target_num].class_type = XMEDIA_SVP_CLASS_TYPE_MOTORER;
                tmp_result.target_num++;
            } else if (result_arr[SVP_CLASS_RCNN_TRICYCLER] >= rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].detect_score = result_arr[SVP_CLASS_RCNN_TRICYCLER];
                tmp_result.targets[tmp_result.target_num].class_type = XMEDIA_SVP_CLASS_TYPE_TRICYCLER;
                tmp_result.target_num++;
            }
        } else {
            SVP_TRACE(MODULE_DBG_ERR, "error detect type[%d] !\n", rcnn_context->info.detect_info->type);
        }
    }
    output->target_num = tmp_result.target_num;
    memcpy(output, &tmp_result, sizeof(xmedia_svp_detect_result_info));

    if (rcnn_context->info.detect_info->tracklet.enable == XMEDIA_TRUE) {
        ret = svp_bytetracker(output, &rcnn_context->info.detect_info->tracklet,
            rcnn_context->info.detect_info, &rcnn_context->info.tracker_idx, rcnn_context->info.id_flag);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_bytetracker failed, ret=0x%x\n", ret);
        }
    }

    return XMEDIA_SUCCESS;

EXIT:
    if (padding_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(padding_phyaddr, padding_viraddr);
    }

    if (crop_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(crop_phyaddr, crop_viraddr);
    }

    return XMEDIA_FAILURE;
}
