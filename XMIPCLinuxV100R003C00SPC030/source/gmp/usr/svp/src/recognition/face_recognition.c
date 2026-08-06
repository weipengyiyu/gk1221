#include <math.h>
#include "face_recognition.h"
#include "persptrans.h"
#include "libalg_api.h"

// 具体见训练的 .yaml 文件中的anchors
static xmedia_svp_detect_anchors fd_anchors = {
    .anchors = {{{6.0f, 7.0f}, {9.0f, 11.0f}, {13.0f, 16.0f}},
               {{18.0f, 23.0f}, {26.0f, 33.0f}, {37.0f, 47.0f}},
               {{54.0f, 67.0f}, {77.0f, 104.0f}, {112.0f, 154.0f}},
               {{174.0f, 238.0f}, {258.0f, 355.0f}, {455.0f, 568.0f}}},
    .layer_num = LAYER_NUM_FOUR,
};

// 人脸关键点 预设标准坐标
static svp_keypoint_point persets_point = {
    .point_arry = {{38.2946, 51.6963}, {73.5318, 51.5014},
                   {56.0252, 71.7366}, {41.5493, 92.3655},
                   {70.7299, 92.2041}},
};

// bytetracker id flag
static xmedia_s32 g_fr_tracker_idx = -1;
static xmedia_bool g_fr_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};
static xmedia_bool g_debug_file_init_flag = XMEDIA_FALSE;

static time_t timer;
static struct tm* tm_info;

#ifdef FR_DEBUG_SAVE_FILE
// static xmedia_s32 face_img_idx = 0;
static xmedia_s32 wrap_img_idx = 0;
#endif

xmedia_s32 keypoint_init(keypoint_attr *attr, const xmedia_svp_fr_model *model)
{
    xmedia_s32 ret;

    if ((attr == NULL) || (model == NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "keypoint_init param is NULL !\n");
        return XMEDIA_FAILURE;
    }

    xmedia_svp_modules fr_keypoint_model;
    fr_keypoint_model.load_mode = model->model_type;
    fr_keypoint_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    fr_keypoint_model.pathname = model->model_info[1].file.pathname;
    fr_keypoint_model.buf = model->model_info[1].mem.buf;
    fr_keypoint_model.len = model->model_info[1].mem.len;

    ret = npu_load_model(&fr_keypoint_model, &(attr->npu_model));
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "keypoint load model failed ! \n");
        return XMEDIA_FAILURE;
    }
    *(attr->npu_model.user_count) += 1;

    return XMEDIA_SUCCESS;
}

xmedia_s32 recognition_init(recognition_attr *attr, xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    ret = npu_load_model(model, &attr->npu_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "recognition load model failed ! \n");
        return XMEDIA_FAILURE;
    }
    *(attr->npu_model.user_count) += 1;
    return XMEDIA_SUCCESS;
}

xmedia_s32 fr_module_init(xmedia_svp_fr_module *mod, const xmedia_svp_fr_model *model)
{
    xmedia_s32 ret;
    xmedia_svp_modules fr_detect_model;
    xmedia_svp_modules fr_recognition_model;
    xmedia_u32 dt_worksize, rg_worksize;

    fr_detect_model.load_mode = model->model_type;
    fr_detect_model.pathname = model->model_info[0].file.pathname;
    fr_detect_model.buf = model->model_info[0].mem.buf;
    fr_detect_model.len = model->model_info[0].mem.len;
    fr_detect_model.alg_type = XMEDIA_SVP_ALG_TYPE_PERSON;
    fr_detect_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    fr_recognition_model.load_mode = model->model_type;
    fr_recognition_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    fr_recognition_model.pathname = model->model_info[2].file.pathname;
    fr_recognition_model.buf = model->model_info[2].mem.buf;
    fr_recognition_model.len = model->model_info[2].mem.len;

    ret = npu_querysize_model_size(&fr_detect_model, &dt_worksize);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "npu_querysize_model_size failed ! \n");
        return XMEDIA_FAILURE;
    }

    ret = npu_querysize_model_size(&fr_recognition_model, &rg_worksize);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "npu_querysize_model_size failed ! \n");
        return XMEDIA_FAILURE;
    }
    mod->fr_detect_attr = (detect_param *)calloc(1, sizeof(detect_param));
    if (mod->fr_detect_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "alloc failed !\n");
        return XMEDIA_FAILURE;
    }
    set_default_detect_param(mod->fr_detect_attr);
    mod->fr_detect_attr->tracklet.enable = XMEDIA_TRUE;
    mod->fr_detect_attr->w = INPUT_DEFAULT_WIDE;
    mod->fr_detect_attr->h = INPUT_DEFAULT_HIGH;
    mod->fr_detect_attr->num = DETECTION_MODEL_SINGLE;
    mod->fr_detect_attr->anchors = fd_anchors;
    mod->fr_recognition_attr = (recognition_attr *)calloc(1, sizeof(recognition_attr));
    if (mod->fr_recognition_attr == XMEDIA_NULL) {
        CFREE(mod->fr_detect_attr);
        SVP_TRACE(MODULE_DBG_NOTICE, "alloc failed !\n");
        return XMEDIA_FAILURE;
    }

    if (dt_worksize < rg_worksize) {
        ret = recognition_init(mod->fr_recognition_attr, &fr_recognition_model);
        if (ret != XMEDIA_SUCCESS) {
            CFREE(mod->fr_recognition_attr);
            CFREE(mod->fr_detect_attr);
            SVP_TRACE(MODULE_DBG_NOTICE, "recognition_init failed ! \n");
            return XMEDIA_FAILURE;
        }

        ret = detect_init(mod->fr_detect_attr, XMEDIA_SVP_ALG_TYPE_FACE, &fr_detect_model,
                        mod->fr_detect_attr->anchors.layer_num);
        if (ret != XMEDIA_SUCCESS) {
            npu_unload_model(&mod->fr_recognition_attr->npu_model);
            CFREE(mod->fr_recognition_attr);
            CFREE(mod->fr_detect_attr);
            SVP_TRACE(MODULE_DBG_NOTICE, "detect_init failed ! \n");
            return XMEDIA_FAILURE;
        }
    } else {
        ret = detect_init(mod->fr_detect_attr, XMEDIA_SVP_ALG_TYPE_FACE, &fr_detect_model,
                        mod->fr_detect_attr->anchors.layer_num);
        if (ret != XMEDIA_SUCCESS) {
            CFREE(mod->fr_recognition_attr);
            CFREE(mod->fr_detect_attr);
            SVP_TRACE(MODULE_DBG_NOTICE, "detect_init failed ! \n");
            return XMEDIA_FAILURE;
        }
        ret = recognition_init(mod->fr_recognition_attr, &fr_recognition_model);
        if (ret != XMEDIA_SUCCESS) {
            detect_deinit(mod->fr_detect_attr);
            CFREE(mod->fr_recognition_attr);
            CFREE(mod->fr_detect_attr);
            SVP_TRACE(MODULE_DBG_NOTICE, "recognition_init failed ! \n");
            return XMEDIA_FAILURE;
        }
    }

    mod->fr_keypoint_attr = (keypoint_attr *)calloc(1, sizeof(keypoint_attr));
    if (mod->fr_keypoint_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "alloc failed !\n");
        fr_module_uninit(mod);
        return XMEDIA_FAILURE;
    }
    ret = keypoint_init(mod->fr_keypoint_attr, model);
    if (ret != XMEDIA_SUCCESS) {
        fr_module_uninit(mod);
        SVP_TRACE(MODULE_DBG_NOTICE, "keypoint_init failed ! \n");
        return XMEDIA_FAILURE;
    }

    mod->sobel_attr = (ive_sobel_attr*)calloc(1, sizeof(ive_sobel_attr));
    if (mod->sobel_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "alloc failed !\n");
        fr_module_uninit(mod);
        return XMEDIA_FAILURE;
    }
    ret = ive_sobel_init(mod->sobel_attr);
    if (ret != XMEDIA_SUCCESS) {
        fr_module_uninit(mod);
        SVP_TRACE(MODULE_DBG_NOTICE, "sobel init failed ! \n");
        return XMEDIA_FAILURE;
    }
    mod->pose_attr.clockwise_thres =  FR_DEFAULT_FACE_POSE;
    mod->pose_attr.anticlockwise_thres =  FR_DEFAULT_FACE_POSE;
    mod->pose_attr.left_thres = FR_DEFAULT_FACE_POSE;
    mod->pose_attr.right_thres = FR_DEFAULT_FACE_POSE;
    mod->pose_attr.upward_thres = FR_DEFAULT_FACE_POSE;
    mod->pose_attr.downward_thres = FR_DEFAULT_FACE_POSE;
    mod->fr_keypoint_attr->keypoint_thres = FR_DEFAULT_KEYPOINT_THRES;
    mod->debug_enable = XMEDIA_FALSE;
    mod->debug_file = XMEDIA_NULL;
    mod->luma_thres = DEFAULT_FACE_LUMA;

    return XMEDIA_SUCCESS;
}

xmedia_s32 fr_module_uninit(xmedia_svp_fr_module *mod)
{
    xmedia_s32 ret;
    if (mod == NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "fr_module_uninit param err ! \n");
        return XMEDIA_FAILURE;
    }

    if (mod->sobel_attr != XMEDIA_NULL) {
        ive_sobel_uninit(mod->sobel_attr);
        free(mod->sobel_attr);
        mod->sobel_attr = XMEDIA_NULL;
    }

    if (mod->fr_recognition_attr != NULL) {
        ret = npu_unload_model(&mod->fr_recognition_attr->npu_model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fr_recognition unload modle failed ! \n");
            return XMEDIA_FAILURE;
        }
        free(mod->fr_recognition_attr);
        mod->fr_recognition_attr = XMEDIA_NULL;
    }

    if (mod->fr_keypoint_attr != NULL) {
        ret = npu_unload_model(&mod->fr_keypoint_attr->npu_model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fr_keypoint_attr unload modle failed ! \n");
            return XMEDIA_FAILURE;
        }
        free(mod->fr_keypoint_attr);
        mod->fr_keypoint_attr = XMEDIA_NULL;
    }

    if (mod->fr_detect_attr != NULL) {
        ret = npu_unload_model(&mod->fr_detect_attr->model);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fr_detect_attr unload modle failed ! \n");
            return XMEDIA_FAILURE;
        }
        free(mod->fr_detect_attr);
        mod->fr_detect_attr = XMEDIA_NULL;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 get_keypoint_result(svp_keypoint_targets *keypoint_targets, xmedia_npu_model* npu_model, xmedia_float *keypoint_score)
{
    xmedia_u8 *addr;
    xmedia_s32 i;
    xmedia_float arr[2] = {0};
    xmedia_float result_arr[2] = {0};

    if (keypoint_targets == XMEDIA_NULL || npu_model == XMEDIA_NULL ||
        npu_model->output.tensor[0].addr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR," param abnormal,  get_keypoint_result failed !\n");
        return XMEDIA_FAILURE;
    }

    addr = (xmedia_u8 *)npu_model->output.tensor[0].addr;
    for(i = 0; i < 5; i++) {
        keypoint_targets->keypoint_arry[i].x = dequantize(addr[i * 2], npu_model->output.tensor[0].quant.scale,
                                    npu_model->output.tensor[0].quant.zp);
        keypoint_targets->keypoint_arry[i].y =  dequantize(addr[i * 2 + 1], npu_model->output.tensor[0].quant.scale,
                                    npu_model->output.tensor[0].quant.zp);
    }

    addr = (xmedia_u8 *)npu_model->output.tensor[1].addr;
    arr[0] = dequantize(addr[0], npu_model->output.tensor[1].quant.scale, npu_model->output.tensor[1].quant.zp);
    arr[1] = dequantize(addr[1], npu_model->output.tensor[1].quant.scale, npu_model->output.tensor[1].quant.zp);
    softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);
    *keypoint_score = result_arr[0];

    return XMEDIA_SUCCESS;
}

static xmedia_void fr_cal_facepose(svp_keypoint_targets *kp_target)
{
    const float PI_VALUE = 3.1415926f;

    xmedia_svp_point eye_l   = kp_target->keypoint_arry[0];
    xmedia_svp_point eye_r   = kp_target->keypoint_arry[1];
    xmedia_svp_point nose    = kp_target->keypoint_arry[2];
    float dx_eye    = fmax((eye_r.x  - eye_l.x), 1.0f);
    float dy_eye    = fmax((eye_r.y  - eye_l.y), 1.0f);
    double angle    = atan(dy_eye / dx_eye);
    double alpha    = cos(angle);
    double beta     = sin(angle);

    float LM_nose_x = nose.x;
    float LM_nose_y = nose.y;

    float lmx_rot[FR_KEYPOINT_NUM] ={0.f};
    float lmy_rot[FR_KEYPOINT_NUM] ={0.f};

    for(int i=0; i<FR_KEYPOINT_NUM; i++){
        float LMx = kp_target->keypoint_arry[i].x;
        float LMy = kp_target->keypoint_arry[i].y;
        lmx_rot[i] = alpha * LMx + beta * LMy + (1 - alpha) * LM_nose_x / 2 - beta * LM_nose_y / 2;
        lmy_rot[i] = -beta * LMx + alpha * LMy + beta * LM_nose_x / 2 + (1 - alpha) * LM_nose_y / 2;
    }

    float dXtot = (lmx_rot[1] - lmx_rot[0] + lmx_rot[4] - lmx_rot[3])/2;
    float dYtot = (lmy_rot[3] - lmy_rot[0] + lmy_rot[4] - lmy_rot[1])/2;

    float dXnose = (lmx_rot[1] - lmx_rot[2] + lmx_rot[4] - lmx_rot[2])/2;
    float dYnose = (lmy_rot[3] - lmy_rot[2] + lmy_rot[4] - lmy_rot[2])/2;

    float Xfrontal = 0.f;
    float Yfrontal = 0.f;
    if(dXtot != 0){
        Xfrontal = -90+90 / 0.5 * dXnose / dXtot;
    }
    if(dYtot != 0){
        Yfrontal = -90+90 / 0.5 * dYnose / dYtot;
    }

    // Roll: -90 to 90 (0: no rotatdraw_colorion, positive: clock-wise rotation, negative: anti-clock-wise rotation)
    // Yaw: -90 to 90 (0: no rotation, positive: looking left, negative: looking right)
    // Pitch: -90 to 90 (0: no rotation, positive: looking upward, negative: looking downward)
    kp_target->roll     = angle * 180 / PI_VALUE;
    kp_target->yaw      = Xfrontal;
    kp_target->pitch    = Yfrontal;
}

xmedia_s32 keypoint_process(xmedia_svp_detect_result_info detect_result, keypoint_attr *attr,
    svp_keypoint_result_info *keypoint_result,ive_sobel_attr *sobel_attr, face_pose_attr pose_attr,
    FILE *debug_file, const xmedia_video_frame_info *input_frame)
{
    xmedia_s32 ret, i, j;
    xmedia_u32 c_x1, c_y1, c_x2, c_y2;
    xmedia_u32 w, h, x_center, y_center;
    xmedia_s32 i_x1, i_y1, i_x2, i_y2;
    svp_cv_image resize_output_img;
    svp_cv_image resize_output_img_2;
    svp_cv_image input_sobel;
    xmedia_u64 npu_phyaddr_k;
    xmedia_u64 npu_phyaddr_r;
    xmedia_u64 npu_phyaddr_i;
    xmedia_s32 ave_gradient;
    char debug_data[DEBUG_INFO_BUF_SIZE];
    svp_keypoint_targets keypoint_targets;
    xmedia_float one_keypoint_score;
    svp_ive_img input_ive_img;
    svp_ive_img output_ive_img;

    keypoint_result->after_filter_num = 0;
    resize_output_img.width = FACE_REIZE_OUTPUT_IMG_WIDE;
    resize_output_img.hight = FACE_RESIZE_OUTUT_IMG_HIGH;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "svp_keypoint_buf", &npu_phyaddr_k,
                                (xmedia_void **)&(resize_output_img.img_buffer[0]),
                                FACE_REIZE_OUTPUT_IMG_WIDE * FACE_RESIZE_OUTUT_IMG_HIGH * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_keypoint_outbuf  mmz alloc fail !\n");
        return XMEDIA_FAILURE;
    }
    resize_output_img.img_buffer[1] = resize_output_img.img_buffer[0] +
                                        resize_output_img.width * resize_output_img.hight;

    resize_output_img_2.width = FR_ADAPT_SOBEL_RESIZE;
    resize_output_img_2.hight = FR_ADAPT_SOBEL_RESIZE;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL,"resize_sobel",&npu_phyaddr_r,
                                (xmedia_void **)&(resize_output_img_2.img_buffer[0]),
                                FR_ADAPT_SOBEL_RESIZE * FR_ADAPT_SOBEL_RESIZE * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "resize_output_img_2   mmz alloc fail !\n");
        return XMEDIA_FAILURE;
    }
    resize_output_img_2.img_buffer[1] = resize_output_img_2.img_buffer[0] +
                                        resize_output_img_2.width * resize_output_img_2.hight;

    input_sobel.width = FR_ADAPT_SOBEL_INPUT;
    input_sobel.hight = FR_ADAPT_SOBEL_INPUT;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL,"svp_sobel",&npu_phyaddr_i,
                                (xmedia_void **)&(input_sobel.img_buffer[0]),
                                FR_ADAPT_SOBEL_INPUT * FR_ADAPT_SOBEL_INPUT * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input_sobel  mmz alloc fail !\n");
        return XMEDIA_FAILURE;
    }
    input_sobel.img_buffer[1] = input_sobel.img_buffer[0] +
                                        input_sobel.width * input_sobel.hight;

    for (i = 0; i < detect_result.target_num; i++) {
        // 追踪限制条件
        c_x1 = (xmedia_u32)roundf(detect_result.targets[i].rect.x1 / 2) * 2;
        c_y1 = (xmedia_u32)roundf(detect_result.targets[i].rect.y1 / 2) * 2;
        c_x2 = (xmedia_u32)roundf(detect_result.targets[i].rect.x2 / 2) * 2;
        c_y2 = (xmedia_u32)roundf(detect_result.targets[i].rect.y2 / 2) * 2;
        w = SVP_ALIGN_UP(abs(c_x2 - c_x1), SVP_ALIGN_BYTE);
        h = SVP_ALIGN_UP(abs(c_y2 - c_y1), SVP_ALIGN_BYTE);

        x_center = c_x1 + w / 2;
        y_center = c_y1 + h / 2;
        w > h ? (h = w) : (w = h);

        i_x1 = x_center - w / 2;
        i_x2 = x_center + w / 2;
        i_y1 = y_center - h / 2;
        i_y2 = y_center + h / 2;
#if 0
        // 人脸框边界限制
        if (i_x1 < 0 || i_x2 > INPUT_DEFAULT_WIDE || i_y1 < 0 || i_y2 > INPUT_DEFAULT_HIGH) {
            continue;
        }
#endif
        if(i_x1 < 0){
            i_x1 = 0;
        }
        if(i_x2 > INPUT_DEFAULT_WIDE){
             i_x2 = INPUT_DEFAULT_WIDE;
        }
        if(i_y1 < 0){
            i_y1 = 0;
        }
        if(i_y2 > INPUT_DEFAULT_HIGH){
           i_y2 = INPUT_DEFAULT_HIGH;
        }

        input_ive_img.img_addr = input_frame->frame.addr.y_phy_addr;
        input_ive_img.width = input_frame->frame.width;
        input_ive_img.hight = input_frame->frame.height;

        output_ive_img.img_addr = xmedia_mmz_alloc(XMEDIA_NULL, "output_crop", w * h * 3 / 2);
        if (output_ive_img.img_addr == 0) {
            SVP_TRACE(MODULE_DBG_ERR, "output crop  mmz alloc failed !\n");
            goto RELEASE_RESIZE_MMZ;
        }
        output_ive_img.width = w;
        output_ive_img.hight = h;

        ret = ive_crop(input_ive_img, output_ive_img, i_x1, i_y1);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "ive_crop failed !\n");
            goto RELEASE_RESIZE_MMZ;
        }

        xmedia_video_frame_info input_resize_frame = {0};
        xmedia_video_frame_info output_resize_frame1 = {0};
        xmedia_video_frame_info output_resize_frame2 = {0};

        input_resize_frame.frame.width = output_ive_img.width;
        input_resize_frame.frame.height = output_ive_img.hight;
        input_resize_frame.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        input_resize_frame.frame.stride.y_stride = output_ive_img.width;
        input_resize_frame.frame.stride.c_stride = output_ive_img.width;
        input_resize_frame.frame.addr.y_phy_addr = output_ive_img.img_addr;
        input_resize_frame.frame.addr.c_phy_addr =
            output_ive_img.img_addr + output_ive_img.width * output_ive_img.hight;

        output_resize_frame1.frame.width = FACE_REIZE_OUTPUT_IMG_WIDE;
        output_resize_frame1.frame.height = FACE_RESIZE_OUTUT_IMG_HIGH;
        output_resize_frame1.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        output_resize_frame1.frame.stride.y_stride = FACE_REIZE_OUTPUT_IMG_WIDE;
        output_resize_frame1.frame.stride.c_stride = FACE_REIZE_OUTPUT_IMG_WIDE;
        output_resize_frame1.frame.addr.y_phy_addr = npu_phyaddr_k;
        output_resize_frame1.frame.addr.c_phy_addr =
            npu_phyaddr_k + FACE_REIZE_OUTPUT_IMG_WIDE * FACE_RESIZE_OUTUT_IMG_HIGH;
        // 送关键点模型
        ret = svp_vgs_resize(&input_resize_frame, &output_resize_frame1);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_vgs_resize failed! \n");
            goto FREE_CROP_MEM;
        }

        output_resize_frame2.frame.width = FR_ADAPT_SOBEL_RESIZE;
        output_resize_frame2.frame.height = FR_ADAPT_SOBEL_RESIZE;
        output_resize_frame2.frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        output_resize_frame2.frame.stride.y_stride = FR_ADAPT_SOBEL_RESIZE;
        output_resize_frame2.frame.stride.c_stride = FR_ADAPT_SOBEL_RESIZE;
        output_resize_frame2.frame.addr.y_phy_addr = npu_phyaddr_r;
        output_resize_frame2.frame.addr.c_phy_addr =
            npu_phyaddr_r + FR_ADAPT_SOBEL_RESIZE * FR_ADAPT_SOBEL_RESIZE;
        // 送sobel
        ret = svp_vgs_resize(&input_resize_frame, &output_resize_frame2);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_vgs_resize failed! \n");
            goto FREE_CROP_MEM;
        }

        // 释放抠图的内存
        if (output_ive_img.img_addr != 0) {
            xmedia_mmz_free(output_ive_img.img_addr);
        }

        svp_ive_img resize_ive_img;
        svp_ive_img sobel_ive_img;
        resize_ive_img.img_addr = output_resize_frame2.frame.addr.y_phy_addr;
        resize_ive_img.width = output_resize_frame2.frame.width;
        resize_ive_img.hight = output_resize_frame2.frame.height;

        sobel_ive_img.img_addr = npu_phyaddr_i;
        sobel_ive_img.width = FR_ADAPT_SOBEL_INPUT;
        sobel_ive_img.hight = FR_ADAPT_SOBEL_INPUT;
        // 人脸框去除背景、头发等影响因素，64x64四边分别缩小8，输出为48x48
        ret = ive_crop(resize_ive_img, sobel_ive_img, 8, 8);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "ive_crop failed !\n");
            goto FREE_CROP_MEM;
        }

        // 计算梯度
        ret = ive_sobel_proc(sobel_attr, input_sobel, npu_phyaddr_i, &ave_gradient);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "ive_sobel_proc failed! \n");
            goto RELEASE_RESIZE_MMZ;
        }

        if (ave_gradient >= sobel_attr->sobel_thres) {
            if (debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {

                timer = time(NULL);
                tm_info = localtime(&timer);
                memset(debug_data, 0, sizeof(debug_data));
                strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
                puts(debug_data);
                fwrite(debug_data, 1, strlen(debug_data), debug_file);

                memset(debug_data, 0, sizeof(debug_data));
                sprintf(debug_data, "sobel: value:[%d] , thre: [%d] \n",ave_gradient , sobel_attr->sobel_thres);
                fwrite(debug_data, 1, strlen(debug_data), debug_file);
            }
        }
        if (ave_gradient < sobel_attr->sobel_thres) {
            if (debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {

                timer = time(NULL);
                tm_info = localtime(&timer);
                memset(debug_data, 0, sizeof(debug_data));
                strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
                puts(debug_data);
                fwrite(debug_data, 1, strlen(debug_data), debug_file);

                memset(debug_data, 0, sizeof(debug_data));
                sprintf(debug_data, "sobel: this face is too blurry, next, [%d] < [%d] \n",ave_gradient , sobel_attr->sobel_thres);
                fwrite(debug_data, 1, strlen(debug_data), debug_file);
            }
            continue;
        }

        ret = npu_run_model(&attr->npu_model, npu_phyaddr_k);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "keypoint run model failed! \n");
            goto RELEASE_RESIZE_MMZ;
        }
        memset(&keypoint_targets, 0x00, sizeof(svp_keypoint_targets));
        ret = get_keypoint_result(&keypoint_targets, &attr->npu_model, &one_keypoint_score);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "get keypoint result failed! \n");
            goto RELEASE_RESIZE_MMZ;
        }

        // fwrite debug file
        if (debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
            timer = time(NULL);
            tm_info = localtime(&timer);
            strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
            puts(debug_data);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);

            for (j = 0;j < 5; j++) {
                memset(debug_data, 0, sizeof(debug_data));
                sprintf(debug_data, "show %d points 48x48 (%.2f, %.2f) \n",
                    j, keypoint_targets.keypoint_arry[j].x * 48, keypoint_targets.keypoint_arry[j].y * 48);
                fwrite(debug_data, 1, strlen(debug_data), debug_file);
            }
            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "keypoint_score:%.2f, keypoint_thres:%.2f\n", one_keypoint_score, attr->keypoint_thres);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
        }
        if (one_keypoint_score < attr->keypoint_thres) {
            continue;
        }

        // 转换为原图坐标点
        for(j = 0; j < 5; j++) {
            keypoint_result->keypoint_targets[keypoint_result->after_filter_num].keypoint_arry[j].x =
                                            keypoint_targets.keypoint_arry[j].x * w + i_x1;
            keypoint_result->keypoint_targets[keypoint_result->after_filter_num].keypoint_arry[j].y =
                                            keypoint_targets.keypoint_arry[j].y * h + i_y1;
        }
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].rect.x1 = i_x1;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].rect.x2 = i_x2;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].rect.y1 = i_y1;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].rect.y2 = i_y2;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].tracker_id = detect_result.targets[i].tracker_id;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].tracker_age = detect_result.targets[i].tracker_age;

        // 推测人脸姿态
        (xmedia_void)fr_cal_facepose(&keypoint_result->keypoint_targets[keypoint_result->after_filter_num]);

        // fwrite debug file
        if (debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
            memset(debug_data, 0, sizeof(debug_data));

            timer = time(NULL);
            tm_info = localtime(&timer);
            memset(debug_data, 0, sizeof(debug_data));
            strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
            puts(debug_data);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);

            sprintf(debug_data, "roll:%.2f,yaw:%.2f,pitch:%.2f\n",
                            keypoint_result->keypoint_targets[keypoint_result->after_filter_num].roll, 
                            keypoint_result->keypoint_targets[keypoint_result->after_filter_num].yaw,
                            keypoint_result->keypoint_targets[keypoint_result->after_filter_num].pitch);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);

            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "thres:clockwise:%.2f,anticlockwise:%.2f,left:%.2f,right:%.2f,upward:%.2f,down:%.2f\n",
                                        pose_attr.clockwise_thres, pose_attr.anticlockwise_thres, pose_attr.left_thres,
                                        pose_attr.right_thres, pose_attr.upward_thres, pose_attr.downward_thres);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
/*
            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "ave_gradient:%d,sobel_thres:%d\n", ave_gradient, sobel_attr->sobel_thres);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
*/

            FILE *fp_debug_1 = fopen("debug_face_resize_48p.bin","wb");
            fwrite((void*)resize_output_img.img_buffer[0], resize_output_img.width*resize_output_img.hight *3 / 2,
                   1, fp_debug_1);
            fclose(fp_debug_1);
        }

        if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].roll >= 0) {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].roll > pose_attr.clockwise_thres) {
                continue;
            }
        } else {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].roll < -(pose_attr.anticlockwise_thres)) {
                continue;
            }
        }
        if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].yaw >= 0) {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].yaw > pose_attr.left_thres) {
                continue;
            }
        } else {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].yaw < -(pose_attr.right_thres)) {
                continue;
            }
        }
        if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].pitch >= 0) {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].pitch > pose_attr.upward_thres) {
                continue;
            }
        } else {
            if (keypoint_result->keypoint_targets[keypoint_result->after_filter_num].pitch < -(pose_attr.downward_thres)) {
                continue;
            }
        }

#ifdef FR_DEBUG_SAVE_FILE
        SVP_TRACE(MODULE_DBG_NOTICE, "%d face show 5 key_points in 640x360p face \n", i);
        for (j = 0;j < 5; j++) {
            SVP_TRACE(MODULE_DBG_NOTICE, "show %d points (%.2f, %.2f) \n",
                j, keypoint_result->keypoint_targets[keypoint_result->after_filter_num].keypoint_arry[j].x,
                   keypoint_result->keypoint_targets[keypoint_result->after_filter_num].keypoint_arry[j].y);
        }
#endif
        keypoint_result->after_filter_num++;  // 没有被过滤的目标计数
    }

    if (resize_output_img.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_k, resize_output_img.img_buffer[0]);
    }

    if (resize_output_img_2.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_r,resize_output_img_2.img_buffer[0]);
    }

    if (input_sobel.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_i,input_sobel.img_buffer[0]);
    }

    return XMEDIA_SUCCESS;

FREE_CROP_MEM:
    if (output_ive_img.img_addr != 0) {
        xmedia_mmz_free(output_ive_img.img_addr);
    }
RELEASE_RESIZE_MMZ:
    if (resize_output_img.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_k, resize_output_img.img_buffer[0]);
    }

    if (resize_output_img_2.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_r,resize_output_img_2.img_buffer[0]);
    }

    if (input_sobel.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_i,input_sobel.img_buffer[0]);
    }

    return XMEDIA_FAILURE;
}

xmedia_s32 frecognition_process(recognition_attr *attr, xmedia_u64 img_src_phy,
                                xmedia_svp_fr_result_info *result, xmedia_u32 idx)
{
    xmedia_s32 ret, i;
    xmedia_u8 *addr;
    xmedia_float tmp = 0.0f;

    ret = npu_run_model(&attr->npu_model, img_src_phy);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
        return XMEDIA_FAILURE;
    }
    addr = (xmedia_u8 *)attr->npu_model.output.tensor[0].addr;
#ifdef FR_MODEL_USING_OPENSOURCE
    for (i = 0; i < FACE_RECOGN_RESULT_VECTOR_OS; i++) {
#else
    for (i = 0; i < FACE_RECOGN_RESULT_VECTOR_BZ; i++) {
#endif
        result->fr_result[idx].vector[i] = dequantize(addr[i], attr->npu_model.output.tensor[0].quant.scale,
                                            attr->npu_model.output.tensor[0].quant.zp);
        tmp += (result->fr_result[idx].vector[i] * result->fr_result[idx].vector[i]);
    }

    tmp = (xmedia_float)sqrt((xmedia_float)tmp);
#ifdef FR_MODEL_USING_OPENSOURCE
    for (i = 0; i < FACE_RECOGN_RESULT_VECTOR_OS; i++) {
#else
    for (i = 0; i < FACE_RECOGN_RESULT_VECTOR_BZ; i++) {
#endif
        result->fr_result[idx].vector[i] /= tmp;
    }
    return XMEDIA_SUCCESS;
}


xmedia_s32 face_age_process(recognition_attr *attr, xmedia_u64 img_src_phy,
                                xmedia_svp_fr_result_info *result, xmedia_u32 idx)
{
    xmedia_s32 ret;
    xmedia_u8 *addr;
    // xmedia_float tmp = 0.0f;

    ret = npu_run_model(&attr->npu_model, img_src_phy);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
        return XMEDIA_FAILURE;
    }

    //四分类  反量化 + softmax
    {
        xmedia_float arr[4] = {0};
        xmedia_float result_arr[4] = {0};
        addr = (xmedia_u8 *)attr->npu_model.output.tensor[0].addr;
        arr[0] = dequantize(addr[0], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        arr[1] = dequantize(addr[1], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        arr[2] = dequantize(addr[2], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        arr[3] = dequantize(addr[3], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        xmedia_float max_v = 0;
        xmedia_u8 max_id = 0;
        for(xmedia_u8 i = 0;i < 4;i++)
        {
            result->face_age_result[idx].age_score[i] = result_arr[i]; //分数
            if(result_arr[i] > max_v)
            {
                 max_v = result_arr[i];
                 max_id = i;
            }
        }

        result->face_age_result[idx].age_calss = (xmedia_svp_class_age_type)max_id; //类别

        //判断是否是幼儿
        if(3 == max_id) result->face_age_result[idx].is_bool_child = XMEDIA_TRUE;
        else result->face_age_result[idx].is_bool_child = XMEDIA_FALSE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 face_twoclass_process(recognition_attr *attr, xmedia_u64 img_src_phy,
                                xmedia_svp_fr_result_info *result, xmedia_u32 idx)
{
    xmedia_s32 ret;
    xmedia_u8 *addr;
    // xmedia_float tmp = 0.0f;

    ret = npu_run_model(&attr->npu_model, img_src_phy);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
        return XMEDIA_FAILURE;
    }

    //二分类  反量化 + softmax
        xmedia_float arr[2] = {0};
        xmedia_float result_arr[2] = {0};
        addr = (xmedia_u8 *)attr->npu_model.output.tensor[0].addr;
        arr[0] = dequantize(addr[0], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        arr[1] = dequantize(addr[1], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        xmedia_float max_v = 0;
        xmedia_u8 max_id = 0;
        for(xmedia_u8 i = 0;i < 2;i++)
        {
            result->face_twoclass_result[idx].score[i] = result_arr[i];              //分数
            if(result_arr[i] > max_v)
            {
                 max_v = result_arr[i];
                 max_id = i;
            }
        }

        result->face_twoclass_result[idx].calss = (xmedia_svp_class_mask_type)max_id;   //类别

    return XMEDIA_SUCCESS;
}

static xmedia_s32 ai_cal_face_luma_by_vgs(detect_param *param, const xmedia_svp_input_image *input_image,
    xmedia_video_rect *rect, xmedia_u32 rect_num, xmedia_u64 *luma_single)
{
    xmedia_s32 ret;
    xmedia_s32 handle = -1;
    xmedia_vgs_frame_info vgs_task;
    xmedia_video_rect *rect_cfg;
    xmedia_u64 *luma_single_cfg;

    rect_cfg = rect;
    luma_single_cfg = luma_single;

    memcpy(&(vgs_task.img_in),input_image->frame, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_create_job(&handle);
    if (ret != XMEDIA_SUCCESS) {
        xmedia_vgs_cancel_job(handle);
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_vgs_create_job fail, Error(%#x)\n", ret);
        return ret;
    }
    ret = xmedia_vgs_add_task_luma(handle,  &vgs_task, rect_cfg, rect_num, luma_single_cfg);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_vgs_add_task_luma fail, Error(%#x)\n", ret);
    }

    ret = xmedia_vgs_submit_job(handle);
    if (ret != XMEDIA_SUCCESS) {
        xmedia_vgs_cancel_job(handle);
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_vgs_submit_job fail, Error(%#x)\n", ret);
        return ret;
    }
    ret = xmedia_vgs_wait_job(handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vgs wait job fail, Error(%#x)\n", ret);
        return ret;
    }
    return XMEDIA_SUCCESS;
}
static xmedia_void svp_get_face_rect(xmedia_svp_detect_result_info *result, xmedia_video_rect *rect, xmedia_u32 *rect_num)
{
    xmedia_u32 j = 0;
    xmedia_u32 x1;
    xmedia_u32 y1;
    xmedia_u32 x2;
    xmedia_u32 y2;
    xmedia_u32 face_num = 0;
    xmedia_video_rect *rect_cfg;

    rect_cfg = rect;
    for (j = 0; j < result->target_num; j++) {
        if (face_num >= FR_MAX_CAL_LUMA_TECT_NUM) {
            break;
        }
        // 取整
        x1 = (xmedia_u32)roundf(result->targets[j].rect.x1 / 2) * 2;
        y1 = (xmedia_u32)roundf(result->targets[j].rect.y1 / 2) * 2;
        x2 = (xmedia_u32)roundf(result->targets[j].rect.x2 / 2) * 2;
        y2 = (xmedia_u32)roundf(result->targets[j].rect.y2 / 2) * 2;
        rect_cfg->x = x1;
        rect_cfg->y = y1;
        rect_cfg->width = (abs(x1 - x2));
        rect_cfg->height = (abs(y1 - y2));
        rect_cfg++;
        face_num++;
    }

    *rect_num = face_num;
}
xmedia_s32 ai_cal_face_luma(detect_param *param,const xmedia_svp_input_image *input_image, xmedia_svp_detect_result_info *result, FILE *debug_file, xmedia_u64 luma_thres)
{
    xmedia_u32 i = 0;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_video_rect *rect;
    xmedia_u32 rect_num = 0;
    xmedia_u64 *rect_luma;
    xmedia_svp_detect_result_info tmp_result = {0};
    char debug_data[DEBUG_INFO_BUF_SIZE];

    rect = (xmedia_video_rect *)malloc(FR_MAX_CAL_LUMA_TECT_NUM * sizeof(xmedia_video_rect));
    if (rect == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "cal face luma alloc failed \n");
        return XMEDIA_FAILURE;
    }
    rect_luma = (xmedia_u64 *)malloc(FR_MAX_CAL_LUMA_TECT_NUM * sizeof(xmedia_u64));
    if (rect_luma == XMEDIA_NULL) {
        free(rect);
        SVP_TRACE(MODULE_DBG_NOTICE, "rect luma alloc failed \n");
        return XMEDIA_FAILURE;
    }

    svp_get_face_rect(result, rect, &rect_num);
    if  (rect_num == 0) {
        free(rect_luma);
        free(rect);
        return ret;
    }
    ret = ai_cal_face_luma_by_vgs(param, input_image, rect, rect_num, rect_luma);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "vgs cal luma fail, Error(%#x)\n", ret);
    }
    // 筛选出高亮度的框
    for (i = 0; i < rect_num; i++) {
        if (debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {

            timer = time(NULL);
            tm_info = localtime(&timer);
            memset(debug_data, 0, sizeof(debug_data));
            strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
            puts(debug_data);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);

            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "fun:cal_face_luma: %d, rect_luma:%lld,  face avg luma:%lld, (should > )thres:%lld \n",
                   i, rect_luma[i], rect_luma[i]/(rect[i].width * rect[i].height), luma_thres);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
        }
        if ((rect_luma[i]/(rect[i].width * rect[i].height)) >= luma_thres) {// pick
            memcpy(&tmp_result.targets[tmp_result.target_num], &result->targets[i], sizeof(xmedia_svp_detect_result));
            tmp_result.target_num++;
        }
    }

    memset(result, 0x00, sizeof(xmedia_svp_detect_result_info));
    if (tmp_result.target_num) {
        memcpy(result, &tmp_result, sizeof(xmedia_svp_detect_result_info));
        result->target_num = tmp_result.target_num;
    }

    free(rect_luma);
    free(rect);

    return ret;
}
xmedia_s32 svp_fr_process(xmedia_svp_fr_module *mod, const xmedia_svp_input_image *input_img_small,
                         const xmedia_svp_input_image *input_img_big, xmedia_svp_fr_result_info *result)
{
    xmedia_s32 ret, i, j;
    xmedia_svp_detect_result_info detect_result;
    xmedia_svp_detect_result_info detect_result_temp;
    svp_keypoint_result_info keypoint_result = {0};
    xmedia_void *input_data_big;
    xmedia_float w_ratio, h_ratio;
    xmedia_u64 align_phyaddr;
    xmedia_u64 *align_viraddr;
    if (mod->debug_enable == XMEDIA_TRUE) {
        g_debug_file_init_flag = XMEDIA_TRUE;
        mod->debug_file = fopen("debug_info.log", "a+");
        if (mod->debug_file == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fopen filed !\n");
            g_debug_file_init_flag = XMEDIA_FALSE;
        }
    }
    if ((mod == XMEDIA_NULL) || (input_img_small == XMEDIA_NULL) || (input_img_big == XMEDIA_NULL) ||
        (result == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_fr_process param is NULL!\n");
        if (g_debug_file_init_flag == XMEDIA_TRUE) {
            fclose(mod->debug_file);
            g_debug_file_init_flag = XMEDIA_FALSE;
        }
        return XMEDIA_FAILURE;
    }

    if ((input_img_small->frame->frame.stride.y_stride == 0) || (input_img_big->frame->frame.stride.y_stride == 0)) {
        SVP_TRACE(MODULE_DBG_NOTICE, "Frame stride err\n");
        return XMEDIA_FAILURE;
    }

    input_data_big = (xmedia_void*)xmedia_mmz_map(input_img_big->frame->frame.addr.y_phy_addr,
                                                  (input_img_big->frame->frame.stride.y_stride) *
                                                  (input_img_big->frame->frame.height) * 3/2,
                                                  XMEDIA_FALSE);
    if (input_data_big == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "process input data mmap failed\n");
        return XMEDIA_FAILURE;
    }

#ifdef FR_DEBUG_SAVE_FILE
    FILE *fp_001 = fopen("big_1080p.bin", "wb");
    fwrite(input_data_big, (input_img_big->frame->frame.stride.y_stride) *(input_img_big->frame->frame.height)*3/2, 1, fp_001);
    fclose(fp_001);
#endif
    w_ratio = input_img_big->frame->frame.width / input_img_small->frame->frame.width;
    h_ratio = input_img_big->frame->frame.height / input_img_small->frame->frame.height;
    // 人脸检测
    ret = detect_process(mod->fr_detect_attr, input_img_small, &detect_result, fd_anchors);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "detect_process failed !\n");
    }

    // 追踪
    if (mod->fr_detect_attr->tracklet.enable) {
        ret = svp_bytetracker(&detect_result, &(mod->fr_detect_attr->tracklet),
                         mod->fr_detect_attr, &g_fr_tracker_idx, g_fr_id_flag);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "bytetracker failed !\n");
        }
    }
    if (detect_result.target_num != 0) {
        memset(&detect_result_temp, 0, sizeof(xmedia_svp_detect_result_info));
        for (i = 0, j = 0; i < detect_result.target_num; i++) {
            if ((detect_result.targets[i].rect.x2 - detect_result.targets[i].rect.x1) < VGS_LIMIT_MIN_INIMG_W ||
               (detect_result.targets[i].rect.y2 - detect_result.targets[i].rect.y1) < VGS_LIMIT_MIN_INIMG_H || ((detect_result.targets[i].rect.x2 - detect_result.targets[i].rect.x1) *(detect_result.targets[i].rect.y2 - detect_result.targets[i].rect.y1)) > FR_MAX_FACE) {
               if (mod->debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
                        char debug_data[DEBUG_INFO_BUF_SIZE];
                        timer = time(NULL);
                        tm_info = localtime(&timer);
                        strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
                        puts(debug_data);
                        fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

                        memset(debug_data, 0, sizeof(debug_data));
                        sprintf(debug_data, "x1:%.2f,y1:%.2f,x2:%.2f,y2:%.2f, this face rect is invaild !!!\n",
                                        detect_result.targets[i].rect.x1,
                                        detect_result.targets[i].rect.y1,
                                        detect_result.targets[i].rect.x2,
                                        detect_result.targets[i].rect.y2);
                        fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

                    }
                SVP_TRACE(MODULE_DBG_NOTICE, "x1:%.2f,y1:%.2f,x2:%.2f,y2:%.2f, this face rect is invaild !!!\n",
                                            detect_result.targets[i].rect.x1,
                                            detect_result.targets[i].rect.y1,
                                            detect_result.targets[i].rect.x2,
                                            detect_result.targets[i].rect.y2);

                continue;
            }
            detect_result_temp.targets[j++] = detect_result.targets[i];
        }
        detect_result_temp.target_num = j;
        memcpy(&detect_result, &detect_result_temp, sizeof(xmedia_svp_detect_result_info));
    }

    if (detect_result.target_num == 0) {
        result->face_num = 0;
        goto RELEASE_FRAME_MMZ;
    }

    // 人脸亮度过滤
    ret = ai_cal_face_luma(mod->fr_detect_attr, input_img_small, &detect_result, mod->debug_file, mod->luma_thres);
    if (ret != XMEDIA_SUCCESS) {
        result->face_num = 0;
        SVP_TRACE(MODULE_DBG_NOTICE, "cal face luma failed !\n");
        goto RELEASE_FRAME_MMZ;
    }

    // 关键点
    ret = keypoint_process(detect_result, mod->fr_keypoint_attr, &keypoint_result ,mod->sobel_attr, mod->pose_attr,
        mod->debug_file, input_img_small->frame);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "keypoint process failed !\n");
        goto RELEASE_FRAME_MMZ;
    }

    if (keypoint_result.after_filter_num == 0) {
        result->face_num = 0;
        xmedia_char debug_data[DEBUG_INFO_BUF_SIZE];
        if (mod->debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "pose or sobel filter, next \n");
            fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);
        }
        goto RELEASE_FRAME_MMZ;
    }

    svp_warpaffine_info warpaffine_info = {0};
    for (i = 0; i < keypoint_result.after_filter_num; i++) {
        for (j = 0; j < 5; j++) {
            warpaffine_info.warpaffine_pairpack[i].keypoints[2 * j] = keypoint_result.keypoint_targets[i].keypoint_arry[j].x * w_ratio;
            warpaffine_info.warpaffine_pairpack[i].keypoints[((2 * j) + 1)] = keypoint_result.keypoint_targets[i].keypoint_arry[j].y * h_ratio;

            warpaffine_info.warpaffine_pairpack[i].targetpoints[2 * j] = persets_point.point_arry[j].x;
            warpaffine_info.warpaffine_pairpack[i].targetpoints[((2 * j) + 1)] = persets_point.point_arry[j].y;

#ifdef FR_DEBUG_SAVE_FILE
             SVP_TRACE(MODULE_DBG_NOTICE, "1080p %d big face %d key_point (%f, %f)\n", i, j,
                             warpaffine_info.warpaffine_pairpack[i].keypoints[2 * j], warpaffine_info.warpaffine_pairpack[i].keypoints[((2 * j) + 1)]);
#endif
        }
    }

    ret = svp_mmz_alloc_and_map(XMEDIA_NULL,"NPU_FR_ALIGN",&align_phyaddr, (xmedia_void **)&align_viraddr,
                                keypoint_result.after_filter_num * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "NPU_FR_ALIGN mmz alloc fail !\n");
        goto RELEASE_FRAME_MMZ;
    }
    for(i = 0; i < keypoint_result.after_filter_num; i++) {
        warpaffine_info.warpaffine_pairpack[i].warpaffine_output = (xmedia_char *)(align_viraddr) +
                                                                   (i * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
    }

    C_ALG_IMAGE_INFO src_img = {0};
    C_ALG_IMAGE_INFO dst_img = {0};

    src_img.image_buffer = (unsigned char *)input_data_big;
    src_img.image_width = input_img_big->frame->frame.width;
    src_img.image_height = input_img_big->frame->frame.height;
    src_img.image_stride = input_img_big->frame->frame.width;

    dst_img.image_width = FACE_ALIGN_OUTPUT_IMG_WIDE;
    dst_img.image_height = FACE_ALIGN_OUTPUT_IMG_HIGH;
    dst_img.image_stride = FACE_ALIGN_OUTPUT_IMG_WIDE;

    for (i = 0; i < keypoint_result.after_filter_num; i++) {
        dst_img.image_buffer = (unsigned char *)warpaffine_info.warpaffine_pairpack[i].warpaffine_output;
        C_ALG_RESULT alg_result = alg_api_face_feature_warpaffine(&src_img, &dst_img,
                             (float*)&warpaffine_info.warpaffine_pairpack[i].targetpoints, (float*)&warpaffine_info.warpaffine_pairpack[i].keypoints);
        if (alg_result != 0) {
            SVP_TRACE(MODULE_DBG_NOTICE, "alg_api_face_feature_warpaffine failed, error:%d !\n", alg_result);
            goto RELEASE_ALIGIN_MMZ;
        }

#ifdef FR_DEBUG_SAVE_FILE
        if (mod->debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
            xmedia_char debug_data[256];
            timer = time(NULL);
            tm_info = localtime(&timer);
            memset(debug_data, 0, sizeof(debug_data));
            strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
            puts(debug_data);
            fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

            xmedia_char debug_data_time_str[DEBUG_INFO_BUF_SIZE];
            memset(debug_data_time_str, 0, DEBUG_INFO_BUF_SIZE *sizeof(xmedia_char));
            strftime(debug_data_time_str, 26, "%Y_%m_%d_%H_%M_%S", tm_info);

            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "%s_112p_img_%d_%d.bin",debug_data_time_str, wrap_img_idx, i);
            fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

            FILE *fp_debug_2 = fopen(debug_data,"wb");
            // FILE *fp_debug_2 = fopen("debug_warpaffine_112p_img.bin","wb");
            fwrite((void*)dst_img.image_buffer,
                FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2, 1, fp_debug_2);
            fclose(fp_debug_2);

            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "\n");
            fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);
        }
#endif
    }

    xmedia_u32 idx = 0;
    if(mod->face_attribute_type == FACE_RECOGNITION){
        for (i = 0; i < keypoint_result.after_filter_num; i++) {
            // 人脸识别
            xmedia_u64 img_src_phy = align_phyaddr +  (i * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
            ret = frecognition_process(mod->fr_recognition_attr, img_src_phy, result, idx);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "frecognition_process fail! \n");
            } else {

#ifdef FR_DEBUG_SAVE_FILE
                if (mod->debug_file != XMEDIA_NULL && g_debug_file_init_flag == XMEDIA_TRUE) {
                    xmedia_char debug_data[256];
                    timer = time(NULL);
                    tm_info = localtime(&timer);
                    memset(debug_data, 0, sizeof(debug_data));
                    strftime(debug_data, 26, "%Y-%m-%d %H:%M:%S\n", tm_info);
                    puts(debug_data);
                    fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

                    xmedia_char debug_data_time_str[DEBUG_INFO_BUF_SIZE];
                    memset(debug_data_time_str, 0, DEBUG_INFO_BUF_SIZE * sizeof(xmedia_char));
                    strftime(debug_data_time_str, 26, "%Y_%m_%d_%H_%M_%S", tm_info);

                    memset(debug_data, 0, sizeof(debug_data));
                    sprintf(debug_data, "%s_result_vector_%d_%d.bin",debug_data_time_str,wrap_img_idx++,i);
                    fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);

                    FILE *fp_debug_2 = fopen(debug_data,"wb");
                    // FILE *fp_debug_2 = fopen("debug_warpaffine_112p_img.bin","wb");
                    fwrite((void*)(result->fr_result[idx].vector),sizeof(xmedia_float),
                        FACE_RECOGN_RESULT_VECTOR_BZ, fp_debug_2);
                    fclose(fp_debug_2);

                    memset(debug_data, 0, sizeof(debug_data));
                    sprintf(debug_data, "\n");
                    fwrite(debug_data, 1, strlen(debug_data), mod->debug_file);
                }
#endif

                result->fr_result[idx].rect.x1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x1;
                result->fr_result[idx].rect.y1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y1;
                result->fr_result[idx].rect.x2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x2;
                result->fr_result[idx].rect.y2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y2;
                result->fr_result[idx].fr_tracker_id = keypoint_result.keypoint_targets[i].tracker_id;
                for(j = 0; j < 5; j++){
                    result->fr_result[idx].keypoint_arry[j].x = (xmedia_float)keypoint_result.keypoint_targets[i].keypoint_arry[j].x;
                    result->fr_result[idx].keypoint_arry[j].y = (xmedia_float)keypoint_result.keypoint_targets[i].keypoint_arry[j].y;
                }
                idx++;
            }
        }
    }else if(mod->face_attribute_type == FACE_AGE_CLASSIFICATION){
        for (i = 0; i < keypoint_result.after_filter_num; i++) {
            // 人脸年龄分类
            xmedia_u64 img_src_phy = align_phyaddr +  (i * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
            ret = face_age_process(mod->fr_recognition_attr, img_src_phy, result, idx);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "face_age_process fail! \n");
            } else {
                result->face_age_result[idx].face_rect.x1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x1;
                result->face_age_result[idx].face_rect.y1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y1;
                result->face_age_result[idx].face_rect.x2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x2;
                result->face_age_result[idx].face_rect.y2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y2;
                result->face_age_result[idx].face_tracker_id = keypoint_result.keypoint_targets[i].tracker_id;
                idx++;
            }
        }
    }else{
        for (i = 0; i < keypoint_result.after_filter_num; i++) {
            xmedia_u64 img_src_phy = align_phyaddr +  (i * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
            ret = face_twoclass_process(mod->fr_recognition_attr, img_src_phy, result, idx);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "face_twoclass_process fail! \n");
            } else {
                result->face_twoclass_result[idx].face_rect.x1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x1;
                result->face_twoclass_result[idx].face_rect.y1 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y1;
                result->face_twoclass_result[idx].face_rect.x2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.x2;
                result->face_twoclass_result[idx].face_rect.y2 = (xmedia_float)keypoint_result.keypoint_targets[i].rect.y2;
                result->face_twoclass_result[idx].face_tracker_id = keypoint_result.keypoint_targets[i].tracker_id;
                idx++;
            }
        }

    }
    result->face_num = idx;
    // 释放人脸识别主流程分配的内存

    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }

    if (input_data_big != XMEDIA_NULL) {
        ret  = xmedia_mmz_unmap(input_data_big);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_img_big mmz unmap fail\n");
        }
    }
    if (g_debug_file_init_flag == XMEDIA_TRUE) {
        fclose(mod->debug_file);
        g_debug_file_init_flag = XMEDIA_FALSE;
    }

    return XMEDIA_SUCCESS;

RELEASE_ALIGIN_MMZ:
    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }
    if (g_debug_file_init_flag == XMEDIA_TRUE) {
        fclose(mod->debug_file);
        g_debug_file_init_flag = XMEDIA_FALSE;
    }

RELEASE_FRAME_MMZ:
    if (input_data_big != XMEDIA_NULL) {
        ret  = xmedia_mmz_unmap(input_data_big);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_img_big mmz unmap fail\n");
        }
    }
    if (g_debug_file_init_flag == XMEDIA_TRUE) {
        fclose(mod->debug_file);
        g_debug_file_init_flag = XMEDIA_FALSE;
    }
    return XMEDIA_SUCCESS;
}


