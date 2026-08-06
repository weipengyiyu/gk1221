#include "svp_movement.h"

static xmedia_s32 svp_find_trackid(xmedia_svp_detect_result cur_result, svp_movement_result *movement_result,
                                            xmedia_s32 *idx)
{
    xmedia_s32 i;

    for (i = 0; i < movement_result->num; i++) {
        if (cur_result.class_type != movement_result->movement_targets[i].class_type) {
            continue;
        }
        if ((cur_result.tracker_id == movement_result->movement_targets[i].tracker_id) &&
            (movement_result->movement_targets[i].flag == XMEDIA_TRUE)) {
            *idx = i;
            return XMEDIA_SUCCESS;
        }
    }
    return XMEDIA_FAILURE;
}

static xmedia_s32 svp_query_idle_movement_arr(svp_movement_result *movement_result, xmedia_svp_detect_result_info* result, xmedia_s32 cur_num)
{
    xmedia_s32 i;
    xmedia_s32 idx = -1;
    for (i = 0; i < movement_result->num; i++) {
        if (movement_result->movement_targets[i].flag == XMEDIA_FALSE) {
            movement_result->movement_targets[i].flag = XMEDIA_TRUE;
            movement_result->movement_targets[i].rect = result->targets[cur_num].rect;
            movement_result->movement_targets[i].count = 0;
            movement_result->movement_targets[i].tracker_id = result->targets[cur_num].tracker_id;
            movement_result->movement_targets[i].status = SVP_MOTION_STATUS_UNKNOWN;
            movement_result->movement_targets[i].class_type = result->targets[cur_num].class_type;
            idx = i;
            break;
        }
    }
    return idx;
}

static xmedia_void clear_movement_history(svp_movement_result *movement_result, xmedia_u64 cur_time)
{
    xmedia_s32 i;

    for (i = 0; i < movement_result->num; i++) {
        if ((movement_result->movement_targets[i].count >= SVP_MOVELESS_COUNT) ||
            (cur_time - movement_result->movement_targets[i].last_time >= SVP_MOTION_REFRESH_TIME)) {
            movement_result->movement_targets[i].flag = XMEDIA_FALSE;
            movement_result->movement_targets[i].count = 0;
            movement_result->movement_targets[i].tracker_id = -1;
        }
    }
    return;
}

xmedia_s32 svp_detect_movement(svp_movement_result *movement_result, xmedia_svp_detect_result_info* result, detect_param *param)
{
    xmedia_s32 i;
    xmedia_s32 ret;
    xmedia_float box_iou;
    struct timespec tp;

    clock_gettime(CLOCK_MONOTONIC, &tp);
    xmedia_u64 cur_time = tp.tv_sec * SVP_S_TO_MS_UNIT  + tp.tv_nsec / SVP_NS_TO_MS_UNIT;
    (xmedia_void)clear_movement_history(movement_result, cur_time);
    for (i = 0; i < result->target_num; i++) {
        xmedia_s32 idx = -1;
        ret = svp_find_trackid(result->targets[i], movement_result, &idx); // 当前目标在历史组中寻找相同trackid
        if (ret == XMEDIA_FAILURE) {
            idx = svp_query_idle_movement_arr(movement_result, result, i);
            if (idx == -1) {
                SVP_TRACE(MODULE_DBG_ERR, "query idle movement_arr failed, is full\n");
                continue;
            }
        }
        xmedia_svp_detect_result history_box;
        history_box.rect = movement_result->movement_targets[idx].rect;
        history_box.class_type = movement_result->movement_targets[idx].class_type;
        box_iou = iou(&result->targets[i], &history_box);
        movement_result->movement_targets[idx].count++;
        movement_result->movement_targets[idx].last_time = cur_time;

        if (movement_result->movement_targets[idx].status != SVP_MOTION_STATUS_MOVEING) {
            if (box_iou < movement_result->to_motion_thres) {
                movement_result->movement_targets[idx].status = SVP_MOTION_STATUS_MOVEING;
                movement_result->movement_targets[idx].count = 0;
            }
        } else {
            movement_result->movement_targets[idx].rect = result->targets[i].rect;
            if (box_iou >= movement_result->to_stillness_thres) {
                // Nothing
            } else {
                movement_result->movement_targets[idx].count = 0;
            }
            if (movement_result->movement_targets[idx].count >= movement_result->movement_fps_thres) {
                movement_result->movement_targets[idx].status = SVP_MOTION_STATUS_MOVELESS;
                movement_result->movement_targets[idx].count = 0;
            }
        }
        if ((movement_result->movement_targets[idx].status == SVP_MOTION_STATUS_MOVELESS) ||
            (movement_result->movement_targets[idx].status == SVP_MOTION_STATUS_UNKNOWN)) {
            result->targets[i].detect_score = 0.0f;
            result->targets[i].tracker_age = 0;
        }
    }
    return XMEDIA_SUCCESS;
}
