#include "rcnn_detect_720p.h"

#define IVE_TARGET_SAD 1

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
        if (type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
            if (detect_result->targets[i].class_type == 0) {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_PERSON;
            } else {
                detect_result->targets[i].class_type = XMEDIA_SVP_CLASS_TYPE_MAX;
            }
        } else {
            SVP_TRACE(MODULE_DBG_ERR, "rcnn does not support this type[%d]\n", type);
        }
    }
}

xmedia_s32 rcnn_detect_720p_init(xmedia_void *context, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules *tmp_module = XMEDIA_NULL;
    xmedia_svp_rcnn_720p_context *rcnn_context = (xmedia_svp_rcnn_720p_context *)context;

    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_720p_init context err !\n");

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
    rcnn_context->info.detect_info->w = INPUT_720P_WIDE;
    rcnn_context->info.detect_info->h = INPUT_720P_HIGH;
    rcnn_context->info.detect_info->num = DETECTION_MODEL_SINGLE;
    if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PERSON) {
        rcnn_context->info.detect_info->anchors = pd_anchors_four;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_CAR) {
        rcnn_context->info.detect_info->anchors = cd_anchors;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PET) {
        rcnn_context->info.detect_info->anchors = pet_anchors;
    } else if (tmp_module->alg_type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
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

#ifdef IVE_TARGET_SAD
    rcnn_context->info.sad_pre_img.width = INPUT_720P_WIDE;
    rcnn_context->info.sad_pre_img.hight = INPUT_720P_HIGH;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "sad_dma_buf", &rcnn_context->info.sad_pre_img.img_addr,
                                (xmedia_void **)&rcnn_context->info.sad_pre_img.vir_addr,
                                INPUT_720P_WIDE * INPUT_720P_HIGH * 3 / 2); // 需要yuv400
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "mmz alloc and map error !!\n");
    rcnn_context->info.pre_img_fill = XMEDIA_FALSE;
#endif
    return ret;

EXIT:
    rcnn_detect_720p_uninit(rcnn_context);
    return XMEDIA_FAILURE;
}

xmedia_s32 rcnn_detect_720p_uninit(xmedia_void *context)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_720p_context *rcnn_context = (xmedia_svp_rcnn_720p_context *)context;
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
#ifdef IVE_TARGET_SAD
    if (rcnn_context->info.sad_pre_img.vir_addr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(rcnn_context->info.sad_pre_img.img_addr, rcnn_context->info.sad_pre_img.vir_addr);
    }
#endif
    return ret;
}

xmedia_s32 rcnn_detect_720p_set_attr(xmedia_void *context, const xmedia_svp_rcnn_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_720p_context *rcnn_context = (xmedia_svp_rcnn_720p_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_set_attr context err !\n");

    ret = detect_set_attr(rcnn_context->info.detect_info, &task_attr->base_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect_set_attr failed %#x!\n", ret);

    ret = svp_bytetracker_set_attr(rcnn_context->info.detect_info, task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_set_attr failed %#x!\n", ret);

    return ret;
}

xmedia_s32 rcnn_detect_720p_get_attr(xmedia_void *context, xmedia_svp_rcnn_attr *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_rcnn_720p_context *rcnn_context = (xmedia_svp_rcnn_720p_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_get_attr context err !\n");

    memcpy(&task_attr->base_attr, &rcnn_context->info.detect_info->attr, sizeof(xmedia_svp_detect_base_attr));
    ret = svp_bytetracker_get_attr(rcnn_context->info.detect_info, &task_attr->bytetracker_attr);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "svp_bytetracker_get_attr failed %#x!\n", ret);

    return ret;
}

#ifdef IVE_TARGET_SAD
static xmedia_s32 svp_ive_dma_image(xmedia_video_frame_info *pst_frame_info, svp_ive_img *pst_dst, xmedia_bool b_instant)
{
    xmedia_s32 s32_ret;
    xmedia_ive_handle h_ive_handle;
    xmedia_ive_src_data_s st_src_data;
    xmedia_ive_dst_data_s st_dst_data;
    xmedia_ive_dma_ctrl_s st_ctrl = {XMEDIA_IVE_DMA_MODE_DIRECT_COPY,0};
    xmedia_bool b_finish = XMEDIA_FALSE;
    xmedia_bool b_block = XMEDIA_TRUE;

    //fill src
    st_src_data.u64phyaddr = pst_frame_info->frame.addr.y_phy_addr;
    st_src_data.u32width   = pst_frame_info->frame.width;
    st_src_data.u32height  = pst_frame_info->frame.height;
    st_src_data.u32stride  = pst_frame_info->frame.stride.y_stride;

    //fill dst
    st_dst_data.u64phyaddr = pst_dst->img_addr;
    st_dst_data.u32width   = pst_dst->width;
    st_dst_data.u32height  = pst_dst->hight;
    st_dst_data.u32stride  = SVP_ALIGN_UP(pst_dst->width, SVP_ALIGN_BYTE);

    s32_ret = xmedia_ive_dma(&h_ive_handle, &st_src_data, &st_dst_data, &st_ctrl, b_instant);
    if (XMEDIA_SUCCESS != s32_ret) {
        printf("error(%#x),xmedia_ive_query failed!\n",s32_ret);
    }
    if (XMEDIA_TRUE == b_instant) {
        s32_ret = xmedia_ive_query(h_ive_handle,&b_finish,b_block);
        while(ERR_CODE_IVE_QUERY_TIMEOUT == s32_ret) {
            usleep(100);
            s32_ret = xmedia_ive_query(h_ive_handle,&b_finish,b_block);
        }
        if (XMEDIA_SUCCESS != s32_ret) {
            printf("error(%#x),xmedia_ive_query failed!\n",s32_ret);
        }
    }

    return XMEDIA_SUCCESS;
}


static xmedia_s32 rcnn_ive_sad(svp_ive_img img_a, svp_ive_img img_b, xmedia_ive_dst_image_s *thr_val)
{
    xmedia_s32 ret;
    xmedia_ive_handle handle;
    xmedia_ive_sad_ctrl_s pst_sad_ctrl;
    xmedia_bool b_block = XMEDIA_TRUE;
    xmedia_bool b_finish = XMEDIA_FALSE;

    xmedia_ive_src_image_s src_img;
    src_img.en_type = XMEDIA_IVE_IMAGE_TYPE_U8C1;
    src_img.u32width = img_a.width;
    src_img.u32height = img_a.hight;
    src_img.au32stride[0] = SVP_ALIGN_UP(img_a.width, SVP_ALIGN_BYTE);
    src_img.au64viraddr[0] = 0;
    src_img.au64phyaddr[0] = img_a.img_addr;

    xmedia_ive_src_image_s dst_img;
    dst_img.en_type = XMEDIA_IVE_IMAGE_TYPE_U8C1;
    dst_img.u32width = img_b.width;
    dst_img.u32height = img_b.hight;
    dst_img.au32stride[0] = SVP_ALIGN_UP(img_b.width, SVP_ALIGN_BYTE);
    dst_img.au64viraddr[0] = 0;
    dst_img.au64phyaddr[0] = img_b.img_addr;

    pst_sad_ctrl.en_mode = XMEDIA_IVE_SAD_MODE_MB_4X4;
    pst_sad_ctrl.en_out_ctrl = XMEDIA_IVE_SAD_OUT_CTRL_THRESH;
    pst_sad_ctrl.u16_thr = 200;
    pst_sad_ctrl.u8_max_val = 1;
    pst_sad_ctrl.u8_min_val = 0;

    ret = xmedia_ive_sad(&handle, &src_img, &dst_img, NULL, thr_val, &pst_sad_ctrl, XMEDIA_FALSE);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_ive_sad failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = xmedia_ive_query(handle, &b_finish, b_block);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret) {
        usleep(100);
        ret = xmedia_ive_query(handle, &b_finish, b_block);
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ive_sad_and_calthr(svp_ive_img img_a, svp_ive_img img_b, xmedia_bool *is_change,
                                     xmedia_ive_dst_image_s *thr_val, xmedia_u32 change_thr)
{
    xmedia_s32 ret;
    xmedia_u32 i, j;
    xmedia_u32 sum = 0;
    *is_change = XMEDIA_FALSE;
    xmedia_u8 *thr_viraddr = NULL;
    ret = rcnn_ive_sad(img_a, img_b, thr_val);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "rcnn xmedia_ive_sad failed !\n");

    thr_viraddr = (xmedia_u8 *)(xmedia_intptr_t)thr_val->au64viraddr[0];
    for (i = 0; i < thr_val->u32height; i++) {
        for (j = 0; j < thr_val->u32width; j++) {
            sum += thr_viraddr[i * thr_val->au32stride[0] + j];
            if (sum > change_thr) {
                *is_change = XMEDIA_TRUE;
           //     printf("-----------------------------------------------------------------------------[%d]\n",sum);
                return XMEDIA_SUCCESS;
            }
        }
    }

    return XMEDIA_SUCCESS;
}
#endif
xmedia_s32 rcnn_detect_720p_process(xmedia_void *context, const xmedia_svp_task_input *input,
    xmedia_svp_detect_result_info *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 x1, y1, x2, y2, w, h, padding_size;
    xmedia_u64 it_phyaddr = 0;
    xmedia_void *it_viraddr = XMEDIA_NULL;
    xmedia_svp_detect_result_info tmp_result = {0};
    xmedia_svp_rcnn_720p_context *rcnn_context = (xmedia_svp_rcnn_720p_context *)context;
    CHECK_SVP_COND_RETURN_ERROR(rcnn_context == XMEDIA_NULL, "rcnn_detect_process context err !\n");

#ifdef IVE_TARGET_SAD
    if (rcnn_context->info.pre_img_fill == XMEDIA_FALSE) {
        ret = svp_ive_dma_image(input->frame, &rcnn_context->info.sad_pre_img, XMEDIA_TRUE);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "rcnn_detect_process dma_image err !\n");
        rcnn_context->info.pre_img_fill = XMEDIA_TRUE;
        return XMEDIA_SUCCESS;
    }
#endif
    svp_ive_img crop_src_img;
    crop_src_img.width = input->frame->frame.width;
    crop_src_img.hight = input->frame->frame.height;
    crop_src_img.img_addr = input->frame->frame.addr.y_phy_addr;

    xmedia_svp_input_image small_img;
    small_img.frame = input->frame;
    ret = detect_process(rcnn_context->info.detect_info, &small_img,
        output, rcnn_context->info.detect_info->anchors);
    CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "detect process err !\n");

    detect_get_rcnn_class_id(output, rcnn_context->info.detect_info->type);
    for(xmedia_u8 i = 0; i < output->target_num; i++) {
        svp_ive_img crop_dst_img, padding_dst_img;
        x1 = (xmedia_s32)roundf(output->targets[i].rect.x1 / 2) * 2;
        y1 = (xmedia_s32)roundf(output->targets[i].rect.y1 / 2) * 2;
        x2 = (xmedia_s32)roundf(output->targets[i].rect.x2 / 2) * 2;
        y2 = (xmedia_s32)roundf(output->targets[i].rect.y2 / 2) * 2;
        if ((abs(x2 - x1) < VGS_LIMIT_MIN_INIMG_W * 2) || (abs(y2 - y1) < VGS_LIMIT_MIN_INIMG_H * 2)) {
            // 720p下过滤32*32
            continue;
        }
        w = SVP_ALIGN_UP(abs(x2 - x1), SVP_ALIGN_BYTE);
        h = SVP_ALIGN_UP(abs(y2 - y1), SVP_ALIGN_BYTE);
        if (((x1 + w) > INPUT_720P_WIDE) || ((y1 + h) > INPUT_720P_HIGH)) {
            continue;
        }
        padding_size = STD_MAX(w, h);
        // 申请复合内存，多处使用
        ret = svp_mmz_alloc_and_map_cache(XMEDIA_NULL, "svp_it_buf", &it_phyaddr,
                                   (xmedia_void **)&it_viraddr,
                                   (w * h * 3 / 2) + (w * h * 3 / 2) +
                                   (SVP_ALIGN_UP(w / 4, SVP_ALIGN_BYTE) * h / 4) + // sad计算为4x4
                                   (padding_size * padding_size * 3 / 2));
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "mmz_alloc and map error !!\n");

        crop_dst_img.width = w;
        crop_dst_img.hight = h;
        crop_dst_img.img_addr = it_phyaddr;
        crop_dst_img.vir_addr = it_viraddr;
        ret = ive_crop(crop_src_img, crop_dst_img, x1, y1);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "ive_crop error !!\n");

#ifdef IVE_TARGET_SAD
        xmedia_bool is_change = XMEDIA_FALSE;
        svp_ive_img crop_pre_dst_img;
        crop_pre_dst_img.width = w;
        crop_pre_dst_img.hight = h;
        crop_pre_dst_img.img_addr = it_phyaddr + (w * h * 3 / 2);
        crop_pre_dst_img.vir_addr = it_viraddr + (w * h * 3 / 2);
        ret = ive_crop(rcnn_context->info.sad_pre_img, crop_pre_dst_img, x1, y1);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "ive_crop_sad error !!\n");

        xmedia_ive_src_image_s thr_val;
        thr_val.en_type   = XMEDIA_IVE_IMAGE_TYPE_U8C1;
        thr_val.u32width  = w / 4; // 注意是4x4 SAD
        thr_val.u32height = h / 4;
        thr_val.au32stride[0] = SVP_ALIGN_UP(w / 4, SVP_ALIGN_BYTE);
        thr_val.au64viraddr[0] = (xmedia_u64)(xmedia_uintptr_t)(it_viraddr + (w * h * 3 / 2) + (w * h * 3 / 2));
        thr_val.au64phyaddr[0] = it_phyaddr + (w * h * 3 / 2) + (w * h * 3 / 2);
        // 阈值暂无需求外部设置
        // 高于阈值判定为运动状态, 阈值默认设置为22, 可由rcnn_context->info.change_thr配置
        ret = ive_sad_and_calthr(crop_dst_img, crop_pre_dst_img, &is_change, &thr_val, 22);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "ive_sad_calluma error !!\n");
        if (is_change == XMEDIA_FALSE) {
            if (it_viraddr != XMEDIA_NULL || it_phyaddr != 0) {
                svp_mmz_unmap_and_free(it_phyaddr, it_viraddr);
            }
            continue;
        }
#endif
        padding_dst_img.width = padding_size;
        padding_dst_img.hight = padding_size;
        padding_dst_img.img_addr = it_phyaddr + (w * h * 3 / 2) + (w * h * 3 / 2) +
                                   (SVP_ALIGN_UP(w / 4, SVP_ALIGN_BYTE) * h / 4);
        padding_dst_img.vir_addr = it_viraddr + (w * h * 3 / 2) + (w * h * 3 / 2) +
                                   (SVP_ALIGN_UP(w / 4, SVP_ALIGN_BYTE) * h / 4);
        // Y:0xff 背景全部涂为白色
        memset((xmedia_void*)padding_dst_img.vir_addr, 0xff, padding_dst_img.width * padding_dst_img.hight);
        // UV:0x80 固定透明色
        memset(((xmedia_void*)padding_dst_img.vir_addr + padding_dst_img.width * padding_dst_img.hight), 0x80,
            padding_dst_img.width * padding_dst_img.hight / 2);

        x1 = (padding_size - w) / 2;
        y1 = (padding_size - h) / 2;
        xmedia_mmz_flush_cache(it_phyaddr, it_viraddr, (w * h * 3 / 2) + (w * h * 3 / 2) +
                                                       (SVP_ALIGN_UP(w / 4, SVP_ALIGN_BYTE) * h / 4) +
                                                       (padding_size * padding_size * 3 / 2));
        ret = svp_ive_padding(crop_dst_img, padding_dst_img, x1, y1);
        CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT, "svp_ive_padding error !!\n");

        xmedia_video_frame_info input_resize_frame = {0};
        xmedia_video_frame_info output_resize_frame = {0};
        input_resize_frame.frame.width = padding_dst_img.width;
        input_resize_frame.frame.height = padding_dst_img.hight;
        input_resize_frame.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        input_resize_frame.frame.stride.y_stride = padding_dst_img.width;
        input_resize_frame.frame.stride.c_stride = padding_dst_img.width;
        input_resize_frame.frame.addr.y_phy_addr = padding_dst_img.img_addr;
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
        // ainr下检测人形，调优使用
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

        if (it_viraddr != XMEDIA_NULL || it_phyaddr != 0) {
            svp_mmz_unmap_and_free(it_phyaddr, it_viraddr);
        }
        ret = npu_run_model(&rcnn_model.model, rcnn_context->info.resize_phyaddr);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "npu_run_model error !!\n");

        xmedia_u8 *addr;
        xmedia_float arr[2] = {0}; // 特殊二分类模型(人形)
        xmedia_float result_arr[2] = {0};
        addr = (xmedia_u8 *)rcnn_model.model.output.tensor[0].addr;
        for (xmedia_u8 m = 0; m < 2; m++) {
            arr[m] = dequantize(addr[m], rcnn_model.model.output.tensor[0].quant.scale,
                 rcnn_model.model.output.tensor[0].quant.zp);
        }
        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);
#if 0
        printf("=============[%.2f] [%.2f] [%.2f]\n", result_arr[0], result_arr[1],
                                                      rcnn_context->info.detect_info->attr.classifier_threshold);
#endif
        if (rcnn_context->info.detect_info->type == XMEDIA_SVP_ALG_TYPE_PERSON_NMV_720P) {
            if (result_arr[0] < result_arr[1] &&
                result_arr[1] > rcnn_context->info.detect_info->attr.classifier_threshold) {
                tmp_result.targets[tmp_result.target_num] = output->targets[i];
                tmp_result.targets[tmp_result.target_num].classfier_score = result_arr[SVP_CLASS_RCNN_PERSON];
                tmp_result.targets[tmp_result.target_num].class_type = XMEDIA_SVP_CLASS_TYPE_PERSON;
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

#ifdef IVE_TARGET_SAD
    // 当前帧，赋值给上一帧
    if (rcnn_context->info.pre_img_fill == XMEDIA_TRUE) {
        ret = svp_ive_dma_image(input->frame, &rcnn_context->info.sad_pre_img, XMEDIA_TRUE);
        CHECK_SVP_COND_RETURN_ERROR(ret != XMEDIA_SUCCESS, "rcnn_detect_process dma pre image err !\n");
    }
#endif
    return XMEDIA_SUCCESS;

EXIT:
    if (it_viraddr != XMEDIA_NULL || it_phyaddr != 0) {
        svp_mmz_unmap_and_free(it_phyaddr, it_viraddr);
    }

    return XMEDIA_FAILURE;
}
