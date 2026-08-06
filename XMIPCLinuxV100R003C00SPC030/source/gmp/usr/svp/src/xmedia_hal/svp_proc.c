#include "svp_proc.h"
#include "mpi_sys.h"

#define SVP_PROC_SIZE (4096 * 4)
#define SVP_PROC_NAME_SIZE (16)
#define SVP_ALG_TYPE_NAME_SIZE (32)

static xmedia_u32 g_sys_proc;
static svp_proc_info g_proc_info;
static xmedia_bool g_detect_handle_array[XMEDIA_SVP_MAX_GROUP_NUM];
static xmedia_bool g_recogn_handle_array[XMEDIA_SVP_MAX_FR_GROUP_NUM];
static xmedia_bool g_gesture_handle_array[XMEDIA_SVP_MAX_GESTURE_GROUP_NUM];
static xmedia_bool g_lpr_handle_array[XMEDIA_SVP_MAX_LPR_GROUP_NUM];
static xmedia_bool g_vehicle_handle_array[XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM];
static xmedia_bool g_face_video_attr_handle_array[XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM];

extern xmedia_svp_base_module *g_svp_module[XMEDIA_SVP_MAX_GROUP_NUM];
extern xmedia_svp_fr_module *g_fr_module[XMEDIA_SVP_MAX_FR_GROUP_NUM];
extern xmedia_svp_gesture_module *g_gesture_module[XMEDIA_SVP_MAX_FR_GROUP_NUM];
extern xmedia_svp_complex_module *g_complex_module[XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM];
extern xmedia_svp_lpr_attr g_lpr_proc_info[XMEDIA_SVP_MAX_LPR_GROUP_NUM];
extern xmedia_svp_vehicle_attr g_vehicle_proc_info[XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM];

#define SVP_PROC_PRINTF(proc, write_len, fmt...)             \
do {                                                         \
    snprintf((proc)->vir_addr, (proc)->remain_buf, ##fmt);   \
    (write_len) = strlen((proc)->vir_addr);                  \
    (proc)->vir_addr = &((proc)->vir_addr[(write_len)]);     \
    (proc)->remain_buf -= (write_len);                       \
    g_proc_info.remain_buf = proc_cur.remain_buf;            \
} while (0)

xmedia_s32  svp_sys_write_proc(xmedia_handle handle, xmedia_u64 buffer_addr_va, xmedia_u32 buffer_len)
{
    return mpi_sys_write_proc(handle, buffer_addr_va, buffer_len);
}

xmedia_void write_proc_info(xmedia_svp_dbg_info *dbg_info)
{
    xmedia_s32 i, j;
    svp_proc_info proc_cur;
    xmedia_u32 write_len = 0;
    detect_param *param_info;
    xmedia_bool smart_ae_vencflag = XMEDIA_FALSE;
    xmedia_bool detect_flag = XMEDIA_FALSE;
    xmedia_bool fr_flag = XMEDIA_FALSE;
    xmedia_bool fva_flag = XMEDIA_FALSE;
    xmedia_bool lpr_flag = XMEDIA_FALSE;
    xmedia_bool vehicle_flag = XMEDIA_FALSE;
    xmedia_bool gesture_flag = XMEDIA_FALSE;

    g_proc_info.remain_buf = SVP_PROC_SIZE;
    memcpy(&proc_cur, &g_proc_info, sizeof(svp_proc_info));

    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP DETECT INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_GROUP_NUM; i++) {
        if ((g_detect_handle_array[i] != XMEDIA_TRUE) || (g_svp_module[i] == XMEDIA_NULL))
            continue;
        detect_flag = XMEDIA_TRUE;
        SVP_PROC_PRINTF(&proc_cur, write_len, "[detect handle: %d]\n", i);
        SVP_PROC_PRINTF(&proc_cur, write_len, "BASE  INFO:\n");
        param_info = (detect_param*)g_svp_module[i]->param;

        xmedia_char aly_type[SVP_ALG_TYPE_NAME_SIZE] = {0};
        xmedia_s32 type_index = param_info->type;
        switch (type_index) {
            case XMEDIA_SVP_ALG_TYPE_PERSON:
                snprintf(aly_type, sizeof(aly_type) - 1, "People");
                break;
            case XMEDIA_SVP_ALG_TYPE_FACE:
                snprintf(aly_type, sizeof(aly_type) - 1, "Face");
                break;
            case XMEDIA_SVP_ALG_TYPE_CAR:
                snprintf(aly_type, sizeof(aly_type) - 1, "Car");
                break;
            case XMEDIA_SVP_ALG_TYPE_PET:
                snprintf(aly_type, sizeof(aly_type) - 1, "Pet");
                break;
            case XMEDIA_SVP_ALG_TYPE_HEAD:
                snprintf(aly_type, sizeof(aly_type) - 1, "Head");
                break;
            case XMEDIA_SVP_ALG_TYPE_ELECTRIC_BICYCLE:
                snprintf(aly_type, sizeof(aly_type) - 1, "ElectricBicycle");
                break;
            case XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE:
                snprintf(aly_type, sizeof(aly_type) - 1, "NonMotorizedVehicle");
                break;
            case XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT:
                snprintf(aly_type, sizeof(aly_type) - 1, "PersonKeypoint");
                break;
            case XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON:
                snprintf(aly_type, sizeof(aly_type) - 1, "PersonBoundary");
                break;
            case XMEDIA_SVP_ALG_TYPE_BOUNDARY_CAR:
                snprintf(aly_type, sizeof(aly_type) - 1, "CarBoundary");
                break;
            case XMEDIA_SVP_ALG_TYPE_OFF_DUTY:
                snprintf(aly_type, sizeof(aly_type) - 1, "OffDuty");
                break;
            case XMEDIA_SVP_ALG_TYPE_PFS:
                snprintf(aly_type, sizeof(aly_type) - 1, "PassFlowStat");
                break;
            default:
                snprintf(aly_type, sizeof(aly_type) - 1, "Other");
                break;
        }
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "AlgType:%s  DetThr:%.2f  IotThr:%.2f  ClsThr:%.2f  MaxNum:%d  CostTime:%u ms  FrameRate:%f\n",
                        aly_type, param_info->attr.detect_threshold,
                        param_info->attr.iou_threshold, param_info->attr.classifier_threshold,
                        param_info->attr.max_target_num, (xmedia_u32)param_info->cost_time, dbg_info->framerate);
        SVP_PROC_PRINTF(&proc_cur, write_len, "SMART INFO:\n");
        for (j = 0; j < XMEDIA_SVP_MAX_VENC_CHN_NUM; j++) {
            if (param_info->low_bitrate_enable[j] == XMEDIA_TRUE) {
                SVP_PROC_PRINTF(&proc_cur, write_len, "smartVENC:%d ", j);
                smart_ae_vencflag = XMEDIA_TRUE;
            }
        }
        for (j = 0; j < XMEDIA_SVP_MAX_VI_PIPE_NUM; j++) {
            if (param_info->smart_ae_enable[j] == XMEDIA_TRUE) {
                SVP_PROC_PRINTF(&proc_cur, write_len, "smartAE:%d",  j);
                smart_ae_vencflag = XMEDIA_TRUE;
            }
        }
        if (smart_ae_vencflag == XMEDIA_TRUE)
            SVP_PROC_PRINTF(&proc_cur, write_len,"\n");
        

        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "Btetck:%d  HScThr:%.2f  AvtThr:%.2f  TedThr:%.2f  UnTThr:%.2f  AgeThr %d\n",
                        param_info->tracklet.enable, param_info->tracklet.high_score_thres, 
                        param_info->tracklet.activated_tracker_thres, param_info->tracklet.tracked_tracker_thres,
                        param_info->tracklet.unactivated_tracker_thres, param_info->tracklet.track_age_thres);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "motion:%d  ToMThr:%.2f  ToSThr:%.2f  ToSAge:%d \n",
                        param_info->movement_result.svp_movement_enable, param_info->movement_result.to_motion_thres,
                        param_info->movement_result.to_stillness_thres,
                        param_info->movement_result.movement_fps_thres);
    }
    if (detect_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");

    // 人脸识别
    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP FR RECOGN INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_FR_GROUP_NUM; i++) {
        if ((g_recogn_handle_array[i] != XMEDIA_TRUE) || (g_fr_module[i] == XMEDIA_NULL))
            continue;
        fr_flag = XMEDIA_TRUE;
        SVP_PROC_PRINTF(&proc_cur, write_len, "[recogn handle: %d]\n", i);
            xmedia_svp_fr_module *fr_param_info = (xmedia_svp_fr_module*)g_fr_module[i];
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "DetThr:%.2f  IotThr:%.2f  ClsThr:%.2f  MaxNum:%d  LumaThr:%d  Sobel:%d  CostTime:%u ms  FrameRate:%f\n",
                        fr_param_info->fr_detect_attr->attr.detect_threshold,
                        fr_param_info->fr_detect_attr->attr.iou_threshold,
                        fr_param_info->fr_detect_attr->attr.classifier_threshold,
                        fr_param_info->fr_detect_attr->attr.max_target_num,
                        (xmedia_u32)fr_param_info->luma_thres,
                        fr_param_info->sobel_attr->sobel_thres,
                        (xmedia_u32)fr_param_info->fr_detect_attr->cost_time,
                        dbg_info->framerate);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "Btetck:%d  HScThr:%.f  AvtThr:%.2f  TedThr:%.2f  UnTThr:%.2f  AgeThr:%d\n",
                        fr_param_info->fr_detect_attr->tracklet.enable,
                        fr_param_info->fr_detect_attr->tracklet.high_score_thres,
                        fr_param_info->fr_detect_attr->tracklet.activated_tracker_thres,
                        fr_param_info->fr_detect_attr->tracklet.tracked_tracker_thres,
                        fr_param_info->fr_detect_attr->tracklet.unactivated_tracker_thres,
                        fr_param_info->fr_detect_attr->tracklet.track_age_thres);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "PosClk:%.0f  NegClk:%.0f  LefThr:%.0f  RighThr:%.0f  UpThr:%.0f  DowThr:%.0f  keyScoreThr:%.2f\n",
                        fr_param_info->pose_attr.clockwise_thres,
                        fr_param_info->pose_attr.anticlockwise_thres,
                        fr_param_info->pose_attr.left_thres,
                        fr_param_info->pose_attr.right_thres,
                        fr_param_info->pose_attr.upward_thres,
                        fr_param_info->pose_attr.downward_thres,
                        fr_param_info->fr_keypoint_attr->keypoint_thres);
    }
    if (fr_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");

    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP FaceVA INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM; i++) {
        if ((g_face_video_attr_handle_array[i] != XMEDIA_TRUE) || (g_complex_module[i] == XMEDIA_NULL))
            continue;
        fva_flag = XMEDIA_TRUE;
        SVP_PROC_PRINTF(&proc_cur, write_len, "[face_attr handle: %d]\n", i);
        video_attribute_param *fva_param_info = g_complex_module[i]->param;
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "detThr:%.2f  clscnt:%d  LumaThr:%d  TckAge:%d  rectime:%d  MaxNum:%d  CostTime:%u ms  FrameRate:%f\n",
                        fva_param_info->person_detect_attr->attr.detect_threshold,
                        fva_param_info->face_attr_cnt_thd,
                        fva_param_info->luma_thres,
                        fva_param_info->tracker_age_in,
                        (xmedia_u32)fva_param_info->fva_timeout_reconfirm,
                        fva_param_info->person_detect_attr->attr.max_target_num,
                        (xmedia_u32)fva_param_info->person_detect_attr->cost_time,
                        dbg_info->framerate);
    }
    if (fva_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");

    // 手势识别
    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP GESTURE RECOGN INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_GESTURE_GROUP_NUM; i++) {
        if ((g_gesture_handle_array[i] != XMEDIA_TRUE) || (g_gesture_module[i] == XMEDIA_NULL))
            continue;
        gesture_flag = XMEDIA_TRUE;
        SVP_PROC_PRINTF(&proc_cur, write_len, "[gesture handle: %d]\n", i);
        xmedia_svp_gesture_module *gesture_param_info = (xmedia_svp_gesture_module*)g_gesture_module[i];
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "DetThr:%.2f  IotThr:%.2f  ClsThr:%.2f  MaxNum:%u  CostTime:%u ms  FrameRate:%f\n",
                        gesture_param_info->gesture_detect_attr->attr.detect_threshold,
                        gesture_param_info->gesture_detect_attr->attr.iou_threshold,
                        gesture_param_info->gesture_detect_attr->attr.classifier_threshold,
                        gesture_param_info->gesture_detect_attr->attr.max_target_num,
                        (xmedia_u32)gesture_param_info->gesture_detect_attr->cost_time,
                        dbg_info->framerate);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "Btetck:%d  HScThr:%.f  AvtThr:%.2f  TedThr:%.2f  UnTThr:%.2f  AgeThr:%d\n",
                        gesture_param_info->gesture_detect_attr->tracklet.enable,
                        gesture_param_info->gesture_detect_attr->tracklet.high_score_thres,
                        gesture_param_info->gesture_detect_attr->tracklet.activated_tracker_thres,
                        gesture_param_info->gesture_detect_attr->tracklet.tracked_tracker_thres,
                        gesture_param_info->gesture_detect_attr->tracklet.unactivated_tracker_thres,
                        gesture_param_info->gesture_detect_attr->tracklet.track_age_thres);
    }
    if (gesture_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");

    // 车牌识别
    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP LICENSE PLATE RECOGN INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_LPR_GROUP_NUM; i++) {
        if ((g_lpr_handle_array[i] != XMEDIA_TRUE))
            continue;
        lpr_flag = XMEDIA_TRUE;
        xmedia_char lpr_scene[SVP_ALG_TYPE_NAME_SIZE] = {0};
        if (g_lpr_proc_info[i].scene == XMEDIA_SVP_LPR_SCENE_GATE) {
            snprintf(lpr_scene, sizeof(lpr_scene) - 1, "GATE");
        } else {
            snprintf(lpr_scene, sizeof(lpr_scene) - 1, "ROAD");
        }

        SVP_PROC_PRINTF(&proc_cur, write_len, "[lpr handle: %d]\n", i);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "Scene:%s  MinWidth:%d  MaxNum:%d  MatchTimes:%d  MatchThres:%.2f  ReportThres:%.2f"\
                        "  SaveTime:%d  FrameRate:%f\n",
                        lpr_scene, g_lpr_proc_info[i].min_width,
                        g_lpr_proc_info[i].max_num, g_lpr_proc_info[i].min_matching_times,
                        g_lpr_proc_info[i].matching_min_threshold, g_lpr_proc_info[i].report_threshold,
                        g_lpr_proc_info[i].plate_save_time_s, dbg_info->framerate);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "DetectROI: (x1,y1):(%.1f,%.1f)  (x2,y2):(%.1f,%.1f)  (x3,y3):(%.1f,%.1f)  (x4,y4):(%.1f,%.1f)\n",
                        g_lpr_proc_info[i].detect_roi[0], g_lpr_proc_info[i].detect_roi[1],
                        g_lpr_proc_info[i].detect_roi[2], g_lpr_proc_info[i].detect_roi[3],
                        g_lpr_proc_info[i].detect_roi[4], g_lpr_proc_info[i].detect_roi[5],
                        g_lpr_proc_info[i].detect_roi[6], g_lpr_proc_info[i].detect_roi[7]);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "TriggerROI:(x1,y1):(%.1f,%.1f)  (x2,y2):(%.1f,%.1f)  (x3,y3):(%.1f,%.1f)  (x4,y4):(%.1f,%.1f)\n",
                        g_lpr_proc_info[i].trigger_roi[0], g_lpr_proc_info[i].trigger_roi[1],
                        g_lpr_proc_info[i].trigger_roi[2], g_lpr_proc_info[i].trigger_roi[3],
                        g_lpr_proc_info[i].trigger_roi[4], g_lpr_proc_info[i].trigger_roi[5],
                        g_lpr_proc_info[i].trigger_roi[6], g_lpr_proc_info[i].trigger_roi[7]);
    }
    if (lpr_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");

    // 车辆识别
    SVP_PROC_PRINTF(&proc_cur, write_len, "---------- "\
                    "SVP VEHICLE RECOGN INFO ----------\n");
    for (i = 0; i < XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM; i++) {
        if ((g_vehicle_handle_array[i] != XMEDIA_TRUE))
            continue;
        vehicle_flag = XMEDIA_TRUE;

        SVP_PROC_PRINTF(&proc_cur, write_len, "[vehicle handle: %d]\n", i);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "MinWidth:%d  MinHeight:%d  MaxNum:%d  DetectPointNum:%d  TriggerROINum:%d"\
                        "  TriggerPointNum:%d  FrameRate:%f\n",
                        g_vehicle_proc_info[i].min_width, g_vehicle_proc_info[i].min_height,
                        g_vehicle_proc_info[i].max_num, g_vehicle_proc_info[i].detect_point_num,
                        g_vehicle_proc_info[i].trigger_roi_num, g_vehicle_proc_info[i].trigger_rois[0].point_num,
                        dbg_info->framerate);
        SVP_PROC_PRINTF(&proc_cur, write_len,
                        "DetectROI: (x1,y1):(%.1f,%.1f)  (x2,y2):(%.1f,%.1f)  (x3,y3):(%.1f,%.1f)  (x4,y4):(%.1f,%.1f)"\
                        "  (x5,y5):(%.1f,%.1f)  (x6,y6):(%.1f,%.1f)\n",
                        g_vehicle_proc_info[i].detect_roi[0], g_vehicle_proc_info[i].detect_roi[1],
                        g_vehicle_proc_info[i].detect_roi[2], g_vehicle_proc_info[i].detect_roi[3],
                        g_vehicle_proc_info[i].detect_roi[4], g_vehicle_proc_info[i].detect_roi[5],
                        g_vehicle_proc_info[i].detect_roi[6], g_vehicle_proc_info[i].detect_roi[7],
                        g_vehicle_proc_info[i].detect_roi[8], g_vehicle_proc_info[i].detect_roi[9],
                        g_vehicle_proc_info[i].detect_roi[10], g_vehicle_proc_info[i].detect_roi[11]);
        for (j = 0; j < g_vehicle_proc_info[i].trigger_roi_num; j++) {
            SVP_PROC_PRINTF(&proc_cur, write_len,
                            "TriggerROI:(x1,y1):(%.1f,%.1f)  (x2,y2):(%.1f,%.1f)  (x3,y3):(%.1f,%.1f)"\
                            "(x4,y4):(%.1f,%.1f)  (x5,y5):(%.1f,%.1f)  (x6,y6):(%.1f,%.1f)\n",
                            g_vehicle_proc_info[i].trigger_rois[j].roi[0], g_vehicle_proc_info[i].trigger_rois[j].roi[1],
                            g_vehicle_proc_info[i].trigger_rois[j].roi[2], g_vehicle_proc_info[i].trigger_rois[j].roi[3],
                            g_vehicle_proc_info[i].trigger_rois[j].roi[4], g_vehicle_proc_info[i].trigger_rois[j].roi[5],
                            g_vehicle_proc_info[i].trigger_rois[j].roi[6], g_vehicle_proc_info[i].trigger_rois[j].roi[7],
                            g_vehicle_proc_info[i].trigger_rois[j].roi[8], g_vehicle_proc_info[i].trigger_rois[j].roi[9],
                            g_vehicle_proc_info[i].trigger_rois[j].roi[10], g_vehicle_proc_info[i].trigger_rois[j].roi[11]);
        }
    }
    if (vehicle_flag == XMEDIA_FALSE)
        SVP_PROC_PRINTF(&proc_cur, write_len,"NA\n");
    // 写入sys proc节点
    svp_sys_write_proc(g_sys_proc, (xmedia_u64)(xmedia_uintptr_t)g_proc_info.vir_addr,
                            strlen(g_proc_info.vir_addr)); // 此处使用g_proc_info, g_proc_info.vir_addr未改变
}


xmedia_void detect_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_detect_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void detect_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_detect_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_void fr_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_recogn_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void fr_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_recogn_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_void fva_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_face_video_attr_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void fva_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_face_video_attr_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_void lpr_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_lpr_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void lpr_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_lpr_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_void vehicle_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_vehicle_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void vehicle_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_vehicle_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_void gesture_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_gesture_handle_array[index] = XMEDIA_TRUE;

    if (dbg_info->handle_num > 0) {
        dbg_info->frm_cnt++;
        if ((dbg_info->cur_time - dbg_info->last_frm_time) >= 1000000ul) {
            dbg_info->framerate = dbg_info->frm_cnt / dbg_info->handle_num;
            dbg_info->frm_cnt = 0;
            dbg_info->last_frm_time = dbg_info->cur_time;
        }
        write_proc_info(dbg_info);
    }
    return;
}

xmedia_void gesture_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info)
{
    if(is_create == XMEDIA_TRUE)
        g_gesture_handle_array[index] = XMEDIA_FALSE;
    write_proc_info(dbg_info);
    return;
}

xmedia_s32 svp_init_proc(xmedia_void)
{
    xmedia_s32 ret;
    xmedia_u32 proc_size =  SVP_PROC_SIZE;
    xmedia_char str[SVP_PROC_NAME_SIZE];

    pid_t pid = getpid();
    if (pid == -1) {
        SVP_TRACE(MODULE_DBG_ERR, "get pid failed! \n");
        return XMEDIA_FAILURE;
    }
    sprintf(str, "svp_%d", pid);
    *(str + strlen(str)) = '\0';

    ret = mpi_sys_create_proc_entry(str, proc_size, &g_sys_proc);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "get proc handle failed! \n");
        return XMEDIA_FAILURE;
    }

    g_proc_info.vir_addr = malloc(SVP_PROC_SIZE);
    if (g_proc_info.vir_addr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR,  "alloc proc buf failed!");
        return XMEDIA_FAILURE;
    }
    g_proc_info.remain_buf = SVP_PROC_SIZE;
    g_proc_info.buff_len_total = SVP_PROC_SIZE;

    return XMEDIA_SUCCESS;
}

xmedia_void svp_deinit_proc(xmedia_void)
{
    (void)mpi_sys_destory_proc(g_sys_proc);
    memset(g_proc_info.vir_addr, 0, sizeof(xmedia_char) * g_proc_info.buff_len_total);
    free(g_proc_info.vir_addr);
    g_proc_info.vir_addr = XMEDIA_NULL;
}
