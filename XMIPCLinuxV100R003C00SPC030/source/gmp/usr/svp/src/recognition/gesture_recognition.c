#include "gesture_recognition.h"

static xmedia_bool g_debug_file_init_flag = XMEDIA_FALSE;
static xmedia_s32 g_gesture_tracker_idx = -1;
static xmedia_bool g_gesture_id_flag[XMEDIA_SVP_MAX_TARGET_NUM * SVP_MAX_LOST_COUNT] = { 0 };
static xmedia_svp_gesture_alarm g_gesture_store[GESTURE_MAX_STORE_NUM] = {0};

static xmedia_float fminf_t(float a, float b)
{
    if (a > b)
    {
        return b;
    }else{
        return a;
    }
}

static xmedia_float fmaxf_t(float a, float b)
{
    if (a > b)
    {
        return a;
    }else{
        return b;
    }
}

typedef struct {
    xmedia_float x_min, y_min, x_max, y_max;
} BoundingBox;

static xmedia_s32 max(xmedia_s32 a, xmedia_s32 b)
{
    if (a > b) {
        return a;
    } else {
        return b;
    }
}

static xmedia_s32 min(xmedia_s32 a, xmedia_s32 b)
{
    if (a > b) {
        return b;
    } else {
        return a;
    }
}

xmedia_float calculate_angle(xmedia_s32 cx1, xmedia_s32 cy1, xmedia_s32 cx2, xmedia_s32 cy2)
{
    // 根据两个关键点组成的向量计算角度

    // 获取第一个关键点坐标（注意y坐标取反）
    xmedia_s32 x1 = cx1;
    xmedia_s32 y1 = -cy1;

    // 获取第二个关键点坐标（注意y坐标取反）
    xmedia_s32 x2 = cx2;
    xmedia_s32 y2 = -cy2;

    // 计算两个关键点之间的水平和垂直距离
    xmedia_s32 dx = x2 - x1;
    xmedia_s32 dy = y2 - y1;

    // 根据dx, dy计算弧度值
    xmedia_float radian_angle = atan2(dy, dx);

    // 将弧度值转换为角度值（-pi 到 pi 范围内）
    xmedia_float degree_angle = radian_angle * (180.0 / M_PI);

    return degree_angle;
}

BoundingBox bbox_rotate(BoundingBox bbox, xmedia_float angle, xmedia_s32 rows, xmedia_s32 cols)
{
    xmedia_float x_min = bbox.x_min;
    xmedia_float y_min = bbox.y_min;
    xmedia_float x_max = bbox.x_max;
    xmedia_float y_max = bbox.y_max;

    xmedia_float scale = (float)cols / rows;

    xmedia_float c_x = (x_min + x_max) / 2;
    xmedia_float c_y = (y_min + y_max) / 2;

    xmedia_float x[4] = { x_min - c_x, x_max - c_x, x_max - c_x, x_min - c_x };
    xmedia_float y[4] = { y_min - c_y, y_min - c_y, y_max - c_y, y_max - c_y };

    xmedia_float angle_rad = angle * M_PI / 180.0;
    xmedia_float cos_angle = cos(angle_rad);
    xmedia_float sin_angle = sin(angle_rad);

    xmedia_float x_t[4], y_t[4];
    for (xmedia_s32 i = 0; i < 4; ++i) {
        x_t[i] = (cos_angle * x[i] * scale + sin_angle * y[i]) / scale;
        y_t[i] = -sin_angle * x[i] * scale + cos_angle * y[i];
    }

    xmedia_float new_x_min = c_x + fminf_t(fminf_t(x_t[0], x_t[1]), fminf_t(x_t[2], x_t[3]));
    xmedia_float new_x_max = c_x + fmaxf_t(fmaxf_t(x_t[0], x_t[1]), fmaxf_t(x_t[2], x_t[3]));
    xmedia_float new_y_min = c_y + fminf_t(fminf_t(y_t[0], y_t[1]), fminf_t(y_t[2], y_t[3]));
    xmedia_float new_y_max = c_y + fmaxf_t(fmaxf_t(y_t[0], y_t[1]), fmaxf_t(y_t[2], y_t[3]));

    BoundingBox rotated_bbox = { new_x_min, new_y_min, new_x_max, new_y_max };
    return rotated_bbox;
}

BoundingBox square_bbox(BoundingBox bbox)
{
    BoundingBox square_bbox = bbox; // 复制 bbox 到 square_bbox

    xmedia_float h = bbox.y_max - bbox.y_min + 1; // 计算高度
    xmedia_float w = bbox.x_max - bbox.x_min + 1; // 计算宽度
    xmedia_float l = (h > w) ? h : w; // 取较大的值作为正方形的边长

    square_bbox.x_min =
        bbox.x_min + w * 0.5 - l * 0.5; // 计算正方形的新左上角 x 坐标
    square_bbox.y_min =
        bbox.y_min + h * 0.5 - l * 0.5; // 计算正方形的新左上角 y 坐标
    square_bbox.x_max =
        square_bbox.x_min + l - 1; // 计算正方形的新右下角 x 坐标
    square_bbox.y_max =
        square_bbox.y_min + l - 1; // 计算正方形的新右下角 y 坐标

    return square_bbox; // 返回正方形的边界框及其边长
}

xmedia_s32 gesture_recognition_init(recognition_attr *attr, const xmedia_svp_gesture_model *model)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules gesture_recognition_model;
    gesture_recognition_model.load_mode = model->model_type;
    gesture_recognition_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;
    gesture_recognition_model.pathname = model->model_info[1].file.pathname;

    ret = npu_load_model(&gesture_recognition_model, &attr->npu_model);

    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "recognition load model failed ! \n");
        return XMEDIA_FAILURE;
    }
    *(attr->npu_model.user_count) += 1;

    return XMEDIA_SUCCESS;
}

xmedia_s32 gesture_module_uninit(xmedia_svp_gesture_module *mod)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_module_uninit param err ! \n");
        return XMEDIA_FAILURE;
    }

    if (mod->gesture_recognition_attr != XMEDIA_NULL) {
        if (mod->gesture_recognition_attr->npu_model.user_count != XMEDIA_NULL &&
            *(mod->gesture_recognition_attr->npu_model.user_count) != 0) {
            ret = npu_unload_model(&mod->gesture_recognition_attr->npu_model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "gesture_recognition unload modle failed ! \n");
                return XMEDIA_FAILURE;
            }

            SVP_TRACE(MODULE_DBG_NOTICE, "gesture_recognition unload modle successfully ! \n");
        }
        free(mod->gesture_recognition_attr);
    }

    if (mod->gesture_keypoint_attr != XMEDIA_NULL) {
        if (mod->gesture_keypoint_attr->npu_model.user_count != XMEDIA_NULL &&
            *(mod->gesture_keypoint_attr->npu_model.user_count) != 0) {
        ret = npu_unload_model(&mod->gesture_keypoint_attr->npu_model);
        if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "gesture_keypoint_attr unload modle failed ! \n");
            return XMEDIA_FAILURE;
            }
            SVP_TRACE(MODULE_DBG_NOTICE, "gesture_keypoint_attr unload modle successfully ! \n");
        }
        free(mod->gesture_keypoint_attr);
    }

    xmedia_s32 *keypoint_len = (xmedia_s32 *)(mod->gesture_detect_attr->private_data);

    if (keypoint_len != XMEDIA_NULL) {
        free(keypoint_len);
    }

    if (mod->gesture_detect_attr != XMEDIA_NULL) {
        if (mod->gesture_detect_attr->model.user_count != XMEDIA_NULL &&
            *(mod->gesture_detect_attr->model.user_count) != 0) {
            ret = npu_unload_model(&mod->gesture_detect_attr->model);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_NOTICE, "gesture_detect_attr unload modle failed ! \n");
                return XMEDIA_FAILURE;
            }

            SVP_TRACE(MODULE_DBG_NOTICE, "gesture_detect_attr unload modle successfully ! \n");
        }
        free(mod->gesture_detect_attr);
    }

    SVP_TRACE(MODULE_DBG_NOTICE, "gesture_module_uninit successfully ! \n");

    return XMEDIA_SUCCESS;
}

xmedia_s32 gesture_module_init(xmedia_svp_gesture_module *mod, const xmedia_svp_gesture_model *model)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_modules gesture_detect_model;

    mod->gesture_detect_attr = (detect_param *)calloc(1, sizeof(detect_param));
    if (mod->gesture_detect_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_detect_attr alloc failed !\n");
        return XMEDIA_FAILURE;
    }

    mod->gesture_detect_attr->attr.detect_threshold = 0.5;
    gesture_detect_model.load_mode = model->model_type;
    gesture_detect_model.pathname = model->model_info[0].file.pathname;
    gesture_detect_model.buf = model->model_info[0].mem.buf;
    gesture_detect_model.len = model->model_info[0].mem.len;
    gesture_detect_model.alg_type = XMEDIA_SVP_ALG_TYPE_GESTURE;

    // 2个手势关键点
    xmedia_s32 *keypoint_len = (xmedia_s32 *)calloc(1, sizeof(xmedia_s32));
    *keypoint_len = GESTURE_KEYPOINT_LEN;
    if (keypoint_len == XMEDIA_NULL) {
        free(mod->gesture_detect_attr);
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture keypoint_len alloc failed !\n");
        return XMEDIA_FAILURE;
    }
    mod->gesture_detect_attr->private_data = (xmedia_void *)keypoint_len;
    gesture_detect_model.format = XMEDIA_SVP_INPUTDATA_FORMAT_RGB888;

    ret = yolov8_init(mod->gesture_detect_attr, &gesture_detect_model);
    if (ret != XMEDIA_SUCCESS) {
        free(mod->gesture_detect_attr);
        free(keypoint_len);
        gesture_module_uninit(mod);
        SVP_TRACE(MODULE_DBG_NOTICE, "detect_init failed ! \n");
        return XMEDIA_FAILURE;
    }

    mod->gesture_keypoint_attr =(keypoint_attr *)calloc(1, sizeof(keypoint_attr));
    if (mod->gesture_keypoint_attr == XMEDIA_NULL) {
        free(mod->gesture_detect_attr);
        free(keypoint_len);
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_keypoint_attr alloc failed !\n");
        return XMEDIA_FAILURE;
    }

    mod->gesture_recognition_attr = (recognition_attr *)calloc(1, sizeof(recognition_attr));
    if (mod->gesture_recognition_attr == XMEDIA_NULL) {
        free(mod->gesture_detect_attr);
        free(keypoint_len);
        free(mod->gesture_keypoint_attr);
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_recognition_attr alloc failed !\n");
        return XMEDIA_FAILURE;
    }

    ret = gesture_recognition_init(mod->gesture_recognition_attr, model);
    if (ret != XMEDIA_SUCCESS) {
        gesture_module_uninit(mod);
        free(mod->gesture_detect_attr);
        free(keypoint_len);
        free(mod->gesture_keypoint_attr);
        free(mod->gesture_recognition_attr);
        SVP_TRACE(MODULE_DBG_NOTICE, "recognition_init failed ! \n");
        return XMEDIA_FAILURE;
    }

    mod->debug_enable = XMEDIA_FALSE;
    mod->debug_file = XMEDIA_NULL;
    //mod->luma_thres = DEFAULT_FACE_LUMA;

    return XMEDIA_SUCCESS;
}


xmedia_s32 alg_crop_gesture_fast(const xmedia_svp_input_image *input_img, xmedia_void *input_viraddr,
    xmedia_svp_rect *gesture_rect, xmedia_video_frame_info *output_frame, xmedia_float angle, xmedia_s32 index,
    xmedia_u32 target_num)
{

    xmedia_s32 ret = XMEDIA_SUCCESS;
    svp_cv_image input_crop_img = { 0 };
    svp_cv_image output_crop_img = { 0 };
    xmedia_s32 x1, y1, x2, y2;
    xmedia_s32 x_side, y_side;
    xmedia_s32 c_x1, c_y1, c_x2, c_y2;
    xmedia_u64 align_phyaddr;
    xmedia_u64 *align_viraddr = XMEDIA_NULL;
    svp_cv_image resize_output_1920 = {0};
    svp_cv_image resize_output_192 = {0};

    xmedia_u64 crop_phyaddr;
    xmedia_void *crop_viraddr =  XMEDIA_NULL;

    xmedia_video_frame_info *gesture_input = XMEDIA_NULL;
    gesture_input = malloc(sizeof(xmedia_video_frame_info));

    if (gesture_input == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_input malloc failed!\n");
        goto RELEASE_FRAME_MMZ;
    }
    memset(gesture_input, 0, sizeof(xmedia_video_frame_info));

    size_t curr_VPSS_HEIGHT = input_img->frame->frame.height;
    size_t curr_VPSS_WIDTH = input_img->frame->frame.width;

    // deal input
    input_crop_img.img_buffer[0] = (xmedia_char *)input_viraddr;
    input_crop_img.img_buffer[1] = (xmedia_char *)input_viraddr + (curr_VPSS_WIDTH * curr_VPSS_HEIGHT);
    input_crop_img.width = curr_VPSS_WIDTH;
    input_crop_img.hight = curr_VPSS_HEIGHT;
    // 小图坐标转换成大图坐标
    c_x1 = (xmedia_u32)(gesture_rect->x1 / INPUT_DEFAULT_WIDE * curr_VPSS_WIDTH);
    c_y1 = (xmedia_u32)(gesture_rect->y1 / INPUT_DEFAULT_HIGH * curr_VPSS_HEIGHT);
    c_x2 = (xmedia_u32)(gesture_rect->x2 / INPUT_DEFAULT_WIDE * curr_VPSS_WIDTH);
    c_y2 = (xmedia_u32)(gesture_rect->y2 / INPUT_DEFAULT_HIGH * curr_VPSS_HEIGHT);

    xmedia_s32 width_ex = c_x2 - c_x1;
    xmedia_s32 height_ex = c_y2 - c_y1;
    xmedia_s32 cx = (c_x1 + c_x2) / 2;
    xmedia_s32 cy = (c_y1 + c_y2) / 2;

    xmedia_s32 max_dimension = max(width_ex, height_ex);
    xmedia_s32 crop_x1 = cx - max_dimension;
    xmedia_s32 crop_y1 = cy - max_dimension;
    xmedia_s32 crop_x2 = cx + max_dimension;
    xmedia_s32 crop_y2 = cy + max_dimension;
    if (crop_x1 % 2 != 0) {
        crop_x1 = crop_x1 - 1;
    }
    if (crop_x2 % 2 != 0) {
        crop_x2 = crop_x2 + 1;
    }
    if (crop_y1 % 2 != 0) {
        crop_y1 = crop_y1 - 1;
    }
    if (crop_y2 % 2 != 0) {
        crop_y2 = crop_y2 + 1;
    }

    if (crop_x1 < 0 || crop_y1 < 0 || crop_x2 > curr_VPSS_WIDTH ||
        crop_y2 > curr_VPSS_HEIGHT) {
        x1 = max(0, crop_x1);
        y1 = max(0, crop_y1);
        x2 = min(curr_VPSS_WIDTH, crop_x2);
        y2 = min(curr_VPSS_HEIGHT, crop_y2);

    } else {
        x1 = crop_x1;
        y1 = crop_y1;
        x2 = crop_x2;
        y2 = crop_y2;
    }

    // 将目标检测框的坐标转换为裁剪后的相对坐标。获得目标检测框在裁剪后图片中的位置，因为后面旋转图片也要对目标检测框进行旋转。
    xmedia_s32 normalized_x1 = c_x1 - x1;
    xmedia_s32 normalized_y1 = c_y1 - y1;
    xmedia_s32 normalized_x2 = c_x2 - x1;
    xmedia_s32 normalized_y2 = c_y2 - y1;

    output_crop_img.img_buffer[0] =
        (xmedia_char *)calloc(1, (y2 - y1) * (x2 - x1) * 3 / 2);

    if (output_crop_img.img_buffer[0] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE,"gesture output crop  buffer , alloc failed !\n");
        goto RELEASE_FRAME_MMZ;
    }
    output_crop_img.img_buffer[1] =
        output_crop_img.img_buffer[0] + ((y2 - y1) * (x2 - x1));

    ret = svp_img_crop(&input_crop_img, &output_crop_img, x1, y1, x2, y2);

    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture svp_img_crop failed! \n");
        goto RELEASE_FRAME_MMZ;
    }

    //如果尺寸大于1920 缩放到1920
    if(output_crop_img.width > GESTURE_RESIZE_OUTPUT_IMG_WIDE_1920 ||
        output_crop_img.hight > GESTURE_RESIZE_OUTPUT_IMG_WIDE_1920) {
        resize_output_1920.width = GESTURE_RESIZE_OUTPUT_IMG_WIDE_1920;
        resize_output_1920.hight = GESTURE_RESIZE_OUTPUT_IMG_HIGH_1920;
        resize_output_1920.img_buffer[0] =
            (xmedia_char *)calloc(1, resize_output_1920.width * resize_output_1920.hight * 3 / 2);
        if (resize_output_1920.img_buffer[0] == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE,"resize_output_1920  buffer , alloc failed !\n");
            goto RELEASE_FRAME_MMZ;
        }
        resize_output_1920.img_buffer[1] =
            resize_output_1920.img_buffer[0] + resize_output_1920.width * resize_output_1920.hight;

        ret = svp_img_resize(&output_crop_img, &resize_output_1920);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "gesture svp_img_resize 1920 failed! \n");
            goto RELEASE_FRAME_MMZ;
        }

        resize_output_192.width = GESTURE_RESIZE_OUTPUT_IMG_WIDE_192;
        resize_output_192.hight = GESTURE_RESIZE_OUTPUT_IMG_HIGH_192;
        resize_output_192.img_buffer[0] =
            (xmedia_char *)calloc(1, resize_output_192.width * resize_output_192.hight * 3 / 2);
        if (resize_output_192.img_buffer[0] == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE,"resize_output_192  buffer , alloc failed !\n");
            goto RELEASE_FRAME_MMZ;
        }

        resize_output_192.img_buffer[1] =
            resize_output_192.img_buffer[0] + resize_output_192.width * resize_output_192.hight;

        ret = svp_img_resize(&resize_output_1920, &resize_output_192);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "gesture svp_img_resize 192 failed! \n");
            goto RELEASE_FRAME_MMZ;
        }
    }else {
        resize_output_192.width = GESTURE_RESIZE_OUTPUT_IMG_WIDE_192;
        resize_output_192.hight = GESTURE_RESIZE_OUTPUT_IMG_HIGH_192;
        resize_output_192.img_buffer[0] =
            (xmedia_char *)calloc(1, resize_output_192.width * resize_output_192.hight * 3 / 2);
        if (resize_output_192.img_buffer[0] == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE,"resize_output_192  buffer , alloc failed !\n");
            goto RELEASE_FRAME_MMZ;
        }

        resize_output_192.img_buffer[1] =
            resize_output_192.img_buffer[0] + resize_output_192.width * resize_output_192.hight;

        ret = svp_img_resize(&output_crop_img, &resize_output_192);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "gesture svp_img_resize 192 failed! \n");
            goto RELEASE_FRAME_MMZ;
        }
    }

#ifdef GRSTURE_DEBUG_SAVE_FILE
    if (access("src_192p.bin", 0) == 0) {
        remove("src_192p.bin");
    }
    FILE *fp001 = fopen("src_192p.bin", "wb");
    fwrite(resize_output_192.img_buffer[0], 192*192*3/2, 1, fp001);
    fclose(fp001);
#endif

    BoundingBox box;
    box.x_min = (xmedia_float)normalized_x1 / output_crop_img.width;
    box.y_min = (xmedia_float)normalized_y1 / output_crop_img.hight;
    box.x_max = (xmedia_float)normalized_x2 / output_crop_img.width;
    box.y_max = (xmedia_float)normalized_y2 / output_crop_img.hight;
    output_crop_img.width = GESTURE_RESIZE_OUTPUT_IMG_WIDE_192;
    output_crop_img.hight = GESTURE_RESIZE_OUTPUT_IMG_HIGH_192;

    svp_warpaffine_info warpaffine_info = { 0 };
    xmedia_float warp_center_x = output_crop_img.width / 2;
    xmedia_float warp_center_y = output_crop_img.hight / 2;
    xmedia_float warp_up_x = warp_center_x;
    xmedia_float warp_up_y = warp_center_y + 60;
    xmedia_float warp_down_x = warp_center_x + 60;
    xmedia_float warp_down_y = warp_center_y;

    warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] = warp_center_x;
    warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] = warp_center_y;

    warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 1] = warp_up_x;
    warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 1) + 1)] = warp_up_y;

    warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 2] = warp_down_x;
    warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 2) + 1)] = warp_down_y;

    warpaffine_info.warpaffine_pairpack[index].keypoints[6] = warp_center_x;
    warpaffine_info.warpaffine_pairpack[index].keypoints[7] = warp_center_y - 60;

    warpaffine_info.warpaffine_pairpack[index].keypoints[8] = warp_center_x - 60;
    warpaffine_info.warpaffine_pairpack[index].keypoints[9] = warp_center_y;

    //if(detect_result.kpt[i][1].x > detect_result.kpt[i][0].x){
    warpaffine_info.warpaffine_pairpack[index].targetpoints[0] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0];
    warpaffine_info.warpaffine_pairpack[index].targetpoints[1] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)];
    //}else{
    warpaffine_info.warpaffine_pairpack[index].targetpoints[2] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] +
        cos(PI / 2 - (angle / 180 * PI)) * 60;
    warpaffine_info.warpaffine_pairpack[index].targetpoints[3] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] -
        sin(PI / 2 - (angle / 180 * PI)) * 60;
    //}

    warpaffine_info.warpaffine_pairpack[index].targetpoints[4] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] +
        60 * sin(PI / 2 - (angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[5] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] +
        60 * cos(PI / 2 - (angle / 180 * PI));

    warpaffine_info.warpaffine_pairpack[index].targetpoints[6] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] -
        60 * sin(PI / 2 - (angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[7] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] -
        60 * cos(PI / 2 - (angle / 180 * PI));

    warpaffine_info.warpaffine_pairpack[index].targetpoints[8] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] +
        60 * cos(PI / 2 - (angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[9] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] +
        60 * sin(PI / 2 - (angle / 180 * PI));

    warpaffine_info.warpaffine_pairpack[index].targetpoints[0] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0];
    warpaffine_info.warpaffine_pairpack[index].targetpoints[1] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)];
    //}else{
    warpaffine_info.warpaffine_pairpack[index].targetpoints[2] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] +
        cos((angle / 180 * PI)) * 60;
    warpaffine_info.warpaffine_pairpack[index].targetpoints[3] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] +
        sin((angle / 180 * PI)) * 60;
    //}

    warpaffine_info.warpaffine_pairpack[index].targetpoints[4] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] +
        60 * sin((angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[5] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] -
        60 * cos((angle / 180 * PI));

    warpaffine_info.warpaffine_pairpack[index].targetpoints[6] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] -
        60 * cos((angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[7] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] -
        60 * sin((angle / 180 * PI));

    warpaffine_info.warpaffine_pairpack[index].targetpoints[8] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[2 * 0] -
        60 * sin((angle / 180 * PI));
    warpaffine_info.warpaffine_pairpack[index].targetpoints[9] =
        warpaffine_info.warpaffine_pairpack[index].keypoints[((2 * 0) + 1)] +
        60 * cos((angle / 180 * PI));

    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "gesture_align_buf", &align_phyaddr,(xmedia_void **)&align_viraddr,
        target_num * output_crop_img.width *output_crop_img.hight * 3 / 2);

    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "gesture_align mmz alloc fail !\n");
        goto RELEASE_FRAME_MMZ;
    }

    warpaffine_info.warpaffine_pairpack[index].warpaffine_output =
        (xmedia_char *)(align_viraddr) +
        (index * output_crop_img.width * output_crop_img.hight * 3 / 2);

    C_ALG_IMAGE_INFO src_img = { 0 };
    C_ALG_IMAGE_INFO dst_img = { 0 };

    src_img.image_buffer = (unsigned char *)resize_output_192.img_buffer[0];
    src_img.image_width = output_crop_img.width;
    src_img.image_height = output_crop_img.hight;
    src_img.image_stride = output_crop_img.width;

    dst_img.image_width = output_crop_img.width;
    dst_img.image_height = output_crop_img.hight;
    dst_img.image_stride = output_crop_img.width;
    dst_img.image_buffer =
        (unsigned char *)warpaffine_info.warpaffine_pairpack[index].warpaffine_output;

    memset(dst_img.image_buffer, 255,
           dst_img.image_height * dst_img.image_stride * 3 / 2);

    C_ALG_RESULT alg_result = alg_api_face_feature_warpaffine(
        &src_img, &dst_img,
        (xmedia_float *)&warpaffine_info.warpaffine_pairpack[index].targetpoints,
        (xmedia_float *)&warpaffine_info.warpaffine_pairpack[index].keypoints);

    if (alg_result != 0) {
        SVP_TRACE(MODULE_DBG_NOTICE,
                  "alg_api_face_feature_warpaffine failed, error:%d !\n",
                  alg_result);
        goto RELEASE_FRAME_MMZ;
    }

    angle = 90 - angle;

    BoundingBox box_out = bbox_rotate(box, angle, output_crop_img.width, output_crop_img.hight);
    BoundingBox transformed_bbox;
    transformed_bbox.x_min = box_out.x_min * output_crop_img.width;
    transformed_bbox.y_min = box_out.y_min * output_crop_img.hight;
    transformed_bbox.x_max = box_out.x_max * output_crop_img.width;
    transformed_bbox.y_max = box_out.y_max * output_crop_img.hight;

    BoundingBox bi;
    bi.x_min = (xmedia_s32)transformed_bbox.x_min;
    bi.y_min = (xmedia_s32)transformed_bbox.y_min;
    bi.x_max = (xmedia_s32)transformed_bbox.x_max;
    bi.y_max = (xmedia_s32)transformed_bbox.y_max;

    BoundingBox b = square_bbox(bi);
    xmedia_s32 x_left = (xmedia_s32)b.x_min;
    xmedia_s32 y_top = (xmedia_s32)b.y_min;
    xmedia_s32 x_right = (xmedia_s32)b.x_max;
    xmedia_s32 y_bottom = (xmedia_s32)b.y_max;

    if (x_left % 2 != 0) {
        x_left = x_left - 1;
    }
    if (x_right % 2 == 0) {
        x_right = x_right + 1;
    }
    if (y_top % 2 != 0) {
        y_top = y_top - 1;
    }
    if (y_bottom % 2 == 0) {
        y_bottom = y_bottom + 1;
    }
    xmedia_s32 stride_crop = ((x_right + 1 - x_left) + 15) / 16 * 16;

    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "resize_input_buf", &crop_phyaddr, &crop_viraddr,
        stride_crop * (y_bottom - y_top + 1) * 3 / 2);

    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "bbox_crop_image alloc failed! \n");
        goto RELEASE_FRAME_MMZ;
    }

    memset(crop_viraddr, 255, stride_crop * (y_bottom - y_top + 1) * 3 / 2);

    xmedia_s32 h_c, w_c;
    if (x_left < 0 || y_top < 0 || x_right > curr_VPSS_WIDTH ||
        y_bottom > curr_VPSS_HEIGHT) {
        xmedia_s32 x1_img = max(0, x_left);
        xmedia_s32 y1_img = max(0, y_top);
        xmedia_s32 x2_img = min(output_crop_img.width, x_right);
        xmedia_s32 y2_img = min(output_crop_img.hight, y_bottom);

        h_c = min(dst_img.image_height - y1_img, (y2_img - y1_img + 1));
        w_c = min(dst_img.image_width - x1_img, (x2_img - x1_img + 1));
        for (xmedia_s32 m = 0; m < h_c; m++) {
            memcpy(crop_viraddr + m * stride_crop,
                   (xmedia_void *)dst_img.image_buffer +
                       (y1_img + m) * dst_img.image_stride + x1_img,
                   w_c);
            memcpy(crop_viraddr + (y_bottom - y_top + 1) * stride_crop +
                       m / 2 * stride_crop,
                   (xmedia_void *)dst_img.image_buffer +
                       dst_img.image_stride * dst_img.image_height +
                       (y1_img + m) / 2 * dst_img.image_stride + x1_img,
                   w_c);
        }
    } else {
        h_c = min(dst_img.image_height - y_top, (y_bottom - y_top + 1));
        w_c = min(dst_img.image_width - x_left, (x_right - x_left + 1));
        for (int m = 0; m < h_c; m++) {
            memcpy(crop_viraddr + m * stride_crop,
                   (xmedia_void *)dst_img.image_buffer +
                       (y_top + m) * dst_img.image_stride + x_left,
                   w_c);
            memcpy(crop_viraddr + (y_bottom - y_top + 1) * stride_crop +
                       m / 2 * stride_crop,
                   (xmedia_void *)dst_img.image_buffer +
                       dst_img.image_stride * dst_img.image_height +
                       (y_top + m) / 2 * dst_img.image_stride + x_left,
                   w_c);
        }
    }

    x_side = y_bottom - y_top + 1;
    y_side = x_right - x_left + 1;
    gesture_input->frame.addr.y_phy_addr = crop_phyaddr;
    gesture_input->frame.addr.c_phy_addr = crop_phyaddr + stride_crop * y_side;
    gesture_input->frame.stride.y_stride = stride_crop;
    gesture_input->frame.stride.c_stride = stride_crop;
    gesture_input->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    gesture_input->frame.width = x_side;
    gesture_input->frame.height = y_side;

    ret = svp_vgs_resize(gesture_input, output_frame);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_vgs_resize failed:%d\n", ret);
        goto RELEASE_FRAME_MMZ;
    }

    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }

    if (crop_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(crop_phyaddr, crop_viraddr);
    }

    if (gesture_input != XMEDIA_NULL) {
        free(gesture_input);
    }

    if (output_crop_img.img_buffer[0] != XMEDIA_NULL) {
        free(output_crop_img.img_buffer[0]);
    }

    if (resize_output_1920.img_buffer[0] != XMEDIA_NULL) {
        free(resize_output_1920.img_buffer[0]);
    }

    if (resize_output_192.img_buffer[0] != XMEDIA_NULL) {
        free(resize_output_192.img_buffer[0]);
    }
    return XMEDIA_SUCCESS;

RELEASE_FRAME_MMZ:
    if (align_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(align_phyaddr, align_viraddr);
    }

    if (crop_viraddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(crop_phyaddr, crop_viraddr);
    }

    if (gesture_input != XMEDIA_NULL) {
        free(gesture_input);
    }

    if (output_crop_img.img_buffer[0] != XMEDIA_NULL) {
        free(output_crop_img.img_buffer[0]);
    }

    if (resize_output_1920.img_buffer[0] != XMEDIA_NULL) {
        free(resize_output_1920.img_buffer[0]);
    }

    if (resize_output_192.img_buffer[0] != XMEDIA_NULL) {
        free(resize_output_192.img_buffer[0]);
    }

    return XMEDIA_FAILURE;
}

xmedia_s32 svp_gesture_process(xmedia_svp_gesture_module *mod,
    const xmedia_svp_input_image *input_img_small, const xmedia_svp_input_image *input_img_big,
    xmedia_svp_gesture_result_info *result, xmedia_svp_detect_result_info *tracker_result)
{
    xmedia_s32 ret, i;
    xmedia_void *input_data_big_viraddr = XMEDIA_NULL;
    xmedia_u64 u64PhyAddr;
    xmedia_void *VirAddr = XMEDIA_NULL;
    xmedia_svp_input_image *best_img_small = XMEDIA_NULL;

    xmedia_float angle;
    if (mod->debug_enable == XMEDIA_TRUE) {
        g_debug_file_init_flag = XMEDIA_TRUE;
        mod->debug_file = fopen("debug_info.log", "a+");
        if (mod->debug_file == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE, "fopen filed !\n");
            g_debug_file_init_flag = XMEDIA_FALSE;
        }
    }

    if (mod == XMEDIA_NULL || input_img_small == XMEDIA_NULL || input_img_big == XMEDIA_NULL ||
        input_img_big == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "svp_gesture_process param is NULL!\n");
        if (g_debug_file_init_flag == XMEDIA_TRUE) {
            fclose(mod->debug_file);
            g_debug_file_init_flag = XMEDIA_FALSE;
        }
        return XMEDIA_FAILURE;
    }

    if ((input_img_small->frame->frame.addr.y_phy_addr == 0) ||
        (input_img_small->frame->frame.width != INPUT_DEFAULT_WIDE) ||
        (input_img_small->frame->frame.height != INPUT_DEFAULT_HIGH)) {
        SVP_TRACE(MODULE_DBG_ERR, "picture size w:%d  h:%d \n",
                     input_img_small->frame->frame.width,
                     input_img_small->frame->frame.height);
        return XMEDIA_FAILURE;
    }

    if ((input_img_big->frame->frame.addr.y_phy_addr == 0) ||
        (input_img_big->frame->frame.width != 1920) ||
        (input_img_big->frame->frame.height != 1080)) {
        SVP_TRACE(MODULE_DBG_ERR, "picture size w:%d  h:%d \n",
                     input_img_big->frame->frame.width,
                     input_img_big->frame->frame.height);
        return XMEDIA_FAILURE;
    }

    if (input_img_small->frame->frame.stride.y_stride == 0 || input_img_big->frame->frame.stride.y_stride == 0) {
        SVP_TRACE(MODULE_DBG_NOTICE, "Frame stride err\n");
        return XMEDIA_FAILURE;
    }

    input_data_big_viraddr = xmedia_mmz_map(input_img_big->frame->frame.addr.y_phy_addr,
        input_img_big->frame->frame.width * input_img_big->frame->frame.height * 3 / 2, XMEDIA_FALSE);
    if (input_data_big_viraddr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, "input_data_big_viraddr mmap failed\n");
        goto RELEASE_FRAME_MMZ;
    }

    //1.检测
    memset(tracker_result, 0, sizeof(xmedia_svp_detect_result_info));
    ret = detect_keypoint_process(mod->gesture_detect_attr, input_img_small,
        tracker_result, &tracker_result->keypoints_result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_NOTICE, "detect_keypoint_process failed !\n");
        goto RELEASE_FRAME_MMZ;
    }

    //追踪
    if (mod->gesture_detect_attr->tracklet.enable) {
        ret = svp_bytetracker(tracker_result,
                             &(mod->gesture_detect_attr->tracklet),
                             mod->gesture_detect_attr, &g_gesture_tracker_idx,
                             g_gesture_id_flag);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "bytetracker failed !\n");
            goto RELEASE_FRAME_MMZ;
        }
    }

    tracker_result->keypoints_result.detect_kpt_num = tracker_result->target_num;
    result->hand_num = tracker_result->target_num;

    for (i = 0; i < tracker_result->target_num; i++) {
        best_img_small = malloc(sizeof(xmedia_svp_input_image));
        if (best_img_small == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE, "best_img_small malloc failed!\n");
            assert(0);
            goto RELEASE_FRAME_MMZ;
        }

        memset(best_img_small, 0, sizeof(xmedia_svp_input_image));
        best_img_small->frame = malloc(sizeof(xmedia_video_frame_info));
        if (best_img_small->frame == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_NOTICE, "best_img_small->frame malloc failed!\n");
            assert(0);
            goto RELEASE_FRAME_MMZ;
        }
        memset(best_img_small->frame, 0, sizeof(xmedia_video_frame_info));
        xmedia_s32 stride_t = (GESTURE_BEST_OUTPUT_IMG_WIDE + 15) / 16 * 16;

        ret = svp_mmz_alloc_and_map(XMEDIA_NULL, "best_frame_buf", &u64PhyAddr, &VirAddr,
            stride_t * GESTURE_BEST_OUTPUT_IMG_WIDE * 3 / 2);

        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "Best frame mmz alloc failed! \n");
            goto RELEASE_FRAME_MMZ;
        }

        best_img_small->frame->frame.width = GESTURE_BEST_OUTPUT_IMG_WIDE;
        best_img_small->frame->frame.height = GESTURE_BEST_OUTPUT_IMG_HIGH;
        best_img_small->frame->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
        best_img_small->frame->frame.stride.y_stride = stride_t;
        best_img_small->frame->frame.stride.c_stride = stride_t;
        best_img_small->frame->frame.addr.y_phy_addr = u64PhyAddr;
        best_img_small->frame->frame.addr.c_phy_addr = u64PhyAddr + stride_t * 96;
        memset(VirAddr, 0, stride_t * GESTURE_BEST_OUTPUT_IMG_WIDE * 3 / 2);

        angle = calculate_angle(tracker_result->keypoints_result.kpt[i][0].x,
                                tracker_result->keypoints_result.kpt[i][0].y,
                                tracker_result->keypoints_result.kpt[i][1].x,
                                tracker_result->keypoints_result.kpt[i][1].y);

        ret = alg_crop_gesture_fast(input_img_big, input_data_big_viraddr,
                                    &tracker_result->targets[i].rect,
                                    best_img_small->frame, angle, i,
                                    tracker_result->target_num);

#ifdef GRSTURE_DEBUG_SAVE_FILE
        if (access("src_96p.bin", 0) == 0) {
            remove("src_96p.bin");
        }
        FILE *fp_000 = fopen("src_96p.bin","wb");
        fwrite(VirAddr, 96*96*3/2, 1, fp_000);
        fclose(fp_000);
#endif

        ret = npu_run_model(&mod->gesture_recognition_attr->npu_model, u64PhyAddr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_NOTICE, "select run model failed! \n");
            goto RELEASE_FRAME_MMZ;
        }

        xmedia_u8 *addr;
        xmedia_float arr[GESTURE_CLASS] = { 0 };
        xmedia_float result_arr[GESTURE_CLASS] = { 0 };
        addr = (xmedia_u8 *)mod->gesture_recognition_attr->npu_model.output.tensor[0].addr;

        for (xmedia_u8 m = 0; m < GESTURE_CLASS; m++) {
            arr[m] = dequantize(
                addr[m],
                mod->gesture_recognition_attr->npu_model.output.tensor[0].quant.scale,
                mod->gesture_recognition_attr->npu_model.output.tensor[0].quant.zp);
        }

        softmax(arr, sizeof(arr) / sizeof(xmedia_float), result_arr);

        xmedia_float max_v = 0;
        xmedia_u8 max_id = 0;
        //float score = 0;

        for (xmedia_u8 m = 0; m < GESTURE_CLASS; m++) {
            result->gesture_result[i].select_score = result_arr[m]; //分数

            if (result_arr[m] > max_v) {
                max_v = result_arr[m];
                max_id = m;
            }
        }

        if (max_id == GESTURE_OK && max_v >= GESTURE_THRES) {
            result->gesture_result[i].gesture_class = XMEDIA_SVP_CLASS_GESTURE_OK;
        } else if (max_id == GESTURE_THUMB && max_v >= GESTURE_THRES) {
            result->gesture_result[i].gesture_class = XMEDIA_SVP_CLASS_GESTURE_THUMB;
        } else if (max_id == GESTURE_V && max_v >= GESTURE_THRES) {
            result->gesture_result[i].gesture_class = XMEDIA_SVP_CLASS_GESTURE_V;
        } else if (max_id == GESTURE_PALM && max_v >= GESTURE_THRES) {
            result->gesture_result[i].gesture_class = XMEDIA_SVP_CLASS_GESTURE_PALM;
        } else {
            result->gesture_result[i].gesture_class = XMEDIA_SVP_CLASS_GESTURE_NoGesture;
        }

       if (VirAddr != XMEDIA_NULL) {
            svp_mmz_unmap_and_free(u64PhyAddr, VirAddr);
        }

        free(best_img_small->frame);
        free(best_img_small);
    }

    if (input_data_big_viraddr != XMEDIA_NULL) {
        xmedia_mmz_unmap(input_data_big_viraddr);
    }

    if (g_debug_file_init_flag == XMEDIA_TRUE) {
        fclose(mod->debug_file);
        g_debug_file_init_flag = XMEDIA_FALSE;
    }

    return XMEDIA_SUCCESS;

RELEASE_FRAME_MMZ:

    if (best_img_small->frame != XMEDIA_NULL) {
        free(best_img_small->frame);
    }

    if (best_img_small != XMEDIA_NULL) {
        free(best_img_small);
    }

    if (input_data_big_viraddr != XMEDIA_NULL) {
        xmedia_mmz_unmap(input_data_big_viraddr);
    }

    if (VirAddr != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(u64PhyAddr, VirAddr);
    }

    if (g_debug_file_init_flag == XMEDIA_TRUE) {
        fclose(mod->debug_file);
        g_debug_file_init_flag = XMEDIA_FALSE;
    }

    return XMEDIA_FAILURE;
}

xmedia_void svp_gesture_store(xmedia_svp_gesture_result_info *result, xmedia_svp_detect_result_info *tracker_result)
{
    xmedia_s32 gesture_store_num = 0;
    for(xmedia_s32 j = 0; j < result->hand_num; j++)
    {
        xmedia_u8 status = 0;
        for (xmedia_s32 i = 0; i < GESTURE_MAX_STORE_NUM; i++)
        {
            if (tracker_result->targets[j].tracker_id == g_gesture_store[i].gesture_tracker_id)
            {
                //判断class
                if (result->gesture_result[j].gesture_class == g_gesture_store[i].gesture_class)
                {
                    status = 1;
                    break;
                }
                else if (result->gesture_result[j].gesture_class == GESTURE_OK ||
                        result->gesture_result[j].gesture_class == GESTURE_THUMB ||
                        result->gesture_result[j].gesture_class == GESTURE_V)
                {
                    //不相同手势 替换手势
                    status = 2;
                    g_gesture_store[i].gesture_class = result->gesture_result[j].gesture_class;
                    break;
                } else {
                    continue;
                }
            }
        }

        if (status == 0)
        {
            //不存在该id 将数组加入 且告警
            if (result->gesture_result[j].gesture_class == GESTURE_OK ||
                result->gesture_result[j].gesture_class == GESTURE_THUMB ||
                result->gesture_result[j].gesture_class == GESTURE_V)
            {
                result->gesture_result[j].alarm_status = 1;
                g_gesture_store[gesture_store_num].gesture_class = result->gesture_result[j].gesture_class;
                g_gesture_store[gesture_store_num].gesture_tracker_id = tracker_result->targets[j].tracker_id;
                gesture_store_num++;
                if(gesture_store_num == 99){
                    gesture_store_num = 0;
                    memset(g_gesture_store, 0, sizeof(g_gesture_store));
                }
            }
        }
        else if (status == 1)
        {
            //存在相同手势 不告警
            result->gesture_result[j].alarm_status = 0;
        }
        else if (status == 2)
        {
            //手势切换
            if (result->gesture_result[j].gesture_class == GESTURE_OK ||
                result->gesture_result[j].gesture_class == GESTURE_THUMB ||
                result->gesture_result[j].gesture_class == GESTURE_V)
            {
                result->gesture_result[j].alarm_status = 1;
            }
        } else {
            continue;
        }
    }
    return;
}
