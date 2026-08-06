#include "video_attribute_nn.h"
#include "face_recognition.h"
#include "libalg_api.h"
#include <sys/time.h>

static svp_keypoint_point persets_point = {
        .point_arry = {{38.2946, 51.6963}, {73.5318, 51.5014},
                        {56.0252, 71.7366}, {41.5493, 92.3655},
                        {70.7299, 92.2041}},
};

#define FVA_S_TO_MS           1000LLU
#define FVA_NS_TO_MS          1000000LLU

/* 最大人脸面积 */
#define FVA_MAX_FACE  360 * 360

// bytetracker id flag
static xmedia_s32 g_vaf_tracker_idx = -1;
static xmedia_bool g_vaf_idx_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = {0};

xmedia_s32 common_model_init(common_model_param *attr, const xmedia_svp_modules *common_model)
{
    xmedia_s32 ret;

    if ((attr == NULL) || (common_model == NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "common_model_init param is NULL !\n");
        return XMEDIA_FAILURE;
    }

    ret = npu_load_model(common_model, &(attr->npu_model));
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "load model failed ! \n");
    }
    *(attr->npu_model.user_count) += 1;

    return XMEDIA_SUCCESS;
}

static xmedia_void va_cal_facepose(svp_keypoint_targets *kp_target)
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

    float lmx_rot[5] ={0.f};
    float lmy_rot[5] ={0.f};

    for(int i=0; i<5; i++){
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

static xmedia_float different_type_iou(xmedia_svp_detect_result *box1, xmedia_svp_detect_result *box2)
{
    xmedia_float area1;
    xmedia_float area2;
    xmedia_float mix_area;

    mix_area = STD_MAX(0.0f, STD_MIN(box1->rect.x2, box2->rect.x2) -
                          STD_MAX(box1->rect.x1, box2->rect.x1)) *
               STD_MAX(0.0f, STD_MIN(box1->rect.y2, box2->rect.y2) -
                          STD_MAX(box1->rect.y1, box2->rect.y1));
    if ((mix_area - SVP_EPSILON) <= 0.0f) {
        return 0.0f;
    }
    area1 = (box1->rect.x2 - box1->rect.x1) * (box1->rect.y2 - box1->rect.y1);
    area2 = (box2->rect.x2 - box2->rect.x1) * (box2->rect.y2 - box2->rect.y1);

    return (mix_area / STD_MIN(area1, area2));
}

static xmedia_s32 va_fourclass_process(common_model_param *attr, xmedia_u64 img_src_phy, xmedia_s8 *result) 
{
    xmedia_s32 ret;
    xmedia_u8 *addr;

    ret = npu_run_model(&attr->npu_model, img_src_phy);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
        *result = 1;
        return XMEDIA_FAILURE;
    }
    //四分类  反量化 + softmax
    {
        xmedia_float arr[4] = {0};
        xmedia_float result_arr[4] = {0};
        addr = (xmedia_u8 *)attr->npu_model.output.tensor[0].addr;
        arr[0] = dequantize(addr[0], attr->npu_model.output.tensor[0].quant.scale,
                            attr->npu_model.output.tensor[0].quant.zp);
        arr[1] = dequantize(addr[1], attr->npu_model.output.tensor[0].quant.scale,
                            attr->npu_model.output.tensor[0].quant.zp);
        arr[2] = dequantize(addr[2], attr->npu_model.output.tensor[0].quant.scale,
                            attr->npu_model.output.tensor[0].quant.zp);
        arr[3] = dequantize(addr[3], attr->npu_model.output.tensor[0].quant.scale,
                            attr->npu_model.output.tensor[0].quant.zp);
        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        xmedia_float max_v = 0;
        xmedia_u8 max_id = 0;
        for(xmedia_u8 i = 0;i < 4;i++) {
            if(result_arr[i] > max_v) {
                 max_v = result_arr[i];
                 max_id = i;
            }
        }
        *result = max_id;   // 类别,0:老人 1:成人 2:青少年 3:小孩
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void svp_va_get_face_rect(xmedia_svp_fva_result_info *result, xmedia_video_rect *rect,
                                        xmedia_u32 *rect_num, xmedia_u8 result_num)
{
    xmedia_u32 j = 0;
    xmedia_u32 x1;
    xmedia_u32 y1;
    xmedia_u32 x2;
    xmedia_u32 y2;
    xmedia_u32 face_num = 0;
    xmedia_video_rect *rect_cfg;

    rect_cfg = rect;
    for (j = 0; j < result_num; j++) {
        if (face_num >= FR_MAX_CAL_LUMA_TECT_NUM) {
            break;
        }
        if (result->targets[j].face_rect_exit != XMEDIA_TRUE) {
            continue;
        }
        // 取整
        x1 = (xmedia_u32)roundf(result->targets[j].pface_rect.x1 / 2) * 2;
        y1 = (xmedia_u32)roundf(result->targets[j].pface_rect.y1 / 2) * 2;
        x2 = (xmedia_u32)roundf(result->targets[j].pface_rect.x2 / 2) * 2;
        y2 = (xmedia_u32)roundf(result->targets[j].pface_rect.y2 / 2) * 2;
        rect_cfg->x = x1;
        rect_cfg->y = y1;
        rect_cfg->width = (abs(x1 - x2));
        rect_cfg->height = (abs(y1 - y2));
        rect_cfg++;
        face_num++;
    }

    *rect_num = face_num;
}

static xmedia_s32 va_cal_face_luma_by_vgs(const xmedia_svp_input_image *input_image,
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
            return ret;
        }
    
        ret = xmedia_vgs_submit_job(handle);
        if (ret != XMEDIA_SUCCESS) {
            xmedia_vgs_cancel_job(handle);
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_vgs_submit_job fail, Error(%#x)\n", ret);
            return ret;
        }
        ret = xmedia_vgs_wait_job(handle, 2000);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "wait job fail, Error(%#x)\n", ret);
            return ret;
        }
        return XMEDIA_SUCCESS;
}

static xmedia_s32 va_cal_face_luma(const xmedia_svp_input_image *input_image, xmedia_svp_fva_result_info *result, xmedia_u8 num,
                                   FILE *debug_file, xmedia_u64 luma_thres)
{
    xmedia_u8 i = 0;
    xmedia_u8 j = 0;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_video_rect *rect;
    xmedia_u32 rect_num = 0;
    xmedia_u64 *rect_luma;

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

    svp_va_get_face_rect(result, rect, &rect_num, num);
    if  (rect_num == 0 || rect_num != result->pface_num) {
        if (rect_num != result->pface_num) {
            SVP_TRACE(MODULE_DBG_NOTICE, "luma cal face num error !\n");
            return XMEDIA_FAILURE;
        }
        free(rect_luma);
        free(rect);
        return ret;
    }
    ret = va_cal_face_luma_by_vgs(input_image, rect, rect_num, rect_luma);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "vgs cal luma fail, Error(%#x)\n", ret);
    }
    // 筛选出高亮度的框
    for (i = 0; i < rect_num; i++) {
        if ((rect_luma[i]/(rect[i].width * rect[i].height)) < luma_thres) {
            result->pface_num--;
        }
    }
    for (i = 0, j = 0; i < num; i++) {
        if (j == rect_num)
            break;
        if (result->targets[i].face_rect_exit != XMEDIA_TRUE) 
            continue;
        if ((rect_luma[j]/(rect[j].width * rect[j].height)) < luma_thres) {
            result->pface_num--;
            result->targets[i].face_rect_exit = XMEDIA_FALSE;
            memset(&result->targets[i].pface_rect, 0, sizeof(xmedia_svp_rect));
        }
        j++;
    }
    free(rect_luma);
    free(rect);

    return ret;
}

static xmedia_s32 va_twoclass_process(common_model_param  *attr, xmedia_u64 img_src_phy, xmedia_s8 *result)
{
    xmedia_s32 ret;
    xmedia_u8 *addr;

    ret = npu_run_model(&attr->npu_model, img_src_phy);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
        *result = -1;
        return XMEDIA_FAILURE;
    }
    //二分类  反量化 + softmax
    xmedia_float arr[2] = {0};
    xmedia_float result_arr[2] = {0};
    addr = (xmedia_u8 *)attr->npu_model.output.tensor[0].addr;
    arr[0] = dequantize(addr[0], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
    arr[1] = dequantize(addr[1], attr->npu_model.output.tensor[0].quant.scale, attr->npu_model.output.tensor[0].quant.zp);
    softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

    // 返回1是二分类中类别1，返回-1是二分类中类别2
    *result = result_arr[0] >= result_arr[1] ? -1 : 1;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 va_get_keypoint_result(svp_keypoint_targets *keypoint_targets, xmedia_npu_model* npu_model, xmedia_float *keypoint_score)
{
    xmedia_u8 *addr;
    xmedia_s32 i;
    xmedia_float arr[2] = {0};
    xmedia_float result_arr[2] = {0};

    if (keypoint_targets == XMEDIA_NULL || npu_model == XMEDIA_NULL ||
        npu_model->output.tensor[0].addr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR," param abnormal,  va_get_keypoint_result failed !\n");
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

static xmedia_s32 va_keypoint_process(xmedia_svp_fva_result_info *result, xmedia_u8 num, common_model_param  *attr,
                            svp_keypoint_result_info *keypoint_result,
                            const xmedia_svp_input_image *input_data, va_ive_sobel_attr *sobel_attr,
                            va_face_pose_attr pose_attr, FILE *debug_file, xmedia_bool bypass[][4])
{
    xmedia_s32 ret, i, j;
    svp_cv_image input_crop_img;
    svp_cv_image output_crop_img;
    xmedia_u32 c_x1, c_y1, c_x2, c_y2;
    xmedia_u32 w, h, x_center, y_center;
    xmedia_s32 i_x1, i_y1, i_x2, i_y2;
    svp_cv_image resize_output_img;
//    svp_cv_image resize_output_img_2;
//    svp_cv_image input_sobel;
    xmedia_u64 npu_phyaddr_k;
//    xmedia_u64 npu_phyaddr_r;
//    xmedia_u64 npu_phyaddr_i;
//    xmedia_s32 ave_gradient;
//  char debug_data[DEBUG_INFO_BUF_SIZE];
    svp_keypoint_targets keypoint_targets;
    xmedia_float one_keypoint_score = 0.0f;

    keypoint_result->after_filter_num = 0;
    resize_output_img.width = FACE_REIZE_OUTPUT_IMG_WIDE;
    resize_output_img.hight = FACE_RESIZE_OUTUT_IMG_HIGH;
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "svp_keypoint_outbuf", &npu_phyaddr_k,
                                (xmedia_void **)&(resize_output_img.img_buffer[0]),
                                FACE_REIZE_OUTPUT_IMG_WIDE * FACE_RESIZE_OUTUT_IMG_HIGH * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_keypoint_outbuf  mmz alloc fail !\n");
        return XMEDIA_FAILURE;
    }
    resize_output_img.img_buffer[1] = resize_output_img.img_buffer[0] +
                                        resize_output_img.width * resize_output_img.hight;

    input_crop_img.img_buffer[0] = (xmedia_char *)input_data;
    input_crop_img.img_buffer[1] = (xmedia_char *)input_data + (INPUT_DEFAULT_WIDE * INPUT_DEFAULT_HIGH);
/*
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
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL,"input_sobel",&npu_phyaddr_i,
                                (xmedia_void **)&(input_sobel.img_buffer[0]),
                                FR_ADAPT_SOBEL_INPUT * FR_ADAPT_SOBEL_INPUT * 3/2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input_sobel  mmz alloc fail !\n");
        return XMEDIA_FAILURE;
    }
    input_sobel.img_buffer[1] = input_sobel.img_buffer[0] +
                                        input_sobel.width * input_sobel.hight;
*/
    input_crop_img.width = INPUT_DEFAULT_WIDE;
    input_crop_img.hight = INPUT_DEFAULT_HIGH;

    for (i = 0; i < num; i++) {
        // 追踪限制条件
        // 追踪限制条件
        if (result->targets[i].face_rect_exit != XMEDIA_TRUE)
            continue;
        if (bypass[i][0] == XMEDIA_FALSE && bypass[i][1] == XMEDIA_FALSE &&
              bypass[i][2] == XMEDIA_FALSE && bypass[i][3] == XMEDIA_FALSE)
            continue;

        c_x1 = (xmedia_u32)roundf(result->targets[i].pface_rect.x1 / 2) * 2;
        c_y1 = (xmedia_u32)roundf(result->targets[i].pface_rect.y1 / 2) * 2;
        c_x2 = (xmedia_u32)roundf(result->targets[i].pface_rect.x2 / 2) * 2;
        c_y2 = (xmedia_u32)roundf(result->targets[i].pface_rect.y2 / 2) * 2;

        w = ((c_x2 - c_x1) / 4) * 4;
        h = ((c_y2 - c_y1) / 4) * 4;


        x_center = c_x1 + w / 2;
        y_center = c_y1 + h / 2;
        w > h ? (h = w) : (w = h);

        i_x1 = x_center - w / 2;
        i_x2 = x_center + w / 2;
        i_y1 = y_center - h / 2;
        i_y2 = y_center + h / 2;
#if 0
        if (i_x1 < 0 || i_x2 > INPUT_DEFAULT_WIDE || i_y1 < 0 || i_y2 > INPUT_DEFAULT_HIGH) {
            continue;
        }
#else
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
#endif

        if ((i_y2 - i_y1) < 16 || (i_x2 - i_x1) < 16)
            continue;

        output_crop_img.img_buffer[0] = (xmedia_char *)calloc(1, w * h * 3/2);
        if (output_crop_img.img_buffer[0] == NULL) {
            SVP_TRACE(MODULE_DBG_ERR, "output crop  buffer , alloc failed !\n");
            goto RELEASE_RESIZE_MMZ;
        }

        output_crop_img.img_buffer[1] = output_crop_img.img_buffer[0] + w * h;

        ret = svp_img_crop(&input_crop_img, &output_crop_img, i_x1, i_y1, i_x2, i_y2);
        if (ret != XMEDIA_SUCCESS) {
            if (output_crop_img.img_buffer[0] != XMEDIA_NULL) {
            free(output_crop_img.img_buffer[0]);
            output_crop_img.img_buffer[0] = XMEDIA_NULL;
            }
            continue;
        }
        // 缩放
        memset(resize_output_img.img_buffer[0], 0,
               FACE_REIZE_OUTPUT_IMG_WIDE * FACE_RESIZE_OUTUT_IMG_HIGH * 3/2);
/*
        memset(resize_output_img_2.img_buffer[0], 0,
               FR_ADAPT_SOBEL_RESIZE * FR_ADAPT_SOBEL_RESIZE * 3/2);
*/
        ret = svp_img_resize(&output_crop_img, &resize_output_img);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_img_resize failed! \n");
            if (output_crop_img.img_buffer[0] != XMEDIA_NULL) {
            free(output_crop_img.img_buffer[0]);
            output_crop_img.img_buffer[0] = XMEDIA_NULL;
            }
            continue;
        }
        
        // 释放抠正方形图的内存
        if (output_crop_img.img_buffer[0] != NULL) {
            free(output_crop_img.img_buffer[0]);
            output_crop_img.img_buffer[0] = NULL;
        }

/*
        ret = svp_img_resize(&output_crop_img, &resize_output_img_2);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_img_resize failed! \n");
            goto FREE_CROP_MEM;
        }


        // 人脸框去除背景、头发等影响因素，64x64四边分别缩小8，输出为48x48
        svp_img_crop(&resize_output_img_2, &input_sobel, 8, 8, 56, 56);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "svp_img_crop failed! \n");
            goto FREE_CROP_MEM;
        }

        // 释放抠正方形图的内存
        if (output_crop_img.img_buffer[0] != NULL) {
            free(output_crop_img.img_buffer[0]);
            output_crop_img.img_buffer[0] = NULL;
        }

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
*/
        
        ret = npu_run_model(&attr->npu_model, npu_phyaddr_k);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "keypoint run model failed! \n");
            goto RELEASE_RESIZE_MMZ;
        }
        memset(&keypoint_targets, 0x00, sizeof(svp_keypoint_targets));
        ret = va_get_keypoint_result(&keypoint_targets, &attr->npu_model, &one_keypoint_score);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "get keypoint_result failed! \n");
            goto RELEASE_RESIZE_MMZ;
        }

        // fwrite debug file
/*        if (debug_file != XMEDIA_NULL &&) {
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
            sprintf(debug_data, "keypoint_score:%.2f, keypoint_thres:%.2f\n", one_keypoint_score, 0.8f);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
        }
*/        
        if (one_keypoint_score < 0.75f) {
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
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].tracker_id = result->targets[i].tracker_id;
        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].tracker_age = result->targets[i].tracker_age;
//        keypoint_result->keypoint_targets[keypoint_result->after_filter_num].score = one_keypoint_score;

        // 推测人脸姿态
        (xmedia_void)va_cal_facepose(&keypoint_result->keypoint_targets[keypoint_result->after_filter_num]);

        // fwrite debug file
/*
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
#if 0
            memset(debug_data, 0, sizeof(debug_data));
            sprintf(debug_data, "ave_gradient:%d,sobel_thres:%d\n", ave_gradient, sobel_attr->sobel_thres);
            fwrite(debug_data, 1, strlen(debug_data), debug_file);
#endif

            FILE *fp_debug_1 = fopen("debug_face_resize_48p.bin","wb");
            fwrite((void*)resize_output_img.img_buffer[0], resize_output_img.width*resize_output_img.hight *3 / 2,
                   1, fp_debug_1);
            fclose(fp_debug_1);
        }
*/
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
/*
    if (resize_output_img_2.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_r,resize_output_img_2.img_buffer[0]);
    }

    if (input_sobel.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_i,input_sobel.img_buffer[0]);
    }
*/
    return XMEDIA_SUCCESS;
/*
FREE_CROP_MEM:
    if (output_crop_img.img_buffer[0] != XMEDIA_NULL) {
        free(output_crop_img.img_buffer[0]);
        output_crop_img.img_buffer[0] = XMEDIA_NULL;
    }
*/
RELEASE_RESIZE_MMZ:
    if (resize_output_img.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_k, resize_output_img.img_buffer[0]);
    }
/*
    if (resize_output_img_2.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_r,resize_output_img_2.img_buffer[0]);
    }

    if (input_sobel.img_buffer[0] != XMEDIA_NULL) {
        (xmedia_void)svp_mmz_unmap_and_free(npu_phyaddr_i,input_sobel.img_buffer[0]);
    }
*/
    return XMEDIA_FAILURE;
}

static xmedia_void face_video_attribute_get_result(xmedia_u16 id, video_attribute_param *param,
                                                    xmedia_svp_fva_result_info *result, xmedia_svp_detect_result_info detect_result)
{   
    if (id < 0 || id > XMEDIA_SVP_MAX_TARGET_NUM || param == XMEDIA_NULL || result == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "param invalid !\n"); 
    }
    result->targets[id].tracker_age = detect_result.targets[id].tracker_age;
    result->targets[id].tracker_id = detect_result.targets[id].tracker_id;
    result->targets[id].face_rect_exit = XMEDIA_FALSE;   // 默认不存在人脸目标，iou相交后才存在
    result->targets[id].face_quality = detect_result.targets[id].detect_score;
 
    // 口罩 赋值历史数据
    if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].wear_mask >= param->face_attr_cnt_thd - 1) // 2
        result->targets[id].class_type.wear_mask = XMEDIA_SVP_FACEATTR_MASK;
    else if (abs(param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].wear_mask) < param->face_attr_cnt_thd -1)
        result->targets[id].class_type.wear_mask = XMEDIA_SVP_FACEATTR_UNKNOWN_MASK;
    else
        result->targets[id].class_type.wear_mask = XMEDIA_SVP_FACEATTR_NMASK;
    // 眼镜
    if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].wear_glasses >= param->face_attr_cnt_thd)
        result->targets[id].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_GLASSES;
    else if (abs(param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].wear_glasses) < param->face_attr_cnt_thd)
        result->targets[id].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES;
    else
        result->targets[id].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_NGLASSES;
    // 年龄类别4分类
    if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].age_class_cnt[0] >= param->face_attr_cnt_thd)
        result->targets[id].class_type.age_class = XMEDIA_SVP_FACEATTR_OLD;
    else if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].age_class_cnt[1] >= param->face_attr_cnt_thd)
        result->targets[id].class_type.age_class = XMEDIA_SVP_FACEATTR_ADULT;
    else if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].age_class_cnt[2] >= param->face_attr_cnt_thd)
        result->targets[id].class_type.age_class = XMEDIA_SVP_FACEATTR_TEEN;
    else if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].age_class_cnt[3] >= param->face_attr_cnt_thd)
        result->targets[id].class_type.age_class = XMEDIA_SVP_FACEATTR_CHILDAGE;
    else
        result->targets[id].class_type.age_class = XMEDIA_SVP_FACEATTR_UNKNOWN_AGE;
    // 性别
    if (param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].woman_class >= param->face_attr_cnt_thd)
        result->targets[id].class_type.gender_class = XMEDIA_SVP_FACEATTR_WOMAN;
    else if (abs(param->face_attr.vaf_history_arry[detect_result.targets[id].tracker_id].woman_class) < param->face_attr_cnt_thd)
        result->targets[id].class_type.gender_class = XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER;
    else
        result->targets[id].class_type.gender_class = XMEDIA_SVP_FACEATTR_MAN;
    return;
}


static xmedia_void timeout_reconfirm_onece_attr(xmedia_u64 ctime, face_history_result *history_result, xmedia_u8 face_attr_cnt_thd, xmedia_u64 timeout)
{
    xmedia_u8 i;

    // 确认状态只重新确认一次，未确认状态忽略
    if ((ctime - history_result->retime) > timeout) {
        history_result->retime = ctime;
        // 眼镜
        if (history_result->wear_glasses >= face_attr_cnt_thd)
            history_result->wear_glasses = face_attr_cnt_thd - 1;
        if (history_result->wear_glasses <= -(face_attr_cnt_thd))
            history_result->wear_glasses = 1 - (face_attr_cnt_thd);
        // 口罩
        if (history_result->wear_mask >= face_attr_cnt_thd - 1)
            history_result->wear_mask = face_attr_cnt_thd - 1 - 1;
        if (history_result->wear_mask <= -(face_attr_cnt_thd - 1))
            history_result->wear_mask = 1 -(face_attr_cnt_thd - 1);
        // 年龄
        for (i = 0; i < 4; i++) {
            if (history_result->age_class_cnt[i] >= face_attr_cnt_thd)
                history_result->age_class_cnt[i] = face_attr_cnt_thd - 1;
        }
        // 性别
        if (history_result->woman_class >= face_attr_cnt_thd)
            history_result->woman_class = face_attr_cnt_thd - 1;
        if (history_result->woman_class <= -(face_attr_cnt_thd))
            history_result->woman_class = 1 -(face_attr_cnt_thd);
    }
}

static xmedia_s32 face_video_attribute_nn_process(video_attribute_param *param, xmedia_video_frame_info *frame_small,
                                               xmedia_video_frame_info *frame_big, xmedia_svp_fva_result_info *result,
                                               xmedia_u8 *face_attr_target_num)
{
    xmedia_s32 ret;
    xmedia_u32 i, j;
    xmedia_void *input_data_small;
    xmedia_void *input_data_big;
    xmedia_float w_ratio, h_ratio;
    xmedia_svp_detect_result_info p_detect_result;
    xmedia_svp_detect_result_info f_detect_result;
    xmedia_u64 align_phyaddr;
    xmedia_u64 *align_viraddr;
    struct timespec tp;

    if ((param == XMEDIA_NULL) || (frame_big == XMEDIA_NULL) ||
        (frame_small == XMEDIA_NULL) || (result == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_fr_process param is NULL!\n");
        return XMEDIA_FAILURE;
    }

    if ((frame_small->frame.stride.y_stride == 0) || (frame_big->frame.stride.y_stride == 0)) {
        SVP_TRACE(MODULE_DBG_NOTICE, "Frame stride err\n");
        return XMEDIA_FAILURE;
    }
    input_data_small = (xmedia_void*)xmedia_mmz_map(frame_small->frame.addr.y_phy_addr,
                                                    (frame_small->frame.stride.y_stride) *
                                                    (frame_small->frame.height) * 3/2,
                                                    XMEDIA_FALSE);
    if (input_data_small == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input frame_small mmap failed !\n");
        return XMEDIA_FAILURE;
    }
    input_data_big = (xmedia_void*)xmedia_mmz_map(frame_big->frame.addr.y_phy_addr,
                                                  (frame_big->frame.stride.y_stride) *
                                                  (frame_big->frame.height) * 3/2,
                                                  XMEDIA_FALSE);
    if (input_data_big == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input frame_big mmap failed !\n");
        xmedia_mmz_unmap((xmedia_void *)input_data_small);
        return XMEDIA_FAILURE;
    }

#ifdef VA_DEBUG_SAVE_PIC
    if (param->debug_file != XMEDIA_NULL)
    {
        FILE *fp_va_01 = fopen("va_src_1080p.bin", "wb");
        fwrite(input_data_big, (frame_big->frame.stride.y_stride) *
               (frame_big->frame.height) * 3 / 2, 1, fp_va_01);
        fclose(fp_va_01);
        
        FILE *fp_va_02 = fopen("va_src_360p.bin", "wb");
        fwrite(input_data_small, (frame_small->frame.stride.y_stride) *
               (frame_small->frame.height) * 3 / 2, 1, fp_va_02);
        fclose(fp_va_02);
    }
#endif
    w_ratio = frame_big->frame.width / frame_small->frame.width;
    h_ratio = frame_big->frame.height / frame_small->frame.height;

    memset(&p_detect_result, 0, sizeof(xmedia_svp_detect_result_info));
    memset(&f_detect_result, 0, sizeof(xmedia_svp_detect_result_info));

    // 人形检测 -> 改为头肩
    xmedia_svp_input_image svp_input;
    svp_input.frame = frame_small;
    ret = detect_process(param->person_detect_attr, &svp_input,             
                         &p_detect_result, param->person_detect_attr->anchors);
    if (ret != XMEDIA_SUCCESS) {
    	SVP_TRACE(MODULE_DBG_NOTICE, "person detect_process failed !\n");
        *face_attr_target_num = 0;
        goto RELEASE_FRAME_MMZ;
    }
    // 追踪
    if (param->person_detect_attr->tracklet.enable) {
    	ret = svp_bytetracker(&p_detect_result, &(param->person_detect_attr->tracklet),    // 人头扩大追踪
    					param->person_detect_attr, &g_vaf_tracker_idx, g_vaf_idx_flag);
    	if (ret != XMEDIA_SUCCESS) {
    		SVP_TRACE(MODULE_DBG_NOTICE, "bytetracker failed !\n");
            *face_attr_target_num = 0;
            goto RELEASE_FRAME_MMZ;
    	}
    }

    // 清除符合条件的历史数据，历史数组中lost只与人形id相关
    clock_gettime(CLOCK_MONOTONIC, &tp);
    xmedia_u64 cur_time = tp.tv_sec * FVA_S_TO_MS  + tp.tv_nsec / FVA_NS_TO_MS;
    for (i = 0; i < SVP_MAX_LOST_COUNT * XMEDIA_SVP_MAX_TARGET_NUM; i++) {
        if (param->face_attr.vaf_history_arry[i].used_flag == XMEDIA_TRUE) {
            param->face_attr.vaf_history_arry[i].lost_num++;
            if (param->face_attr.vaf_history_arry[i].lost_num >= SVP_MAX_LOST_COUNT - 1) { //追踪内是怎么计数？？
                memset(&param->face_attr.vaf_history_arry[i], 0, sizeof(face_history_result));
                param->face_attr.vaf_history_arry[i].used_flag = XMEDIA_FALSE;
            } else {
                timeout_reconfirm_onece_attr(cur_time, &param->face_attr.vaf_history_arry[i], param->face_attr_cnt_thd, param->fva_timeout_reconfirm);
            }
        }
    }

    *face_attr_target_num = p_detect_result.target_num;
    if(*face_attr_target_num == 0) {
        goto RELEASE_FRAME_MMZ;
    }

    for (i = 0; i < p_detect_result.target_num; i++) {
        memcpy(&result->targets[i].person_rect, &p_detect_result.targets[i].rect, sizeof(xmedia_svp_rect));
        param->face_attr.vaf_history_arry[p_detect_result.targets[i].tracker_id].lost_num = 0;
        if (param->face_attr.vaf_history_arry[p_detect_result.targets[i].tracker_id].used_flag == XMEDIA_FALSE) {
            param->face_attr.vaf_history_arry[p_detect_result.targets[i].tracker_id].retime = cur_time;
        }
        param->face_attr.vaf_history_arry[p_detect_result.targets[i].tracker_id].used_flag = XMEDIA_TRUE;
        
        // 人形目标存在根据id 取历史判断的人脸属性，若之后不与人脸框相交，则清除人脸属性
        face_video_attribute_get_result(i, param, result, p_detect_result);
    }

    for (i = 0; i < p_detect_result.target_num; i++) {
        if (p_detect_result.targets[i].tracker_age >= param->tracker_age_in) {
            // 当有人形追踪age>=3时，进行人脸检测
            ret = detect_process(param->face_detect_attr, &svp_input,
                                 &f_detect_result, param->face_detect_attr->anchors);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "face detect_process failed !\n");
                *face_attr_target_num = 0;
                goto RELEASE_FRAME_MMZ;
            }
            break;
        }
    }


    // 人脸属性跟随人脸框，人脸框不存在，属性设为未知
    if (f_detect_result.target_num == 0) {
        for (i = 0; i < *face_attr_target_num; i++) {
            result->targets[i].face_rect_exit = XMEDIA_FALSE;
            result->targets[i].class_type.wear_mask =  XMEDIA_SVP_FACEATTR_UNKNOWN_MASK;
            result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES;
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_UNKNOWN_AGE;
            result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER;
        }
        goto RELEASE_FRAME_MMZ;
    }

    xmedia_float box_iou;
    xmedia_bool p_jump[10] = {0};
    xmedia_bool f_jump[10] = {0};
    for (j = 0; j < f_detect_result.target_num; j++) {  // 人脸应在外层循环，与人形相交则符合跳出
        for (i = 0; i < p_detect_result.target_num; i++) {
            if (p_detect_result.targets[i].tracker_age < param->tracker_age_in) {
                // 当前result与pd_result相同
                // result->targets[i].face_rect_exit = XMEDIA_FALSE; // 新目标不赋值人脸属性
                // result->targets[i].class_type.wear_mask =  XMEDIA_SVP_FACEATTR_UNKNOWN_MASK;
                // result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES;
                // result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_UNKNOWN_AGE;
                // result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER;
                continue;
            }
            if (p_jump[i] == XMEDIA_TRUE || f_jump[j] == XMEDIA_TRUE)
                continue;
            box_iou = different_type_iou(&(p_detect_result.targets[i]), &(f_detect_result.targets[j]));
            if (box_iou >= 0.88f) {
                result->targets[i].face_rect_exit = XMEDIA_TRUE;  // 与人形iou相交后人脸框存在
                result->pface_num++;
                memcpy(&result->targets[i].pface_rect, &f_detect_result.targets[j].rect, sizeof(xmedia_svp_rect));
                p_jump[i] = XMEDIA_TRUE;
                f_jump[j] = XMEDIA_TRUE;
                continue;
            } else {
            }
        }
        if (f_jump[j] != XMEDIA_TRUE) {
        }
    }

#if 1  // 解除vgs 暂时修改为12x12 先过滤掉一部分
    // 宽、高、面积、不与人形框相交筛选删除
    xmedia_u8 pface_num_tmp;
    pface_num_tmp = result->pface_num;
    if (pface_num_tmp != 0) {
        for (i = 0; i < *face_attr_target_num; i++) {
            if (result->targets[i].face_rect_exit == XMEDIA_TRUE) {
                if ((result->targets[i].pface_rect.x2 - result->targets[i].pface_rect.x1) < 12 ||
                    (result->targets[i].pface_rect.y2 - result->targets[i].pface_rect.y1) < 12 ||
                    ((result->targets[i].pface_rect.x2 - result->targets[i].pface_rect.x1) *
                    (result->targets[i].pface_rect.y2 - result->targets[i].pface_rect.y1)) > FVA_MAX_FACE) {
                        result->targets[i].face_rect_exit = XMEDIA_FALSE;
                        memset(&result->targets[i].pface_rect, 0, sizeof(xmedia_svp_rect));
                        result->pface_num--;
                        continue;
                }
            } else {
                // result->targets[i].class_type.wear_mask =  XMEDIA_SVP_FACEATTR_UNKNOWN_MASK;
                // result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES;
                // result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_UNKNOWN_AGE;
                // result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER;
            }
        }
    }
#endif
    if (result->pface_num == 0) {
        goto RELEASE_FRAME_MMZ;
    }
    // 口罩、眼镜、年龄、性别是否要继续分类
    xmedia_bool bypass_mg[10][4] = {0};
    xmedia_u8 bypass_num = 0;
    for (i = 0; i < *face_attr_target_num; i++) {
        if (result->targets[i].face_rect_exit != XMEDIA_TRUE) 
            continue;
        // 口罩
        if (abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_mask) < param->face_attr_cnt_thd - 1)
            bypass_mg[i][0] = XMEDIA_TRUE;
        // 年龄
        if ((param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[0] < param->face_attr_cnt_thd) &&
            (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[1] < param->face_attr_cnt_thd) &&
            (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[2] < param->face_attr_cnt_thd) &&
            (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[3] < param->face_attr_cnt_thd) &&
            (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_mask <= -(param->face_attr_cnt_thd - 1))) {
                bypass_mg[i][2] = XMEDIA_TRUE;
        }
        // 眼镜
        if (abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_glasses) < param->face_attr_cnt_thd)
                bypass_mg[i][1] = XMEDIA_TRUE;
        // 性别
        if(abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].woman_class) < param->face_attr_cnt_thd &&
            (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_mask <= -(param->face_attr_cnt_thd - 1))) {
            bypass_mg[i][3] = XMEDIA_TRUE;
        }
        bypass_num += (bypass_mg[i][0] + bypass_mg[i][1] + bypass_mg[i][2] + bypass_mg[i][3]);
    }
    if (bypass_num == 0) {
        goto RELEASE_FRAME_MMZ;
    }
    // 亮度过滤
    if (0) {
        ret = va_cal_face_luma(&svp_input, result, *face_attr_target_num,
                            param->debug_file, param->luma_thres);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "filter face luma empty !\n");
            goto RELEASE_FRAME_MMZ;
        }
        if (result->pface_num == 0) {
            goto RELEASE_FRAME_MMZ;
        }
    }

    svp_keypoint_result_info keypoint_result = {0};
    ret = va_keypoint_process(result, *face_attr_target_num, param->common_model_attr[0], &keypoint_result,
                              input_data_small, &param->sobel_attr, param->pose_attr, param->debug_file, bypass_mg);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "keypoint process failed !\n");
        goto RELEASE_FRAME_MMZ;
    }
    if (keypoint_result.after_filter_num == 0) {
        goto RELEASE_FRAME_MMZ;
    }

    // 人脸仿射变换
    svp_warpaffine_info warpaffine_info = {0};
    for (i = 0; i < keypoint_result.after_filter_num; i++) {
        for (j = 0; j < 5; j++) {
            warpaffine_info.warpaffine_pairpack[i].keypoints[2 * j] = 
                                                    keypoint_result.keypoint_targets[i].keypoint_arry[j].x * w_ratio;
            warpaffine_info.warpaffine_pairpack[i].keypoints[((2 * j) + 1)] =
                                                    keypoint_result.keypoint_targets[i].keypoint_arry[j].y * h_ratio;
            warpaffine_info.warpaffine_pairpack[i].targetpoints[2 * j] = persets_point.point_arry[j].x;
            warpaffine_info.warpaffine_pairpack[i].targetpoints[((2 * j) + 1)] = persets_point.point_arry[j].y;
#ifdef VA_DEBUG_SAVE_PIC
             SVP_TRACE(MODULE_DBG_NOTICE, "1080p %d big face %d key_point (%f, %f)\n", i, j,
                       warpaffine_info.warpaffine_pairpack[i].keypoints[2 * j],
                       warpaffine_info.warpaffine_pairpack[i].keypoints[((2 * j) + 1)]);
#endif
        }
    }
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "NPU_VA_ALIGN" , &align_phyaddr, (xmedia_void **)&align_viraddr,
               keypoint_result.after_filter_num * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "NPU_FR_ALIGN mmz alloc fail !\n");
        goto RELEASE_FRAME_MMZ;
    }
    for(i = 0; i < keypoint_result.after_filter_num; i++) {
        warpaffine_info.warpaffine_pairpack[i].warpaffine_output = (xmedia_char *)(align_viraddr) +
                                                                   (i * FACE_ALIGN_OUTPUT_IMG_WIDE *
                                                                   FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
    }
    C_ALG_IMAGE_INFO src_img = {0};
    C_ALG_IMAGE_INFO dst_img = {0};
    src_img.image_buffer = (unsigned char *)input_data_big;
    src_img.image_width = frame_big->frame.width;
    src_img.image_height = frame_big->frame.height;
    src_img.image_stride = frame_big->frame.width;
    dst_img.image_width = 112;
    dst_img.image_height = 112;
    dst_img.image_stride = 112;
    xmedia_s8 classify_result = 0;
    for (i = 0; i < keypoint_result.after_filter_num; i++) {
        xmedia_u64 img_src_phy = align_phyaddr + (i * FACE_ALIGN_OUTPUT_IMG_WIDE * FACE_ALIGN_OUTPUT_IMG_HIGH * 3 / 2);
        dst_img.image_buffer = (unsigned char *)warpaffine_info.warpaffine_pairpack[i].warpaffine_output;
        // 反射变换
        C_ALG_RESULT alg_result = alg_api_face_feature_warpaffine(&src_img, &dst_img,
                                                         (float*)&warpaffine_info.warpaffine_pairpack[i].targetpoints,
                                                         (float*)&warpaffine_info.warpaffine_pairpack[i].keypoints);
        if (alg_result != 0) {
            SVP_TRACE(MODULE_DBG_NOTICE, "va warpaffine failed, error:%d !\n", alg_result);
            goto RELEASE_ALIGIN_MMZ;
        }
        /*
         * note: 20240924
         * 需要考虑分类模型输出类别的排序
         * classify_result,返回值 1:当前帧可能带口罩，-1:可能未口罩，年龄4分类是返回值为属性序号 0:老人 1:成人 2:青少年 3:小孩
         * wear_mask/glasses累计区间[-x,x]为不确定状态，[-∞,-x)(x,∞]为确定状态，x:可配阈值
         * 当为确定状态时，则同一id则不在送检
         */
        if (abs(param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_mask) < param->face_attr_cnt_thd - 1) {
            // 口罩分类
            ret = va_twoclass_process(param->common_model_attr[1], img_src_phy, &classify_result);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "va twoclass mask process fail! \n");
            }
            param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_mask =
            param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_mask + classify_result; // classify_result返回正数为带口罩
        }

        if (abs(param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_glasses) < param->face_attr_cnt_thd) {
            // 眼镜分类
            ret = va_twoclass_process(param->common_model_attr[2], img_src_phy, &classify_result);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "va twoclass glasses process fail! \n");
            }
            param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_glasses =
            param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_glasses + classify_result; // 正数为带眼镜
        }
        // 数组中id有满足mask为确定状态时进行性别、年龄识别
        if (param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].wear_mask == -(param->face_attr_cnt_thd - 1)) {
            if (((param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].age_class_cnt[0]) < param->face_attr_cnt_thd) &&
                ((param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].age_class_cnt[1]) < param->face_attr_cnt_thd) &&
                ((param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].age_class_cnt[2]) < param->face_attr_cnt_thd) &&
                ((param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].age_class_cnt[3]) < param->face_attr_cnt_thd)) {
                // 年龄分类
                ret = va_fourclass_process(param->common_model_attr[3], img_src_phy, &classify_result);
                if (ret != XMEDIA_SUCCESS) {
                    SVP_TRACE(MODULE_DBG_NOTICE, "va fourclass age process fail! \n");
                }
                (param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].age_class_cnt[classify_result]) ++;

            }
            if (abs(param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].woman_class) < param->face_attr_cnt_thd) {
                // 性别分类
                ret = va_twoclass_process(param->common_model_attr[4], img_src_phy, &classify_result);
                if (ret != XMEDIA_SUCCESS) {
                    SVP_TRACE(MODULE_DBG_NOTICE, "va twoclass gender process fail! \n");
                }
                param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].woman_class =
                param->face_attr.vaf_history_arry[keypoint_result.keypoint_targets[i].tracker_id].woman_class + classify_result; // 正数为WOMAN
            }
        }
    }

    // 人脸属性赋值，所有人形相交的人脸框均需要赋值
    for (i = 0; i < *face_attr_target_num; i++) {
        if (result->targets[i].face_rect_exit != XMEDIA_TRUE)
            continue;
        // 口罩
        if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_mask >= param->face_attr_cnt_thd - 1)
            result->targets[i].class_type.wear_mask = XMEDIA_SVP_FACEATTR_MASK;
        else if (abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_mask) < param->face_attr_cnt_thd - 1)
            result->targets[i].class_type.wear_mask = XMEDIA_SVP_FACEATTR_UNKNOWN_MASK;
        else
            result->targets[i].class_type.wear_mask = XMEDIA_SVP_FACEATTR_NMASK;
        // 眼镜
        if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_glasses >= param->face_attr_cnt_thd)
            result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_GLASSES;
        else if (abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].wear_glasses) < param->face_attr_cnt_thd)
            result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_UNKNOWN_GLASSES;
        else
            result->targets[i].class_type.wear_glasses = XMEDIA_SVP_FACEATTR_NGLASSES;
        // 年龄类别4分类
        if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[0] >= param->face_attr_cnt_thd)
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_OLD;
        else if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[1] >= param->face_attr_cnt_thd)
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_ADULT;
        else if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[2] >= param->face_attr_cnt_thd)
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_TEEN;
        else if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].age_class_cnt[3] >= param->face_attr_cnt_thd)
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_CHILDAGE;
        else
            result->targets[i].class_type.age_class = XMEDIA_SVP_FACEATTR_UNKNOWN_AGE;
        
        // 性别
        if (param->face_attr.vaf_history_arry[result->targets[i].tracker_id].woman_class >= param->face_attr_cnt_thd)
            result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_WOMAN;
        else if (abs(param->face_attr.vaf_history_arry[result->targets[i].tracker_id].woman_class) < param->face_attr_cnt_thd)
            result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_UNKNOWN_GENDER;
        else
            result->targets[i].class_type.gender_class = XMEDIA_SVP_FACEATTR_MAN;
    }

    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }
    
    if (input_data_small != XMEDIA_NULL) {
        ret = xmedia_mmz_unmap(input_data_small);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_data_small mmz unmap fail\n");
        }
    }
    if (input_data_big != XMEDIA_NULL) {
        ret  = xmedia_mmz_unmap(input_data_big);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_data_big mmz unmap fail\n");
        }
    }
    return XMEDIA_SUCCESS;

RELEASE_ALIGIN_MMZ:
    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }
RELEASE_FRAME_MMZ:
    if (input_data_small != XMEDIA_NULL) {
        ret = xmedia_mmz_unmap(input_data_small);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_data_small mmz unmap fail\n");
        }
    }
    if (input_data_big != XMEDIA_NULL) {
        ret  = xmedia_mmz_unmap(input_data_big);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "input_data_big mmz unmap fail\n");
        }
    }
    return XMEDIA_SUCCESS;
}


xmedia_s32 video_attribute_nn_process(video_attribute_param *param, const xmedia_svp_complex_input *image,
                                        xmedia_svp_fva_result_info *result)
{
    xmedia_s32 ret;

    switch (param->alg_type)
    {
    case XMEDIA_SVP_ALG_TYPE_FACE_ATTRIBUTE:
        ret = face_video_attribute_nn_process(param, image->frame[0],image->frame[1], result, &result->target_num);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "case FACE_ATTRIBUTE  failed! \n");
            return XMEDIA_FAILURE;
        }
        break;
    default:
        SVP_TRACE(MODULE_DBG_ERR, "alg type[%u] not support\n", param->alg_type);
        break;
    }

    return XMEDIA_SUCCESS;
}
