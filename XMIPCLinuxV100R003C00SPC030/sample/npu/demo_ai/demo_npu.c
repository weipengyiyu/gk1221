#include "demo_npu.h"
#include "demo_health_log.h"

#define SQ_ADAS_ENET_ONLY 0

#ifdef USE_OSD
static BITMAP_S g_bitmap;
#endif

static xmedia_s32 sample_svp_draw(xmedia_video_rect target_rect[], xmedia_u32 object_num,
                                    xmedia_video_frame_info *frame, xmedia_u32 draw_color)
{
    xmedia_s32 ret;
    xmedia_vgs_frame_info task = {0};
    xmedia_vgs_cover_attr cover[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_s32 handle = -1;
    xmedia_s32 i;
    xmedia_s32 valid_count = 0;
    
    if (0 == object_num || NULL == frame || NULL == target_rect) {
        SAMPLE_PRT("Invalid parameters\n");
        return XMEDIA_FAILURE;
    }
    
    object_num = object_num > XMEDIA_SVP_MAX_TARGET_NUM ? 
                  XMEDIA_SVP_MAX_TARGET_NUM : object_num;

    // ===== 关键修复1：清空cover数组 =====
    memset(cover, 0, sizeof(cover));
    
    memcpy(&task.img_in, frame, sizeof(xmedia_video_frame_info));
    memcpy(&task.img_out, frame, sizeof(xmedia_video_frame_info));

    // VGS初始化
    ret = xmedia_vgs_init();
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_vgs_init failed !\n");
        return ret;
    }

    ret = xmedia_vgs_create_job(&handle);
    if (XMEDIA_SUCCESS != ret) {
        xmedia_vgs_exit();
        SAMPLE_PRT("xmedia_vgs_create_job failed !\n");
        return XMEDIA_FAILURE;
    }

    // ===== 关键修复2：只添加有效的矩形 =====
    for (i = 0; i < object_num; i++) {
        // 检查矩形有效性
        if (target_rect[i].width <= 0 || target_rect[i].height <= 0) {
            continue;
        }
        
        // 确保坐标在图像范围内
        xmedia_s32 x = target_rect[i].x;
        xmedia_s32 y = target_rect[i].y;
        xmedia_s32 w = target_rect[i].width;
        xmedia_s32 h = target_rect[i].height;
        
        // 边界检查
        if (x >= 1920 || y >= 1080) {
            continue;
        }
        
        if (x + w > 1920) {
            w = 1920 - x;
        }
        if (y + h > 1080) {
            h = 1080 - y;
        }
        
        if (w <= 0 || h <= 0) {
            continue;
        }
        
        // ===== 关键修复3：偶数对齐 =====
        x = (x / 2) * 2;
        y = (y / 2) * 2;
        w = ((w + 1) / 2) * 2;  // 向上取偶
        h = ((h + 1) / 2) * 2;
        
        cover[valid_count].color = draw_color;
        cover[valid_count].cover_type = XMEDIA_VGS_COVER_TYPE_QUAD_RANGLE;
        cover[valid_count].quadrangle.is_solid = XMEDIA_FALSE;
        cover[valid_count].quadrangle.thick = 2;
        
        // 设置四个顶点
        cover[valid_count].quadrangle.points[0].x = x;
        cover[valid_count].quadrangle.points[0].y = y;
        cover[valid_count].quadrangle.points[1].x = x + w;
        cover[valid_count].quadrangle.points[1].y = y;
        cover[valid_count].quadrangle.points[2].x = x + w;
        cover[valid_count].quadrangle.points[2].y = y + h;
        cover[valid_count].quadrangle.points[3].x = x;
        cover[valid_count].quadrangle.points[3].y = y + h;
        
        valid_count++;
    }
    
    if (valid_count == 0) {
        SAMPLE_PRT("No valid rectangles to draw\n");
        xmedia_vb_destroy_pool(handle);
        xmedia_vgs_exit();
        return XMEDIA_SUCCESS;
    }

    // ===== 关键修复4：添加绘制任务 =====
    ret = xmedia_vgs_add_task_cover(handle, &task, cover, valid_count);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("xmedia_vgs_add_task_cover failed ! ret=%d, valid_count=%d\n", 
                   ret, valid_count);
        
        // 打印调试信息
        for (i = 0; i < valid_count; i++) {
            SAMPLE_PRT("  cover[%d]: (%d,%d)-(%d,%d)\n", i,
                       cover[i].quadrangle.points[0].x, cover[i].quadrangle.points[0].y,
                       cover[i].quadrangle.points[2].x, cover[i].quadrangle.points[2].y);
        }
        
        xmedia_vgs_cancel_job(handle);
        xmedia_vb_destroy_pool(handle);
        xmedia_vgs_exit();
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(handle);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("xmedia_vgs_submit_job failed ! ret=%d\n", ret);
        xmedia_vgs_cancel_job(handle);
        xmedia_vb_destroy_pool(handle);
        xmedia_vgs_exit();
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_vgs_wait_job failed ! ret=%d\n", ret);
        xmedia_vgs_cancel_job(handle);
    }

    // 清理资源
    xmedia_vb_destroy_pool(handle);
    xmedia_vgs_exit();
    
    return XMEDIA_SUCCESS;
}



xmedia_s32 svp_mmz_alloc_and_map(const xmedia_char *mmz_name, xmedia_char *buf_name,
                                                  xmedia_u64 *phy_addr, xmedia_void **virt_addr, xmedia_u32 size)
{
   *phy_addr = xmedia_mmz_alloc(mmz_name, buf_name, size);
   if (*phy_addr != XMEDIA_NULL) {
       *virt_addr = xmedia_mmz_map(*phy_addr, size, XMEDIA_FALSE);
       if (*virt_addr == XMEDIA_NULL) {
           SAMPLE_PRT("xmedia_mmz_map filed, size %d \n", size);
               xmedia_mmz_free(*phy_addr);
               return XMEDIA_FAILURE;
       }
   } else {
       SAMPLE_PRT("xmedia_mmz_alloc filed, size %d \n", size);
       return XMEDIA_FAILURE;
   }

   return XMEDIA_SUCCESS;
}

xmedia_void svp_mmz_unmap_and_free(xmedia_u64 phy_addr, xmedia_void *virt_addr)
{

   if (virt_addr != XMEDIA_NULL) {
       xmedia_mmz_unmap(virt_addr);
   }
   xmedia_mmz_free(phy_addr);
}

xmedia_void read_json1(const xmedia_char *json_name, xmedia_char *path, xmedia_char *name)
{
    xmedia_char json_pathname[64];
    xmedia_ulong file_size = 0;
    FILE *fp = NULL;
    cJSON *pObjArr = NULL;
    cJSON *pDataObject = NULL;

    xmedia_char *json_string = NULL;

    snprintf(json_pathname, 20, json_name);
    fp = fopen(json_pathname, "r");
    if (NULL == fp) {
        SAMPLE_PRT("Error opening file\n");
    }

    fseek(fp, 0, SEEK_END);
    file_size = ftell(fp);
    json_string = (char *)malloc((size_t)file_size);
    if (NULL == json_string) {
        SAMPLE_PRT("malloc memory failed!\n");
    }
    rewind(fp);
    fread(json_string, 1, (size_t)file_size, fp);
    fclose(fp);
    pDataObject = cJSON_Parse(json_string);
    if (!pDataObject) {
        free(json_string);
        SAMPLE_PRT("Failed to parse json_string!\n");
    }
    // 获取json数组
    xmedia_char imagepath[256] = { 0 };
    xmedia_u32 arr_size;
    xmedia_u32 i;
    pObjArr = cJSON_GetObjectItem(pDataObject, "input");
    if (cJSON_IsArray(pObjArr)) {
        arr_size = cJSON_GetArraySize(pObjArr);
        for (i = 0; i < arr_size; i++) {
            cJSON *pSubObj = cJSON_GetArrayItem(pObjArr, i);
            if (NULL == pSubObj) {
                SAMPLE_PRT("read json pSubObj is NULL!\n");
                return;
            }
            strncpy(imagepath, cJSON_GetObjectItem(pSubObj, "path")->valuestring, 256);
            imagepath[255] = '\0';

            if (strcmp(imagepath, path) == 0) {
                strncpy(name, cJSON_GetObjectItem(pSubObj, "name")->valuestring, 64);
            }
        }
    }
    cJSON_Delete(pDataObject);
    free(json_string);
}

xmedia_s32 get_json_conf(sample_ai_configs *ai_ex_configs)
{
    xmedia_char *json_pathname = "./model/ai_config.json";
    FILE *fp = XMEDIA_NULL;
    xmedia_char *json_string = XMEDIA_NULL;
    xmedia_u64 file_size = 0;

    fp = fopen(json_pathname, "r");
    if (XMEDIA_NULL == fp) {
        SAMPLE_PRT("\33[31mError open json file! name ai_config.json\33[0m\n");
        return XMEDIA_FAILURE;
    }

    fseek(fp, 0, SEEK_END);
    file_size = ftell(fp);
    json_string = (char *)malloc((size_t)file_size);
    if (XMEDIA_NULL == json_string) {
        SAMPLE_PRT("\33[31mmalloc memory failed!\33[0m\n");
        fclose(fp);
        return XMEDIA_FAILURE;
    }

    rewind(fp);
    fread(json_string, 1, (size_t)file_size, fp);
    fclose(fp);

    cJSON *pDataObject = cJSON_Parse(json_string);
    if (!pDataObject) {
        const char* err_ptr = cJSON_GetErrorPtr();
        SAMPLE_PRT("Error Before : %s\n", err_ptr);
        SAMPLE_PRT("\33[31mFailed to parse json_string!\33[0m\n");
        free(json_string);
        return XMEDIA_FAILURE;
    }
    cJSON *cjson_item;
    cjson_item = cJSON_GetObjectItem(pDataObject, "input");
    if (cjson_item != XMEDIA_NULL && cJSON_IsArray(cjson_item)) {
        xmedia_u32 arr_size = cJSON_GetArraySize(cjson_item);
        if (arr_size != 1) {
            free (json_string);
            return XMEDIA_FAILURE;
        }
        cJSON* cjson_input = cJSON_GetArrayItem(cjson_item, 0);
        cJSON* cjson_input_type = cJSON_GetObjectItem(cjson_input, "type");
        if (cjson_input_type != XMEDIA_NULL) {
            cJSON *cjson_temp;
            if (strcmp(cjson_input_type->valuestring, "sensor") == 0) {
                ai_ex_configs->input_type = SAMPLE_AI_INPUT_TYPE_SENSOR;
            }
            if (strcmp(cjson_input_type->valuestring, "video") == 0) {
                ai_ex_configs->input_type = SAMPLE_AI_INPUT_TYPE_VIDEO;
                cjson_temp = cJSON_GetObjectItem(cjson_input, "path");
                if (cjson_temp != XMEDIA_NULL) {
                    memcpy(ai_ex_configs->input_path, cjson_temp->valuestring, strlen(cjson_temp->valuestring));
                }
            }
            if (strcmp(cjson_input_type->valuestring, "jpg") == 0) {
                memcpy(ai_ex_configs->extension, cjson_input_type->valuestring, strlen(cjson_input_type->valuestring));
                ai_ex_configs->input_type = SAMPLE_AI_INPUT_TYPE_JPEG;
                cjson_temp = cJSON_GetObjectItem(cjson_input, "path_dir");
                if (cjson_temp != XMEDIA_NULL) {
                    memcpy(ai_ex_configs->input_path, cjson_temp->valuestring, strlen(cjson_temp->valuestring));
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "prefix");
                if (cjson_temp != XMEDIA_NULL) {
                    memcpy(ai_ex_configs->prefix, cjson_temp->valuestring, strlen(cjson_temp->valuestring));
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "start_num");
                if (cjson_temp != NULL) {
                    ai_ex_configs->start_num = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "end_num");
                if (cjson_temp != NULL) {
                    ai_ex_configs->end_num = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "pad_width");
                if (cjson_temp != NULL) {
                    ai_ex_configs->padding_width = cjson_temp->valueint;
                }
                SAMPLE_PRT("input_type : %d path_dir : %s\n", ai_ex_configs->input_type,ai_ex_configs->input_path);
            }
            if (strcmp(cjson_input_type->valuestring, "yuv") == 0) {
                memcpy(ai_ex_configs->extension, cjson_input_type->valuestring, strlen(cjson_input_type->valuestring));
                ai_ex_configs->input_type = SAMPLE_AI_INPUT_TYPE_YUV;
                cjson_temp = cJSON_GetObjectItem(cjson_input, "path_dir");
                if (cjson_temp != XMEDIA_NULL) {
                    memcpy(ai_ex_configs->input_path, cjson_temp->valuestring, strlen(cjson_temp->valuestring));
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "prefix");
                if (cjson_temp != XMEDIA_NULL) {
                    memcpy(ai_ex_configs->prefix, cjson_temp->valuestring, strlen(cjson_temp->valuestring));
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "start_num");
                if (cjson_temp != NULL) {
                    ai_ex_configs->start_num = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "end_num");
                if (cjson_temp != NULL) {
                    ai_ex_configs->end_num = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "pad_width");
                if (cjson_temp != NULL) {
                    ai_ex_configs->padding_width = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "image_h");
                if (cjson_temp != NULL) {
                    ai_ex_configs->input_image_h = cjson_temp->valueint;
                }
                cjson_temp = cJSON_GetObjectItem(cjson_input, "image_w");
                if (cjson_temp != NULL) {
                    ai_ex_configs->input_image_w = cjson_temp->valueint;
                }
                if (ai_ex_configs->input_image_h == 0 && ai_ex_configs->input_image_w == 0) {
                    SAMPLE_PRT("error! can't read yuv, because yug w or h is zero\n");
                    free(json_string);
                    return XMEDIA_FAILURE;
                }
                SAMPLE_PRT("input_type : %s path_dir : %s image_h : %d image_w : %d\n",
                       ai_ex_configs->extension, ai_ex_configs->input_path,
                       ai_ex_configs->input_image_h, ai_ex_configs->input_image_w);
            }
        }
    }
    cjson_item = cJSON_GetObjectItem(pDataObject, "output");
    if (cjson_item != XMEDIA_NULL && cJSON_IsArray(cjson_item)) {
        xmedia_u32 arr_size = cJSON_GetArraySize(cjson_item);
        for (xmedia_u32 index = 0 ; index < arr_size; index++) {
            cJSON* cjson_output = cJSON_GetArrayItem(cjson_item, index);
            cJSON* cjson_output_type = cJSON_GetObjectItem(cjson_output, "type");
            if (cjson_output_type != XMEDIA_NULL) {
                SAMPLE_PRT("output_type : %s\t ", cjson_output_type->valuestring);
                cJSON *cjson_temp;
                if (strcmp(cjson_output_type->valuestring, "rtsp") == 0) {
                    ai_ex_configs->output_type |= SAMPLE_AI_OUTPUT_TYPE_RTSP;
                }
                if (strcmp(cjson_output_type->valuestring, "video") == 0) {
                    ai_ex_configs->output_type |= SAMPLE_AI_OUTPUT_TYPE_VIDEO;
                    cjson_temp = cJSON_GetObjectItem(cjson_output, "path");
                    if (cjson_temp != XMEDIA_NULL) {
                        memcpy(ai_ex_configs->output_video_path, cjson_temp->valuestring,
                               strlen(cjson_temp->valuestring));
                    }
                }
                if (strcmp(cjson_output_type->valuestring, "jpg") == 0) {
                    ai_ex_configs->output_type |= SAMPLE_AI_OUTPUT_TYPE_JPEG;
                    cjson_temp = cJSON_GetObjectItem(cjson_output, "path_dir");
                    if (cjson_temp != XMEDIA_NULL) {
                        memcpy(ai_ex_configs->output_jpg_path, cjson_temp->valuestring,
                            strlen(cjson_temp->valuestring));
                    } else {
                        char* output_path = "./";
                        memcpy(ai_ex_configs->output_jpg_path, output_path, strlen(output_path));
                    }
                    SAMPLE_PRT("output_jpg_path : %s\n ", ai_ex_configs->output_jpg_path);
                    if (access(ai_ex_configs->output_jpg_path, F_OK) != 0) {
                        if (mkdir(ai_ex_configs->output_jpg_path, 0777) == -1) {
                            SAMPLE_PRT("Failed to create directory: %s\n", ai_ex_configs->output_jpg_path);
                        }
                    }
                }
            }
        }
    }
    if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "is_enable"))) {
        ai_ex_configs->is_enable = XMEDIA_TRUE;
    } else {
        ai_ex_configs->is_enable = XMEDIA_FALSE;
    }

    if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "lpr_road_enable"))) {
        ai_ex_configs->lpr_road_enable = XMEDIA_TRUE;
    } else {
        ai_ex_configs->lpr_road_enable = XMEDIA_FALSE;
    }

    cjson_item = cJSON_GetObjectItem(pDataObject, "boundary_type");
    if(cjson_item != XMEDIA_NULL) {
         ai_ex_configs->boundary_type = cjson_item->valueint;
    }

    /* json配置开关: true */
    if (ai_ex_configs->is_enable == XMEDIA_TRUE) {
        // cJSON *cjson_item;

        /* 第1个模型 */
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_threshold");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->detect_threshold = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "iou_threshold");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->iou_threshold = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "max_target_num");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->max_target_num = cjson_item->valueint;
        }

        // 分类器
        cjson_item = cJSON_GetObjectItem(pDataObject, "classifier_threshold");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->sample_classifier_thres = (float)cjson_item->valuedouble;
        }

        // byte_tracker_enable
        if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "byte_tracker_enable"))) {
            ai_ex_configs->byte_tracker_enable = XMEDIA_TRUE;
        } else {
            ai_ex_configs->byte_tracker_enable = XMEDIA_FALSE;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "high_score_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->high_score_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "activated_tracker_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->activated_tracker_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "tracked_tracker_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->tracked_tracker_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "unactivated_tracker_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->unactivated_tracker_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "track_age_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->track_age_thres = cjson_item->valueint;
        }

        // motion_detect_enable
        if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "motion_detect_enable"))) {
            ai_ex_configs->motion_detect_enable = XMEDIA_TRUE;
        } else {
            ai_ex_configs->motion_detect_enable = XMEDIA_FALSE;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "motion_detect_fps_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->motion_detect_fps_thres = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "motion_detect_to_motion_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->motion_detect_to_motion_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "motion_detect_to_stillness_thres");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->motion_detect_to_stillness_thres = cjson_item->valuedouble;
        }

        SAMPLE_PRT("=================================================================\n");
        SAMPLE_PRT("json data :\n\tdetect_thd:%.2f, iou_thd:%.2f\n\tmax_target:%d\n\t",
               ai_ex_configs->detect_threshold, ai_ex_configs->iou_threshold, ai_ex_configs->max_target_num);
        SAMPLE_PRT("\tclassifier_thres:%.2f", ai_ex_configs->sample_classifier_thres);
        SAMPLE_PRT("\tbyte_tracker_enable %d, high_score_thres %.2f, activated_tracker_thres:%.2f, tracked_tracker_thres:%.2f, unactivated_tracker_thres:%.2f\n" \
            , ai_ex_configs->byte_tracker_enable, ai_ex_configs->high_score_thres,
            ai_ex_configs->activated_tracker_thres, ai_ex_configs->tracked_tracker_thres,
            ai_ex_configs->unactivated_tracker_thres);
        SAMPLE_PRT("\tmotion_detect_enable %d, motion_detect_to_motion_thres:%.2f, motion_detect_to_stillness_thres:%.2f, "
              "motion_detect_fps_thres:%u\n"\
            , ai_ex_configs->motion_detect_enable, ai_ex_configs->motion_detect_to_motion_thres,
              ai_ex_configs->motion_detect_to_stillness_thres, ai_ex_configs->motion_detect_fps_thres);

        cjson_item = cJSON_GetObjectItem(pDataObject, "keypoint_score");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->keypoint_score = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "clockwise_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->clockwise_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "anticlockwise_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->anticlockwise_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "left_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->left_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "right_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->right_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "upward_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->upward_thres = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "downward_thres");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->downward_thres = cjson_item->valuedouble;
        }
        if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "fr_debug_enable"))) {
            ai_ex_configs->fr_debug_enable = XMEDIA_TRUE;
        } else {
            ai_ex_configs->fr_debug_enable = XMEDIA_FALSE;
        }

        // lpr
        cjson_item = cJSON_GetObjectItem(pDataObject, "max_num");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->max_num = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "min_width");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->min_width = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "min_height");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->min_height = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_point_num");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_point_num = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi_num");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi_num = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "point_num");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->point_num = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "min_matching_times");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->min_matching_times = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "report_threshold");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->report_threshold = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "matching_min_threshold");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->matching_min_threshold = cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "plate_save_time_s");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->plate_save_time_s = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi0");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[0] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi1");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[1] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi2");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[2] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi3");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[3] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi4");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[4] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi5");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[5] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi6");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[6] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi7");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[7] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi8");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[8] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi9");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[9] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi10");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[10] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "detect_roi11");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->detect_roi[11] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi0");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[0] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi1");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[1] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi2");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[2] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi3");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[3] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi4");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[4] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi5");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[5] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi6");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[6] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi7");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[7] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi8");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[8] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi9");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[9] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi10");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[10] = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "trigger_roi11");
        if(cjson_item != XMEDIA_NULL) {
            ai_ex_configs->trigger_roi[11] = (float)cjson_item->valuedouble;
        }

        cjson_item = cJSON_GetObjectItem(pDataObject, "focal_length_px");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->focal_length_px = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "head_width_cm");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->head_width_cm = cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "palm_width_cm");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->palm_width_cm = cjson_item->valueint;
        }
        // deepsort
        if (cJSON_IsTrue(cJSON_GetObjectItem(pDataObject, "deepsort_enable"))) {
            ai_ex_configs->deepsort_enable = XMEDIA_TRUE;
        } else {
            ai_ex_configs->deepsort_enable = XMEDIA_FALSE;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "max_feature_distance");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->max_feature_distance = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "min_feature_distance");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->min_feature_distance = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "max_iou_distance");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->max_iou_distance = (float)cjson_item->valuedouble;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "iou2feature");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->iou2feature= cjson_item->valueint;
        }
        cjson_item = cJSON_GetObjectItem(pDataObject, "deepsort_max_age");
        if(cjson_item != XMEDIA_NULL) {
             ai_ex_configs->max_age= cjson_item->valueint;
        }
    }
    cJSON_Delete(pDataObject);
    free(json_string);
    return XMEDIA_SUCCESS;
}


#ifdef USE_OSD
rect_size sample_ivp_caculate_font_size(font_size_e font_size)
{
    xmedia_s32 asc_width = 0;
    xmedia_s32 asc_height = 0;

    rect_size font;

    switch(font_size) {
        case FONT_SIZE_16:
            asc_width = 8;
            asc_height = 16;
            break;

        case FONT_SIZE_20:
            asc_width = 10;
            asc_height = 20;
            break;

        case FONT_SIZE_24:
            asc_width = 12;
            asc_height = 24;
            break;

        case FONT_SIZE_32:
            asc_width = 16;
            asc_height = 32;
            break;

        case FONT_SIZE_40:
            asc_width = 20;
            asc_height = 40;
            break;

        case FONT_SIZE_48:
            asc_width = 24;
            asc_height = 48;
            break;

        case FONT_SIZE_56:
            asc_width = 28;
            asc_height = 56;
            break;

        default:
            SAMPLE_PRT("not support this font size: %d\n", font_size);
            asc_width = 0;
            asc_height = 0;
    }

    font.width = asc_width;
    font.height = asc_height;

    return font;
}

xmedia_s32 sample_construct_string_bitmap(xmedia_char* string_content, xmedia_s32 string_len,
    font_size_e font_type, BITMAP_S* bit_map)
{
    canvas_t *canvas_context = XMEDIA_NULL;
    rect_size font_rect_size;
    xmedia_u64 vgs_osd_phy_addr = 0;

    font_rect_size = sample_ivp_caculate_font_size(font_type);
    if ((font_rect_size.height == 0) || (font_rect_size.width == 0) || (string_len == 0)) {
        SAMPLE_PRT("Invalid font size, error! %d-%d|%d\n", font_rect_size.height,font_rect_size.width,string_len);
        return XMEDIA_FAILURE;
    }

    if (bit_map == XMEDIA_NULL) {
        SAMPLE_PRT("bit_map can not be NULL, error \n");
        return XMEDIA_FAILURE;
    }

    canvas_context = canvas_init(font_rect_size.width * string_len, font_rect_size.height);
    if (canvas_context == XMEDIA_NULL) {
        SAMPLE_PRT("No free canvas, error! \n");
        return XMEDIA_FAILURE;
    }

    canvas_clear(canvas_context);
    // string must be end with 0;
    canvas_fill_text(canvas_context, 0, 0, string_content, font_type,
                     TEXT_STYLE_FOREGROUND_WHRITE | TEXT_STYLE_BACKGROUND_BLACK);

    bit_map->u32Width = canvas_context->width;
    bit_map->u32Height = canvas_context->height;
    bit_map->pData = canvas_context->pixels;
    bit_map->enPixelFormat = XMEDIA_VIDEO_PIXEL_FMT_ARGB_8888;

    vgs_osd_phy_addr = xmedia_mmz_alloc(XMEDIA_NULL, "osd_buf", canvas_context->width * canvas_context->height * 4);
    if (0 == vgs_osd_phy_addr) {
        SAMPLE_PRT("xmedia_mmz_alloc %d failed with!\n", bit_map->u32Height*bit_map->u32Width*4);
        canvas_deinit(canvas_context);
        return XMEDIA_FAILURE;
    }

    xmedia_void *vgs_osd_vir_addr =
        xmedia_mmz_map(vgs_osd_phy_addr, canvas_context->width * canvas_context->height * 4, XMEDIA_FALSE);
    if (vgs_osd_vir_addr == 0) {
        SAMPLE_PRT("xmedia_mmz_map failed\n");
        canvas_deinit(canvas_context);
        return XMEDIA_FAILURE;
    }

    memcpy(vgs_osd_vir_addr, bit_map->pData, canvas_context->width * canvas_context->height * 4);
    xmedia_mmz_unmap(vgs_osd_vir_addr);

    bit_map->pData = CONVERT_TO_32BIT_ADDR(vgs_osd_phy_addr);

    canvas_deinit(canvas_context);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_disconstruct_string_bitmap(BITMAP_S *bitmap_ptr)
{
    xmedia_u64 vgs_osd_phy_addr = 0;

    vgs_osd_phy_addr = CONVERT_TO_64BIT_ADDR(bitmap_ptr->pData);
    xmedia_mmz_free(vgs_osd_phy_addr);

    memset(bitmap_ptr, 0, sizeof(BITMAP_S));

    return XMEDIA_SUCCESS;
}

xmedia_s32 utf8_to_gbk(xmedia_char *utf8_string, xmedia_char *gbk_string)
{
    if (strlen(utf8_string) < 3) {
      return XMEDIA_FAILURE;
    }

    if (strncmp(utf8_string, "粤", 3) == 0) {
      memcpy(gbk_string, "\xD4\xC1",2);
    } else if (strncmp(utf8_string, "桂", 3) == 0) {
      memcpy(gbk_string, "\xB9\xF0",2);
    } else if (strncmp(utf8_string, "贵", 3) == 0) {
      memcpy(gbk_string, "\xB9\xF3",2);
    } else if (strncmp(utf8_string, "冀", 3) == 0) {
      memcpy(gbk_string, "\xBC\xBD",2);
    } else if (strncmp(utf8_string, "吉", 3) == 0) {
      memcpy(gbk_string, "\xBC\xAA",2);
    } else if (strncmp(utf8_string, "京", 3) == 0) {
      memcpy(gbk_string, "\xBE\xA9",2);
    } else if (strncmp(utf8_string, "吉", 3) == 0) {
      memcpy(gbk_string, "\xC7\xED",2);
    } else if (strncmp(utf8_string, "陕", 3) == 0) {
      memcpy(gbk_string, "\xC9\xC2",2);
    } else if (strncmp(utf8_string, "苏", 3) == 0) {
      memcpy(gbk_string, "\xCB\xD5",2);
    } else if (strncmp(utf8_string, "湘", 3) == 0) {
      memcpy(gbk_string, "\xCF\xE6",2);
    } else if (strncmp(utf8_string, "渝", 3) == 0) {
      memcpy(gbk_string, "\xD3\xE5",2);
    } else if (strncmp(utf8_string, "豫", 3) == 0) {
      memcpy(gbk_string, "\xD4\xA5",2);
    } else if (strncmp(utf8_string, "藏", 3) == 0) {
      memcpy(gbk_string, "\xB2\xD4",2);
    } else if (strncmp(utf8_string, "川", 3) == 0) {
      memcpy(gbk_string, "\xB4\xA8",2);
    } else if (strncmp(utf8_string, "鄂", 3) == 0) {
      memcpy(gbk_string, "\xB6\xF5",2);
    } else if (strncmp(utf8_string, "甘", 3) == 0) {
      memcpy(gbk_string, "\xB8\xCA",2);
    } else if (strncmp(utf8_string, "赣", 3) == 0) {
      memcpy(gbk_string, "\xB8\xD3",2);
    } else if (strncmp(utf8_string, "黑", 3) == 0) {
      memcpy(gbk_string, "\xBA\xDA",2);
    } else if (strncmp(utf8_string, "沪", 3) == 0) {
      memcpy(gbk_string, "\xBB\xA6",2);
    } else if (strncmp(utf8_string, "津", 3) == 0) {
      memcpy(gbk_string, "\xBD\xF2",2);
    } else if (strncmp(utf8_string, "晋", 3) == 0) {
      memcpy(gbk_string, "\xBD\xFA",2);
    } else if (strncmp(utf8_string, "鲁", 3) == 0) {
      memcpy(gbk_string, "\xC2\xB3",2);
    } else if (strncmp(utf8_string, "蒙", 3) == 0) {
      memcpy(gbk_string, "\xC3\xC9",2);
    } else if (strncmp(utf8_string, "闽", 3) == 0) {
      memcpy(gbk_string, "\xC3\xF6",2);
    } else if (strncmp(utf8_string, "宁", 3) == 0) {
      memcpy(gbk_string, "\xC4\xFE",2);
    } else if (strncmp(utf8_string, "青", 3) == 0) {
      memcpy(gbk_string, "\xC7\xE0",2);
    } else if (strncmp(utf8_string, "挂", 3) == 0) {
      memcpy(gbk_string, "\xB9\xD2",2);
    } else if (strncmp(utf8_string, "皖", 3) == 0) {
      memcpy(gbk_string, "\xCD\xEE",2);
    } else if (strncmp(utf8_string, "新", 3) == 0) {
      memcpy(gbk_string, "\xD0\xC2",2);
    } else if (strncmp(utf8_string, "云", 3) == 0) {
      memcpy(gbk_string, "\xD4\xC6",2);
    } else if (strncmp(utf8_string, "浙", 3) == 0) {
      memcpy(gbk_string, "\xD5\xE3",2);
    } else if (strncmp(utf8_string, "辽", 3) == 0) {
      memcpy(gbk_string, "\xC1\xC9",2);
    } else if (strncmp(utf8_string, "学", 3) == 0) {
      memcpy(gbk_string, "\xD1\xA7",2);
    } else if (strncmp(utf8_string, "警", 3) == 0) {
      memcpy(gbk_string, "\xBE\xAF",2);
    } else if (strncmp(utf8_string, "领", 3) == 0) {
      memcpy(gbk_string, "\xC1\xEC",2);
    } else if (strncmp(utf8_string, "使", 3) == 0) {
      memcpy(gbk_string, "\xCA\xB9",2);
    } else if (strncmp(utf8_string, "港", 3) == 0) {
      memcpy(gbk_string, "\xB8\xD8",2);
    } else if (strncmp(utf8_string, "澳", 3) == 0) {
      memcpy(gbk_string, "\xB0\xC4",2);
    } else {
      memcpy(gbk_string, "\xCE\xDE",2); // 无
    }

    return XMEDIA_SUCCESS;
}

// 打印跟踪信息
xmedia_s32 sample_target_draw(xmedia_video_frame_info *frame_info, xmedia_s32 s32x, xmedia_s32 s32y,
    font_size_e font_size, xmedia_char *format_untile_line)
{
    xmedia_s32 ret;
    VGS_HANDLE handle = -1;
    xmedia_char str_array[512];
    rect_size font_rect_size;
    xmedia_vgs_osd_attr osd_attr = {0};
    xmedia_vgs_frame_info task_info = {0};

    ret = xmedia_vgs_init();
    if(ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("xmedia_vgs_init failed !\n");
        return ret;
    }

    memcpy(&task_info.img_in, frame_info, sizeof(xmedia_video_frame_info));
    memcpy(&task_info.img_out, frame_info, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_create_job(&handle);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("sample_ivp_osd_info_t xmedia_vgs_create_job failed %#x!\n", ret);
        xmedia_vgs_cancel_job(handle);
        handle = -1;
        return XMEDIA_FAILURE;
    }

    font_rect_size = sample_ivp_caculate_font_size(font_size);
    if((font_rect_size.height == 0)||(font_rect_size.width == 0)) {
        return XMEDIA_FAILURE;
    }

    memset(str_array, 0, sizeof(str_array));
    memcpy(str_array, format_untile_line, 512);
    ret = sample_construct_string_bitmap(str_array, strlen(str_array), font_size, &g_bitmap);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("string_bitmap failed \n");
        xmedia_vgs_cancel_job(handle);
        handle = -1;
        return XMEDIA_FAILURE;
    }

    osd_attr.osd_rect.y = s32y - 20;
    if (osd_attr.osd_rect.y <= 2) {
        osd_attr.osd_rect.y = s32y;
    }
    osd_attr.osd_rect.y = (osd_attr.osd_rect.y+1)/2*2;
    osd_attr.osd_rect.x = s32x;
    osd_attr.osd_rect.x = (osd_attr.osd_rect.x+1)/2*2;

    osd_attr.osd_rect.width = g_bitmap.u32Width;
    osd_attr.osd_rect.height = g_bitmap.u32Height;
    osd_attr.pixel_fmt = g_bitmap.enPixelFormat;
    osd_attr.alpha0 = 0;
    osd_attr.alpha1 = 0xff;
    osd_attr.is_osd_revert = XMEDIA_FALSE;
    osd_attr.stride = g_bitmap.u32Width*4;
    osd_attr.phys_addr = CONVERT_TO_64BIT_ADDR(g_bitmap.pData);

    ret = xmedia_vgs_add_task_osd(handle, &task_info, &osd_attr, 1);
    if(ret != XMEDIA_SUCCESS) {
        xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia_vgs_wait_job failed!\n");
    }

     ret = xmedia_vgs_submit_job(handle);
    if(ret != XMEDIA_SUCCESS) {
        xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia_vgs_submit_job failed!\n");
    }

    ret = xmedia_vgs_wait_job(handle, 2000);
    if(ret != XMEDIA_SUCCESS) {
        xmedia_vgs_cancel_job(handle);
        SAMPLE_PRT("xmedia_vgs_wait_job failed!\n");
    }

    sample_disconstruct_string_bitmap(&g_bitmap);

    return XMEDIA_SUCCESS;
}
#endif

xmedia_s32 video_decode_init(xmedia_char* path, struct video_decoder* decoder,
                            sample_ai_configs *ai_ex_configs, xmedia_u32 h, xmedia_u32 w)
{

    // const AVCodec *codec = NULL;
    // struct SwsContext *sws_ctx = NULL;
    // Open input file
    // AVFormatContext *format_ctx = NULL;
    // AVFormatContext *format_ctx = avformat_alloc_context();
    decoder->format_ctx = avformat_alloc_context();
    if (!decoder->format_ctx) {
        fprintf(stderr, "Failed to allocate format context\n");
        return XMEDIA_FAILURE;
    }

    if (avformat_open_input(&decoder->format_ctx, path, NULL, NULL) != 0) {
        fprintf(stderr, "Cannot open input file: %s\n", path);
        return XMEDIA_FAILURE;
    }

    // Retrieve stream information
    if (avformat_find_stream_info(decoder->format_ctx, NULL) < 0) {
        fprintf(stderr, "Cannot find stream information\n");
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }

    // Find the first video stream
    av_dump_format(decoder->format_ctx, 0, path, 0);
    decoder->video_stream_index = -1;
    for (int i = 0; i < decoder->format_ctx->nb_streams; i++) {
        if (decoder->format_ctx->streams[i]->codecpar->codec_type ==AVMEDIA_TYPE_VIDEO) {
            decoder->video_stream_index = i;
            break;
        }
    }
    if (decoder->video_stream_index == -1) {
        fprintf(stderr, "No video stream found\n");
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }
    
    // Find the decoder for the video stream
    decoder->codec =
        avcodec_find_decoder(decoder->format_ctx->streams[decoder->video_stream_index]->codecpar->codec_id);
    if (!decoder->codec) {
        fprintf(stderr, "Unsupported codec\n");
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }
    // Allocate codec context
    // AVCodecContext *codec_ctx = avcodec_alloc_context3(codec);
    decoder->codec_ctx = avcodec_alloc_context3(decoder->codec);
    if (!decoder->codec_ctx) {
        fprintf(stderr, "Failed to allocate codec context\n");
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }

    // Copy codec parameters from input stream to codec context
    if (avcodec_parameters_to_context(
            decoder->codec_ctx, decoder->format_ctx->streams[decoder->video_stream_index]->codecpar) < 0) {
        fprintf(stderr, "Failed to copy codec parameters to context\n");
        avcodec_free_context(&decoder->codec_ctx);
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }
    // Open codec
    if (avcodec_open2(decoder->codec_ctx, decoder->codec, NULL) < 0) {
        fprintf(stderr, "Failed to open codec\n");
        avcodec_free_context(&decoder->codec_ctx);
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }

    // Allocate video frame
    decoder->frame = av_frame_alloc();
    if (!decoder->frame) {
        fprintf(stderr, "Failed to allocate video frame\n");
        avcodec_free_context(&decoder->codec_ctx);
        avformat_close_input(&decoder->format_ctx);
        return XMEDIA_FAILURE;
    }

    decoder->frame_nv21 = av_frame_alloc();
    if (!decoder->frame_nv21) {
        fprintf(stderr, "Failed to allocate video frame_nv21\n");
        return XMEDIA_FAILURE;
    }

    // Initialize packet
    decoder->packet = av_packet_alloc();
    if (!decoder->packet) {
        fprintf(stderr, "Failed to allocate packet\n");
        return XMEDIA_FAILURE; // or handle the error appropriately
    }

    xmedia_s32 numBytes =
        av_image_get_buffer_size(AV_PIX_FMT_NV21, w, h, 1);
    //uint8_t *buffer = (uint8_t *)av_malloc(numBytes * sizeof(uint8_t));
    decoder->buffer = (uint8_t *)av_malloc(numBytes * sizeof(uint8_t));

    // Assign appropriate parts of buffer to image planes in frame_nv21
    av_image_fill_arrays(decoder->frame_nv21->data, decoder->frame_nv21->linesize, decoder->buffer,
                         AV_PIX_FMT_NV21, w, h, 1);

    decoder->sws_context = sws_getContext(
        decoder->codec_ctx->width, decoder->codec_ctx->height, decoder->codec_ctx->pix_fmt, w,
        h, AV_PIX_FMT_NV21, SWS_BICUBIC, NULL, NULL, NULL);
    if (!decoder->sws_context) {
        fprintf(stderr, "Error creating SwsContext\n");
        return XMEDIA_FAILURE;
    }

    if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_AGE ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GENDER ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_MASK ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GLASSES ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_LPR ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_UAV_HOVER ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_DMS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_ADAS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
        decoder->frame_nv21_big = av_frame_alloc();
        if (!decoder->frame_nv21_big) {
            fprintf(stderr, "Failed to allocate video frame_nv21\n");
            return XMEDIA_FAILURE;
        }
        xmedia_s32 width_big = 1920;
        xmedia_s32 height_big = 1080;

        xmedia_s32 numBytes_big =
            av_image_get_buffer_size(AV_PIX_FMT_NV21, width_big, height_big, 1);
        //uint8_t *buffer = (uint8_t *)av_malloc(numBytes * sizeof(uint8_t));
        decoder->buffer_big = (uint8_t *)av_malloc(numBytes_big * sizeof(uint8_t));

        // Assign appropriate parts of buffer to image planes in frame_nv21
        av_image_fill_arrays(decoder->frame_nv21_big->data, decoder->frame_nv21_big->linesize, decoder->buffer_big,
                             AV_PIX_FMT_NV21, width_big, height_big, 1);

        decoder->sws_context_big = sws_getContext(
            decoder->codec_ctx->width, decoder->codec_ctx->height, decoder->codec_ctx->pix_fmt, width_big,
            height_big, AV_PIX_FMT_NV21, SWS_BICUBIC, NULL, NULL, NULL);
        if (!decoder->sws_context) {
            fprintf(stderr, "Error creating SwsContext\n");
            return XMEDIA_FAILURE;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 video_decoder_process(xmedia_u8* data,xmedia_u8* data_big, struct video_decoder* decoder,
    sample_ai_configs *ai_ex_configs, xmedia_bool *svp_start_flag, xmedia_u32 h, xmedia_u32 w)
{
    static xmedia_s32 frame_count = 0;

    if (av_read_frame(decoder->format_ctx, decoder->packet) >= 0) {
        if (decoder->packet->stream_index == decoder->video_stream_index) {
            xmedia_s32 ret = avcodec_send_packet(decoder->codec_ctx, decoder->packet);
            if (ret < 0) {
                fprintf(stderr, "Error sending a packet for decoding\n");
                return XMEDIA_FAILURE;
            }

            if (ret >= 0) {
                ret = avcodec_receive_frame(decoder->codec_ctx, decoder->frame);
                if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
                {
                    if (ret == AVERROR(EAGAIN))  {
                        printf("ret averror eagain\n");
                    }
                    if (ret == AVERROR_EOF)  {
                        printf("ret averror eof\n");
                    }
                    return XMEDIA_FAILURE;
                }
                else if (ret < 0) {
                    fprintf(stderr, "Error during decoding\n");
                    return XMEDIA_FAILURE;
                }

                sws_scale(decoder->sws_context,
                          (const unsigned char *const *)decoder->frame->data,
                          decoder->frame->linesize, 0, decoder->codec_ctx->height,
                          decoder->frame_nv21->data, decoder->frame_nv21->linesize);

                frame_count++;
                printf("frame_count :%d\n", frame_count);
                memcpy((void *)data, decoder->frame_nv21->data[0], h * w);
                memcpy((void *)data + h * w, decoder->frame_nv21->data[1],
                       h * w / 2);

               if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_AGE ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GENDER ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_MASK ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GLASSES ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_LPR ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_UAV_HOVER ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_DMS ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_ADAS ||
                    ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS) {
                    sws_scale(decoder->sws_context_big,
                              (const unsigned char *const *)decoder->frame->data,
                                decoder->frame->linesize, 0, decoder->codec_ctx->height,
                                decoder->frame_nv21_big->data,decoder->frame_nv21_big->linesize);
                    memcpy((void *)data_big, decoder->frame_nv21_big->data[0],1080 * 1920);
                    memcpy((void *)data_big + 1080 * 1920,decoder->frame_nv21_big->data[1], 1080 * 1920 / 2);
                }

            }
        }
        av_packet_unref(decoder->packet);
    } else {
      *svp_start_flag = XMEDIA_FALSE;
      SAMPLE_PRT("the video has decoder end\n");
    }
    av_packet_unref(decoder->packet);
    return XMEDIA_SUCCESS;
}


static xmedia_s32 sample_svp_vgs_resize(const xmedia_video_frame_info *input_frame,
	xmedia_video_frame_info *output_frame)
{
    xmedia_s32 ret;
    xmedia_s32 vgs_handle;
    xmedia_vgs_frame_info vgs_task;

    memset(&vgs_task, 0, sizeof(vgs_task));

    ret = xmedia_vgs_create_job(&vgs_handle);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("XMEDIA_API_VGS_BeginJob failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    memcpy(&vgs_task.img_in, input_frame, sizeof(xmedia_video_frame_info));
    memcpy(&vgs_task.img_out, output_frame, sizeof(xmedia_video_frame_info));

    ret = xmedia_vgs_add_task_scale(vgs_handle, &vgs_task, XMEDIA_VIDEO_SCALE_MODE_NORMAL);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(vgs_handle);
        SAMPLE_PRT("XMEDIA_API_VGS_AddScaleTask failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_submit_job(vgs_handle);
    if (XMEDIA_SUCCESS != ret) {
        (xmedia_void)xmedia_vgs_cancel_job(vgs_handle);
        SAMPLE_PRT("vgs submit failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_vgs_wait_job(vgs_handle, 2000);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("vgs wait job failed %#x!\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_svp_img_transfer(const svp_cv_image *img, xmedia_video_frame_info *frame_info,
    xmedia_u64 phy_addr,xmedia_void *vir_addr)
{
    xmedia_u32 stride;

    memset(frame_info, 0, sizeof(xmedia_video_frame_info));

    frame_info->frame.width = img->width;
    frame_info->frame.height = img->hight;
    frame_info->frame.pixel_fmt = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;

    stride = (img->width + 15) / 16 * 16;

    frame_info->frame.stride.y_stride = stride;
    frame_info->frame.stride.c_stride= stride;

    frame_info->frame.addr.y_phy_addr = phy_addr;
    frame_info->frame.addr.c_phy_addr = phy_addr + stride * img->hight;

    return;
}

xmedia_s32 sample_svp_img_resize(const svp_cv_image *input_img, svp_cv_image *output_img) 
{
    xmedia_s32 i;
    xmedia_s32 ret;
    xmedia_u32 stride;
    xmedia_u32 input_len;
    xmedia_u32 output_len;
    xmedia_u64 input_phyaddr;
    xmedia_u64 output_phyaddr;
    xmedia_void *input_viraddr;
    xmedia_void *output_viraddr;
    xmedia_video_frame_info input_frame;
    xmedia_video_frame_info output_frame;

    if ((XMEDIA_NULL == input_img) || (XMEDIA_NULL == output_img)) {
        SAMPLE_PRT("input or output is NULL!\n");
        return XMEDIA_FAILURE;
    }

    stride = (input_img->width + 15) / 16 * 16;
    input_len = stride * input_img->hight * 3 / 2;
    input_phyaddr = xmedia_mmz_alloc(XMEDIA_NULL, "svp_input_img",input_len);
    if(0 == input_phyaddr){
        printf("xmedia_mmz_alloc failed !\n");
        return XMEDIA_FAILURE;
    }
    input_viraddr = (xmedia_void *)xmedia_mmz_map(input_phyaddr,input_len,XMEDIA_FALSE);
    if(input_viraddr == XMEDIA_NULL){
        printf("xmedia_mmz_map failed !\n");
        return XMEDIA_FAILURE;
    }

    if (input_img->width < stride) {
        xmedia_s32 y_line_start = 0;
        xmedia_s32 uv_line_start = stride * input_img->hight;
        xmedia_s32 y_index = 0;
        xmedia_s32 uv_index = 0;

        for (i = 0; i < input_img->hight; i++) {
            memcpy((xmedia_char *)input_viraddr + y_line_start, input_img->img_buffer[0] + y_index, input_img->width);
            y_line_start += stride;
            y_index += input_img->width;

            if (0 == (i & 1)) {
                memcpy((xmedia_char *)input_viraddr + uv_line_start,input_img->img_buffer[1] + uv_index,
                        input_img->width);
                uv_line_start += stride;
                uv_index += input_img->width;
            }
        }
    } else {
        memcpy((xmedia_char *)input_viraddr, input_img->img_buffer[0], input_img->width * input_img->hight);
        memcpy((xmedia_char *)input_viraddr + input_img->width * input_img->hight, input_img->img_buffer[1],
               input_img->width * input_img->hight / 2);
    }

    sample_svp_img_transfer(input_img, &input_frame, input_phyaddr, input_viraddr);

    output_len = output_img->width * output_img->hight * 3 / 2;
    output_phyaddr = xmedia_mmz_alloc(XMEDIA_NULL, "svp_output_img",output_len);
    if(0 == output_phyaddr){
        printf("xmedia_mmz_alloc failed !\n");
        return XMEDIA_FAILURE;
    }
    output_viraddr = (xmedia_void *)xmedia_mmz_map(output_phyaddr,output_len,XMEDIA_FALSE);
    if(output_viraddr == XMEDIA_NULL){
        printf("xmedia_mmz_map failed !\n");
        return XMEDIA_FAILURE;
    }

    sample_svp_img_transfer(output_img, &output_frame, output_phyaddr, output_viraddr);

    ret = sample_svp_vgs_resize(&input_frame, &output_frame);
    if (XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("svp_vgs_resize failed!\n");
        xmedia_mmz_unmap(input_viraddr);
        xmedia_mmz_unmap(output_viraddr);
        xmedia_mmz_free(input_phyaddr);
        xmedia_mmz_free(output_phyaddr);
        return XMEDIA_FAILURE;
    }

    memcpy(output_img->img_buffer[0], (xmedia_char *)output_viraddr, output_img->width * output_img->hight);
    memcpy(output_img->img_buffer[1], (xmedia_char *)output_viraddr + output_img->width * output_img->hight,
           output_img->width * output_img->hight / 2);
    xmedia_mmz_unmap(input_viraddr);
    xmedia_mmz_unmap(output_viraddr);
    xmedia_mmz_free(input_phyaddr);
    xmedia_mmz_free(output_phyaddr);

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_yuv_resize(uint8_t *data, xmedia_u32 input_width,xmedia_u32 input_height,
    uint8_t *data_small_out, uint8_t *data_big_out, sample_ai_configs *ai_ex_configs)
{
    svp_cv_image input_img, output_small_img, output_big_img;
    xmedia_s32 ret;

    input_img.width = input_width;
    input_img.hight = input_height;
    input_img.img_buffer[0] = (xmedia_char *)data;
    input_img.img_buffer[1] =
        (xmedia_char *)data + input_img.width * input_img.hight;
    output_small_img.width = 640;
    output_small_img.hight = 360;
    output_small_img.img_buffer[0] = (xmedia_char *)data_small_out;
    output_small_img.img_buffer[1] =
        (xmedia_char *)data_small_out +
        output_small_img.width * output_small_img.hight;
    ret = sample_svp_img_resize(&input_img, &output_small_img);
    if (XMEDIA_SUCCESS != ret) {
        printf("sample_svp_img_resize failed! ret : %x\n", ret);
        return ret;
    }

    if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_AGE ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GENDER ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_MASK ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GLASSES ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_LPR ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_UAV_HOVER ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_DMS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_ADAS ||
        ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_SQ_ADAS
    ) {
        output_big_img.width = 1920;
        output_big_img.hight = 1080;
        output_big_img.img_buffer[0] = (xmedia_char *)data_big_out;
        output_big_img.img_buffer[1] = (xmedia_char *)data_big_out +
                                       output_big_img.width * output_big_img.hight;
        ret = sample_svp_img_resize(&input_img, &output_big_img);
        if (XMEDIA_SUCCESS != ret) {
            printf("xmedia_api_cv_resize failed! ret : %d\n", ret);
            return ret;
        }
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_decode(AVCodecContext *codec_context, AVFrame *frame, AVFrame *frame_yuv,
    AVFrame *frame_yuv_big,AVPacket *packet,struct SwsContext *sws_context,
    struct SwsContext *sws_context_big, uint8_t *data, uint8_t *data_big, sample_ai_configs *ai_ex_configs,
    xmedia_u32 h, xmedia_u32 w)
{
    int ret = avcodec_send_packet(codec_context, packet);
    if (ret < 0) {
        fprintf(stderr, "Error sending packet for decoding\n");
        return XMEDIA_FAILURE;
    }

    while (ret >= 0) {
        ret = avcodec_receive_frame(codec_context, frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
            break;
        else if (ret < 0) {
            fprintf(stderr, "Error during decoding\n");
            return XMEDIA_FAILURE;
        }
        fflush(stdout);

        sws_scale(sws_context,
                (const unsigned char *const *)frame->data,
                frame->linesize, 0, codec_context->height,
                frame_yuv->data, frame_yuv->linesize);

        memcpy((void *)data, frame_yuv->data[0], h * w);
        memcpy((void *)data + h * w, frame_yuv->data[1], h * w / 2);

        if (ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_RECOGNITION ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_AGE ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GENDER ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_MASK ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_GLASSES ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_FACE_ATTRIBUTE ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_LPR ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_VEHICLE_RECOGNITION ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_GESTURE_RECOGNITION ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_UAV_HOVER ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_DMS ||
            ai_ex_configs->detect_type == SAMPLE_SVP_ALG_TYPE_ADAS) {
            sws_scale(sws_context_big,
                    (const unsigned char *const *)frame->data,
                    frame->linesize, 0, codec_context->height,
                    frame_yuv_big->data, frame_yuv_big->linesize);
            memcpy((void *)data_big, frame_yuv_big->data[0],
                    1920 * 1080);
            memcpy((void *)data_big + 1920 * 1080,
                    frame_yuv_big->data[1], 1920 * 1080 / 2);

        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 jpeg_to_yuv_mt(const xmedia_char *input_filename, uint8_t *data,
    uint8_t *data_big, sample_ai_configs *ai_ex_configs, xmedia_u32 h, xmedia_u32 w)
{

    uint8_t  in_buf[INBUF_SIZE + AV_INPUT_BUFFER_PADDING_SIZE];
    xmedia_s32 eof;
    size_t   data_size;
    xmedia_s32    ret;
    uint8_t  *data_buf;
    AVFormatContext *format_context = avformat_alloc_context();
    if (!format_context) {
        fprintf(stderr, "Error allocating format context\n");
        return XMEDIA_FAILURE;
    }

    if (avformat_open_input(&format_context, input_filename, NULL, NULL) != 0) {
        fprintf(stderr, "Error opening input file\n");
        return XMEDIA_FAILURE;
    }

    if (avformat_find_stream_info(format_context, NULL) < 0) {
        fprintf(stderr, "Error finding stream information\n");
        return XMEDIA_FAILURE;
    }

    const AVCodec *codec = NULL;
    xmedia_s32 stream_index = av_find_best_stream(format_context, AVMEDIA_TYPE_VIDEO,
                                           -1, -1, (const AVCodec **)&codec, 0);
    av_dump_format(format_context, 0, input_filename, 0);
    codec = avcodec_find_decoder(format_context->streams[0]->codecpar->codec_id);

    if (stream_index < 0) {
        fprintf(stderr, "Error finding video stream\n");
        return XMEDIA_FAILURE;
    }
    AVCodecParserContext *parser = av_parser_init(codec->id);
    if (!parser) {
        fprintf(stderr, "Error av_parser_init\n");
    }

    AVCodecContext *codec_context = avcodec_alloc_context3(codec);
    if (!codec_context) {
        fprintf(stderr, "Error allocating codec context\n");
    }

    if (avcodec_parameters_to_context(
            codec_context, format_context->streams[stream_index]->codecpar) <
        0) {
        fprintf(stderr, "Error setting codec parameters\n");
        return XMEDIA_FAILURE;
    }

    if (avcodec_open2(codec_context, codec, NULL) < 0) {
        fprintf(stderr, "Error opening codec\n");
        return XMEDIA_FAILURE;
    }

    FILE* jpeg_fp = fopen(input_filename, "rb");
    if (!jpeg_fp) {
        fprintf(stderr, "fopen jpeg_file failed\n");
    }
    fseek(jpeg_fp, 0, SEEK_END);
    fseek(jpeg_fp, 0, SEEK_SET);

    AVPacket *packet = av_packet_alloc();
    if(!packet){
        fprintf(stderr, "Error av_packet_alloc\n");
        return XMEDIA_FAILURE;
    //    goto FREE_CODEC;
    }
    av_new_packet(packet, 4096 * 14);
    packet->data = NULL;
    packet->size = 0;

    AVFrame *frame = av_frame_alloc();
    AVFrame *frame_yuv = av_frame_alloc();
    if (frame == NULL || frame_yuv == NULL) {
        fprintf(stderr, "Error allocating frame\n");
        return XMEDIA_FAILURE;
    }

    AVFrame *frame_yuv_big = av_frame_alloc();
    if (!frame_yuv_big) {
        fprintf(stderr, "Error allocating YUV frame\n");
        return XMEDIA_FAILURE;
    }

    xmedia_s32 num_bytes = av_image_get_buffer_size(AV_PIX_FMT_NV21, w, h, 1);
    uint8_t *buffer = (uint8_t *)av_malloc(num_bytes * sizeof(uint8_t));
    av_image_fill_arrays(frame_yuv->data, frame_yuv->linesize, buffer,
                         AV_PIX_FMT_NV21, w, h, 1);

    struct SwsContext *sws_context = sws_getContext(
        codec_context->width, codec_context->height, codec_context->pix_fmt,
        w, h, AV_PIX_FMT_NV21, SWS_BILINEAR, NULL, NULL, NULL);
    if (!sws_context) {
        fprintf(stderr, "Error creating SwsContext\n");
        return XMEDIA_FAILURE;
    }

    xmedia_s32 width_big = 1920, height_big = 1080;

    xmedia_s32 numBytes_big =
        av_image_get_buffer_size(AV_PIX_FMT_NV21, width_big, height_big, 1);
    uint8_t *buffer_big = (uint8_t *)av_malloc(numBytes_big * sizeof(uint8_t));

    // Assign appropriate parts of buffer to image planes in frame_nv21
    av_image_fill_arrays(frame_yuv_big->data, frame_yuv_big->linesize,
                         buffer_big, AV_PIX_FMT_NV21, width_big, height_big, 1);

    struct SwsContext *sws_context_big = sws_getContext(
        codec_context->width, codec_context->height, codec_context->pix_fmt,
        width_big, height_big, AV_PIX_FMT_NV21, SWS_BICUBIC, NULL, NULL, NULL);
    if (!sws_context_big) {
        fprintf(stderr, "Error creating SwsContext_big\n");
        return XMEDIA_FAILURE;
    }

    do {
        // read raw data from the input file
        data_size = fread(in_buf, 1, INBUF_SIZE, jpeg_fp);
        if (data_size < 0) {
            fprintf(stderr, "Error fread jpg file\n");
        }
        eof = !data_size;
        // use the parser to split the data into frames
        data_buf = in_buf;
        while (data_size > 0 || eof) {
            ret = av_parser_parse2(parser, codec_context, &packet->data, &packet->size,
                data_buf, data_size, AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
            if (ret < 0) {
                fprintf(stderr, "Error av_parser_parse2\n");
            }
            data_buf += ret;
            data_size -= ret;
            if (packet->size) {
                // ALG_LOG_INF(ALG_LOG_TIMECUT, "come in decode pkt->size:%d\n", pkt->size);
                sample_decode(codec_context, frame,frame_yuv,frame_yuv_big, packet,
                    sws_context,sws_context_big,data, data_big, ai_ex_configs, h, w);
            } else if (eof) {
                // ALG_LOG_INF(ALG_LOG_TIMECUT, "read jpeg end!, break\n");
                break;
            }
        }

    } while (!eof);

    sample_decode(codec_context, frame,frame_yuv, frame_yuv_big, NULL,
        sws_context, sws_context_big, data, data_big, ai_ex_configs, h, w);

    fclose(jpeg_fp);
    av_parser_close(parser);
    sws_freeContext(sws_context_big);
    av_free(buffer_big);
    sws_freeContext(sws_context);
    av_free(buffer);
    av_frame_free(&frame);
    av_frame_free(&frame_yuv);
    av_frame_free(&frame_yuv_big);
    av_packet_free(&packet);
    av_free(packet);
    avcodec_free_context(&codec_context);
    avformat_close_input(&format_context);
    avformat_free_context(format_context);

    return XMEDIA_SUCCESS;
}

// yuv图片合到一起的输入
xmedia_s32 get_input_one_data(xmedia_void *p, xmedia_s32 width, xmedia_s32 height, const xmedia_char *filename)
{

    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("open input data file failed:%s \n", filename);
        return XMEDIA_FAILURE;
    }

    xmedia_s32 filesSize = height * width * 3 / 2;

    xmedia_s32 count = fread(p, sizeof(uint8_t), filesSize, fp);

    fclose(fp);

    if (count != filesSize) {
        SAMPLE_PRT("read %s error, want to read %d , in fact read %d\n", filename, filesSize, count);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sq_ai_isp_process(xmedia_s32 svp_handle, xmedia_svp_task_input *task_input, xmedia_s32 *target_num)
{
    xmedia_s32 ret;
    xmedia_svp_adas_result adas_result = {0};


    ret = xmedia_svp_task_process(svp_handle, task_input, &adas_result);
    if (ret != XMEDIA_SUCCESS) {
        SAMPLE_PRT("sq_ai_isp_process: xmedia_svp_task_process failed, ret=%d\n", ret);
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_void sample_svp_draw_thick_pixel(xmedia_void* img_addr, xmedia_s32 width, xmedia_s32 height,
    xmedia_s32 x, xmedia_s32 y, xmedia_s32 thickness)
{
    xmedia_u8 *addr = (xmedia_u8 *)img_addr;
    for(xmedia_s32 dy = -thickness/2; dy <= thickness/2; dy++) {
        for(xmedia_s32 dx = -thickness/2; dx <= thickness/2; dx++) {
            xmedia_s32 nx = x + dx;
            xmedia_s32 ny = y + dy;
            if(nx >=0 && nx < width && ny >=0 && ny < height) {
                  addr[ny * SVP_BIG_STREAM_W + nx] = 150;
                  addr[SVP_BIG_STREAM_W * SVP_BIG_STREAM_H + (ny / 2) * SVP_BIG_STREAM_W + nx / 2 * 2] = 44;
                  addr[SVP_BIG_STREAM_W * SVP_BIG_STREAM_H + (ny / 2) * SVP_BIG_STREAM_W + nx / 2 * 2 + 1] = 21;
            }
        }
    }
}


xmedia_s32 sq_adas_process(xmedia_s32 svp_handle, const xmedia_svp_task_input *input,
    xmedia_s32 *target_num, xmedia_bool is_show_lane)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    // xmedia_u32 draw_color_red= 0xFF0000;
    xmedia_u32 w,h;
    xmedia_s32 x1, y1, x2, y2;
    // xmedia_video_rect target_rect[XMEDIA_SVP_MAX_TARGET_NUM];
    xmedia_svp_adas_result adas_result = {0};
    xmedia_s32 valid_target_count = 0;

#ifdef USE_OSD
    font_size_e font_size = FONT_SIZE_16;
    xmedia_char str_array[SAMPLE_MAX_STRING_NUM];
#endif
	//printf("[%s:%d]\n", __FUNCTION__, __LINE__);
    // printf("sq adas process..............");
    // 处理ADAS任务（包括YOLOv5、ENET分割、车道线检测等）
    ret = xmedia_svp_task_process(svp_handle, input, &adas_result);
    if (ret != XMEDIA_SUCCESS) {
            SAMPLE_PRT("xmedia_svp_task_process failed with %#x!\n", ret);
            return XMEDIA_FAILURE;
    }

    xmedia_video_frame_info *big_frame = input->frame + 1;

    // 处理车道线检测结果
    if(is_show_lane) {
        xmedia_s32 x, y;
        xmedia_float y_min, y_max;
        xmedia_s32 step = 600;
        xmedia_float h_s;
        xmedia_float tmp_x, tmp_y;

        xmedia_void *p_yuv_data =
            (xmedia_void*)xmedia_mmz_map(big_frame->frame.addr.y_phy_addr,
            SVP_BIG_STREAM_W * SVP_BIG_STREAM_H * 3 / 2, XMEDIA_FALSE);
        
        // 车道线类型枚举 ["单列", "多列", "白色", "黄色", "实线", "虚线", "左实右虚", "左虚右实"]
        const char* LANE_LABEL[] = {
                "SINGLE",           // 0
                "MULTI",            // 1  
                "WHITE",            // 2
                "YELLOW",           // 3
                "SOLID",            // 4
                "DASH",             // 5
                "LEFT_SOLID_RIGHT_DASH",  // 6
                "LEFT_DASH_RIGHT_SOLID"   // 7
                };

        for (xmedia_s32 i = 0; i < XMEDIA_SVP_LANE_MAX_NUM; i++) {
            xmedia_s32 num = adas_result.lane_fitted_point_num[i];

            // 少于5个点不绘制
            if (num < 5) continue;

            // 计算 Y 范围（点已按 Y 升序排列）
            y_min = adas_result.row_fitted_result[i][0].y;
            y_max = adas_result.row_fitted_result[i][num - 1].y;
            h_s   = y_max - y_min;

            // Y 范围过小（几乎水平），跳过
            if (h_s < 1.0f) continue;

            // 采样 + 线性插值（滑动窗口）
            xmedia_s32 seg  = 0;

            for (xmedia_s32 k = 0; k < step; k++) {
                tmp_y = ((xmedia_float)k / step) * h_s + y_min;

                // 滑动线段索引：seg 只增不减，因为 tmp_y 递增
                while (seg < num - 2 && tmp_y > adas_result.row_fitted_result[i][seg + 1].y) {
                    seg++;
                }

                xmedia_float y0 = adas_result.row_fitted_result[i][seg].y;
                xmedia_float y1 = adas_result.row_fitted_result[i][seg + 1].y;
                xmedia_float x0 = adas_result.row_fitted_result[i][seg].x;
                xmedia_float x1 = adas_result.row_fitted_result[i][seg + 1].x;

                if (fabs(y1 - y0) > 1e-6f) {
                    xmedia_float t = (tmp_y - y0) / (y1 - y0);
                    t = fmin(1.0f, fmax(0.0f, t));   // 钳位到 [0,1]
                    tmp_x = x0 + t * (x1 - x0);
                } else {
                    tmp_x = (x0 + x1) / 2.0f;         // y 相同时取中点
                }

                // 缩放 ×3 + 边界裁剪
                tmp_x = fmin((xmedia_float)SVP_BIG_STREAM_W, fmax(0.0f, tmp_x * 3));
                tmp_y = fmin((xmedia_float)SVP_BIG_STREAM_H, fmax(0.0f, tmp_y * 3));

                x = (xmedia_s32)round(tmp_x);
                y = (xmedia_s32)round(tmp_y);

                sample_svp_draw_thick_pixel(p_yuv_data, SVP_BIG_STREAM_W, SVP_BIG_STREAM_H, x, y, 6);

                if (k==0){
                    xmedia_char str_array[SAMPLE_MAX_STRING_NUM];
                    snprintf(str_array, sizeof(str_array), "lane label %d:", i+1);

                    for (xmedia_s32 m = 0; m < XMEDIA_SVP_LANE_LABEL_NUM; m++) {
                        if (adas_result.lane_label_result[i][m]){
                            char temp_text[50];
                            snprintf(temp_text, sizeof(temp_text), " %s", LANE_LABEL[m]);
                            strncat(str_array, temp_text, sizeof(str_array) - strlen(str_array) - 1);
                        }
                    }
                    sample_target_draw(big_frame, 20, 40+i*20, font_size, str_array);
                }
            }
        } 
        xmedia_mmz_unmap(p_yuv_data);
    }

	if(access("/dev/fzzsend",F_OK)==0)  printf("[%s:%d]adas_result.nmv_result.target_num:%d\n", __FUNCTION__, __LINE__,adas_result.nmv_result.target_num);
    if (adas_result.nmv_result.target_num > 0) {
        // 计算缩放因子（使用浮点数避免整数除法）
        float scale_x = 1920 / 640.0f;   // 根据模型输入调整
        float scale_y = 1080 / 640.0f;
        
        if(access("/dev/fzzsend",F_OK)==0) SQ_ADAS_PRT("Frame size: %dx%d, Scale: %.2fx%.2f\n",  1920, 1080, scale_x, scale_y);
        
        for (xmedia_s32 i = 0; i < adas_result.nmv_result.target_num && valid_target_count < XMEDIA_SVP_MAX_TARGET_NUM; i++) {
           //if(adas_result.nmv_result.targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_MAX) continue;
            if(access("/dev/fzzsend",F_OK)==0) printf("[%s %d]\n ",__func__,__LINE__);
            // ===== 关键修复1：坐标计算和偶数对齐 =====
            x1 = (xmedia_s32)roundf(adas_result.nmv_result.targets[i].rect.x1 * scale_x);
            y1 = (xmedia_s32)roundf(adas_result.nmv_result.targets[i].rect.y1 * scale_y);
            x2 = (xmedia_s32)roundf(adas_result.nmv_result.targets[i].rect.x2 * scale_x);
            y2 = (xmedia_s32)roundf(adas_result.nmv_result.targets[i].rect.y2 * scale_y);
            
            // 对齐到偶数（VGS要求）
            x1 = (x1 / 2) * 2;
            y1 = (y1 / 2) * 2;
            x2 = (x2 / 2) * 2;
            y2 = (y2 / 2) * 2;
            
            // 确保坐标顺序
            if (x1 > x2) { 
                xmedia_s32 tmp = x1; 
                x1 = x2; 
                x2 = tmp; 
            }
            if (y1 > y2) { 
                xmedia_s32 tmp = y1; 
                y1 = y2; 
                y2 = tmp; 
            }
            
            // 边界检查
            x1 = fmax(0, fmin(x1, 1920 - 1));
            x2 = fmax(0, fmin(x2, 1920 - 1));
            y1 = fmax(0, fmin(y1, 1080 - 1));
            y2 = fmax(0, fmin(y2, 1080 - 1));
            
            w = x2 - x1;
            h = y2 - y1;
            
            // // 确保最小尺寸
            // if (w < 2) w = 2;
            // if (h < 2) h = 2;
            
            if (x1 + w > 1920) w = 1920 - x1;
            if (y1 + h > 1080) h = 1080 - y1;
            
            
            if(access("/dev/fzzsend",F_OK)==0)  SQ_ADAS_PRT("Target[%d]: class=%d, id=%d, rect=(%d,%d,%d,%d)\n",i, adas_result.nmv_result.targets[i].class_type, adas_result.nmv_result.targets[i].tracker_id,x1, y1, w, h);

            const char *class_name = "UNK";
			if(access("/dev/fzzsend",F_OK)==0) printf("[%s:%d]adas_result.nmv_result.targets[%d].alg_type:%d class_type:%d tracker_id:%d\n", __FUNCTION__, __LINE__,i,(adas_result.nmv_result.targets[i].alg_type),(adas_result.nmv_result.targets[i].class_type),(adas_result.nmv_result.targets[i].tracker_id));
           // 根据类别获取名称和颜色
            xmedia_u32 draw_color = 0xFF0000; // 默认红色
            
            switch (adas_result.nmv_result.targets[i].class_type) {
                case 0:  class_name = "person";                   draw_color = 0x00FF00; break; // 绿色
                case 1:  class_name = "car";                      draw_color = 0x0000FF; break; // 蓝色
                case 2:  class_name = "light-trunk";              draw_color = 0xFF8C00; break; // 深橙色
                case 3:  class_name = "heavy-trunk";              draw_color = 0x8B4513; break; // 马鞍棕
                case 4:  class_name = "bus";                      draw_color = 0xFFFF00; break; // 黄色
                case 5:  class_name = "motorcycle";               draw_color = 0xFF00FF; break; // 紫色
                case 6:  class_name = "Water-barriers";           draw_color = 0x00CED1; break; // 深青色
                case 7:  class_name = "traffic-cones";            draw_color = 0xFF1493; break; // 深粉色
                case 8:  class_name = "warning-posts";            draw_color = 0xADFF2F; break; // 黄绿色
                case 9:  class_name = "crash-barriers";           draw_color = 0x808080; break; // 灰色
                case 10: class_name = "triangular-warning-signs"; draw_color = 0xFF0000; break; // 红色
                case 11: class_name = "road-construction-signs";  draw_color = 0xFF4500; break; // 橙红色
                case 12: class_name = "Minimum-speed-limit-sign"; draw_color = 0x00008B; break; // 深蓝色
                case 13: class_name = "speed-limit-sign";         draw_color = 0x8B0000; break; // 深红色
                case 14: class_name = "vehicle-type";             draw_color = 0xFFD700; break; // 金色
                case 15: class_name = "vehicle-type";             draw_color = 0xB8860B; break; // 暗金色
                case 16: class_name = "weight-limit-sign";        draw_color = 0x808000; break; // 橄榄色
                case 17: class_name = "width-limit-sign";         draw_color = 0x008B8B; break; // 暗青色
                default: class_name = "id";                       draw_color = 0x2F4F4F; break; // 暗板岩灰
            }
            
            // snprintf(str_array, sizeof(str_array), "%s%d", 
            //          class_name, adas_result.nmv_result.targets[i].tracker_id);
            snprintf(str_array, sizeof(str_array), "%s-%.2f", class_name, adas_result.nmv_result.targets[i].classfier_score);
					 
            // 计算文本位置（放在框上方）
            xmedia_s32 text_y = y1 - 20;
            if (text_y < 0) {
                text_y = y1 + h + 5;
                if (text_y + 20 > 1080) {
                    text_y = y1 + 5;
                }
            }
            
            // 确保x坐标有效
            xmedia_s32 text_x = fmax(0, fmin(x1, 1920 - 50));
            //printf("[%s:%d]str_array:%s\n", __FUNCTION__, __LINE__,str_array);
            sample_target_draw(big_frame, text_x, text_y, font_size, str_array);

            // 绘制矩形框（使用该类别对应的颜色）
            xmedia_video_rect single_rect;
            single_rect.x = x1;
            single_rect.y = y1;
            single_rect.width = w;
            single_rect.height = h;
            ret = sample_svp_draw(&single_rect, 1, big_frame, draw_color);
            if (ret != XMEDIA_SUCCESS) {
                SQ_ADAS_PRT("Draw failed for target %d, class=%d\n", i, adas_result.nmv_result.targets[i].class_type);
            }
        
        }
        valid_target_count++;
    } else {
        SQ_ADAS_PRT("No targets detected\n");
    }

    {
        float conf_sum = 0.0f;
        int lane_cnt = 0;
        int lane_pts = 0;
        int ti;
        int li;
        for (ti = 0; ti < (int)adas_result.nmv_result.target_num; ++ti) {
            conf_sum += adas_result.nmv_result.targets[ti].detect_score;
        }
        for (li = 0; li < XMEDIA_SVP_LANE_MAX_NUM; ++li) {
            if (adas_result.lane_fitted_point_num[li] > 0) {
                lane_cnt++;
                lane_pts += adas_result.lane_fitted_point_num[li];
            }
        }
        demo_health_note_detect((int)adas_result.nmv_result.target_num, conf_sum,
                                lane_cnt, lane_pts);
    }

    *target_num = adas_result.nmv_result.target_num;
    return XMEDIA_SUCCESS;
}

