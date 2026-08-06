#include "passenger_flow_statistics_detect.h"

//存非云化的追踪id的信息
static xmedia_svp_track_id_array track_id_array[ALG_MAX_TRACK_ID_NUM] = {0};
//存云化的追踪id的信息
static xmedia_svp_track_id_array track_id_array_cloud[ALG_MAX_TRACK_ID_NUM] = {0};

//判断点是否在两线中间
xmedia_bool isBetweenTwoLines(xmedia_vector P, xmedia_vector A, xmedia_vector B, xmedia_vector C, xmedia_vector D) {
    // 向量AP、AB和CP、CD
    xmedia_vector AP = {P.x - A.x, P.y - A.y};
    xmedia_vector AB = {B.x - A.x, B.y - A.y};
    xmedia_vector CP = {P.x - C.x, P.y - C.y};
    xmedia_vector CD = {D.x - C.x, D.y - C.y};

    // 计算叉积
    double cross1 = cross_product(AP, AB);
    double cross2 = cross_product(CP, CD);

    // 判断点P是否在AB和CD之间
    if ((cross1 > 0 && cross2 < 0) || (cross1 < 0 && cross2 > 0)) {
        return XMEDIA_TRUE; // P在AB和CD之间
    } else {
        return XMEDIA_FALSE; // P不在AB和CD之间
    }
}

//匹配已经存在的id并更新其出现的时间，更新新的id，舍弃两条线中间出现的新的id，如果id在两条线中间改变，则出现误差
xmedia_s32 update_track_id_array(xmedia_svp_track_id_array* track_id_array, time_t current_time,
    xmedia_svp_center_rect *cur_center_rect, xmedia_s32 cur_track_id, xmedia_bool *match_id_flag,
    xmedia_svp_track_id_array **match_array_id, xmedia_svp_draw_line svp_draw_line, xmedia_bool cloud_flag)
{
    xmedia_s32 i;
    xmedia_bool flag_new = XMEDIA_TRUE;
    xmedia_bool is_bet_two_line = XMEDIA_FALSE;
    for (i = 0; i < ALG_MAX_TRACK_ID_NUM; i++) {
        if(track_id_array[i].flag_used == XMEDIA_TRUE) {
            if(track_id_array[i].track_id == cur_track_id){
                flag_new = XMEDIA_FALSE;
                *match_id_flag = XMEDIA_TRUE;
                track_id_array[i].last_match_time = current_time;
                *match_array_id = &track_id_array[i];
                break;
            }
        }
    }

    if (flag_new == XMEDIA_TRUE) {
        if (cloud_flag == XMEDIA_FALSE){
            xmedia_vector P = {cur_center_rect->x, cur_center_rect->y};
            xmedia_vector A = {svp_draw_line.line_x[0], svp_draw_line.line_y[0]};
            xmedia_vector B = {svp_draw_line.line_x[1], svp_draw_line.line_y[1]};
            xmedia_vector C = {svp_draw_line.line_x[2], svp_draw_line.line_y[2]};
            xmedia_vector D = {svp_draw_line.line_x[3], svp_draw_line.line_y[3]};
            //判断初始坐标是不是在两线之间，如果在两线之间，暂时不添加新的坐标
            is_bet_two_line = isBetweenTwoLines(P, A, B, C, D);
        }
        //云化的接口is_bet_two_line固定为false
        if (is_bet_two_line == XMEDIA_FALSE){
            for (i = 0;i < ALG_MAX_TRACK_ID_NUM; i++) {
                if(track_id_array[i].flag_used == XMEDIA_FALSE) {
                // 找到没使用的，赋值 ,break/return;
                    track_id_array[i].track_id = cur_track_id;
                    track_id_array[i].last_match_time = current_time;
                    track_id_array[i].flag_used = XMEDIA_TRUE;
                    memcpy(&track_id_array[i].center_rect, cur_center_rect, sizeof(xmedia_svp_center_rect));
                    break;
                }
            }

            if (i == ALG_MAX_TRACK_ID_NUM) {
                // 找不到 从0开始
                track_id_array[0].track_id = cur_track_id;
                track_id_array[0].last_match_time = current_time;
                track_id_array[0].flag_used = XMEDIA_TRUE;
                memcpy(&track_id_array[0].center_rect, cur_center_rect, sizeof(xmedia_svp_rect));
            }
        }
        else{
            SVP_TRACE(MODULE_DBG_NOTICE,"first point is between two line\n");
        }
    }
    return XMEDIA_SUCCESS;
}

//判断点是否在四边形的区域内
xmedia_bool isPointInQuadrilateral(xmedia_vector p, xmedia_svp_draw_rect_region svp_rect_region)
{
    xmedia_u32 x1 = svp_rect_region.rect_x[0];
    xmedia_u32 x2 = svp_rect_region.rect_x[1];
    xmedia_u32 x3 = svp_rect_region.rect_x[2];
    xmedia_u32 x4 = svp_rect_region.rect_x[3];

    xmedia_u32 y1 = svp_rect_region.rect_y[0];
    xmedia_u32 y2 = svp_rect_region.rect_y[1];
    xmedia_u32 y3 = svp_rect_region.rect_y[2];
    xmedia_u32 y4 = svp_rect_region.rect_y[3];

    xmedia_float region_center_x = (x1 + x2 + x3 + x4)*1.0/4;
    xmedia_float region_center_y = (y1 + y2 + y3 + y4)*1.0/4;

    Line l1 = {region_center_x,region_center_y, p.x, p.y};
    Line rect_l1 = {x1,y1,x2,y2};
    Line rect_l2 = {x2,y2,x3,y3};
    Line rect_l3 = {x3,y3,x4,y4};

    Line rect_l4 = {x4,y4,x1,y1};
    xmedia_s8 temp_rect_l1 = intersection(rect_l1, l1);
    xmedia_s8 temp_rect_l2 = intersection(rect_l2, l1);
    xmedia_s8 temp_rect_l3 = intersection(rect_l3, l1);
    xmedia_s8 temp_rect_l4 = intersection(rect_l4, l1);

    //判断是否在区域内
    if(temp_rect_l1 != 0 && temp_rect_l2 != 0 && temp_rect_l3 != 0 && temp_rect_l4 != 0)
    {
        return XMEDIA_TRUE;
    }else{
        return XMEDIA_FALSE;
    }
}

//非云化的客流量统计
xmedia_s32 xmedia_process_frame_svp_pass_flow_stat(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info)
{
    memset(&output_info->svp_result, 0x00, sizeof(xmedia_svp_detect_result_info));
    xmedia_s32 ret;
    time_t current_time;
    xmedia_s32 i = 0, m = 0;

    //更新目标框的首次出现时中心坐标
    xmedia_s32 x1, y1, x2, y2;
    xmedia_svp_center_rect cur_center_rect;
    xmedia_svp_track_id_array *match_id_center_rect_ptr=NULL;
    memset(&cur_center_rect, 0, sizeof(xmedia_svp_center_rect));
    {
        xmedia_svp_detect_result_info svp_result = {0};
        ret = xmedia_svp_process(handle, svp_src_img, &svp_result);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_svp_process failed\n");
            return XMEDIA_FAILURE;
        }
        //结果合并
        copy_result_data(&output_info->svp_result, svp_result);
    }

    current_time = time(NULL);
    if (output_info->svp_result.target_num > 0) {
        for (i = 0; i < output_info->svp_result.target_num; i++){
            //消除长时间未更新的id
            for (m = 0; m < ALG_MAX_TRACK_ID_NUM; m++) {
                if ((track_id_array[m].flag_used == XMEDIA_TRUE) && (current_time - track_id_array[m].last_match_time >= TRACK_ID_CLEAR_TIME)) {
                    track_id_array[m].flag_used = XMEDIA_FALSE;
                }
            }
            xmedia_bool match_id_flag = XMEDIA_FALSE;
            /* 将 (x1,y1,x2,y2) 表示法转换成 (x,y,w,h) 表示法 */
            x1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y2 / 2) * 2;

            cur_center_rect.x = (x1 + x2) / 2;
            cur_center_rect.y = (y1 + y2) / 2;
            xmedia_vector cur_center_point = {cur_center_rect.x, cur_center_rect.y};
            xmedia_bool point_is_in_rect = isPointInQuadrilateral(cur_center_point, input_info->svp_rect_region);
            // 如果目标框的中心点在四边形区域内，才更新坐标
            output_info->svp_result.targets[i].in_or_out = point_is_in_rect;

            if (point_is_in_rect == XMEDIA_TRUE){
                xmedia_bool cloud_flag = XMEDIA_FALSE;
                update_track_id_array(track_id_array, current_time, &cur_center_rect, output_info->svp_result.targets[i].tracker_id,
                    &match_id_flag, &match_id_center_rect_ptr, input_info->svp_draw_line, cloud_flag);
            }

            // id出现过才计算是不是越线
            if (match_id_flag == XMEDIA_TRUE) {
                xmedia_s32 is_intersect[2] = {-1,-1};
                for (m = 0; m < input_info->svp_draw_line.line_num; m++) {
                    Line standard_line = {input_info->svp_draw_line.line_x[2 * m], input_info->svp_draw_line.line_y[2 * m],
                        input_info->svp_draw_line.line_x[2*m + 1], input_info->svp_draw_line.line_y[2*m + 1]};
                    Line rect_line = {match_id_center_rect_ptr->center_rect.x, match_id_center_rect_ptr->center_rect.y,
                        cur_center_rect.x, cur_center_rect.y};
                    is_intersect[m] = intersection(rect_line, standard_line);
                }

                // 满足同时越两条线才算
                if (is_intersect[0] == 0 && is_intersect[1] == 0) {
                    xmedia_vector standard_direction = {(xmedia_float)input_info->svp_draw_line.line_direction_x[1] -
                                                        (xmedia_float)input_info->svp_draw_line.line_direction_x[0],
                                                        (xmedia_float)input_info->svp_draw_line.line_direction_y[1] -
                                                        (xmedia_float)input_info->svp_draw_line.line_direction_y[0]};
                    xmedia_vector cur_direction = {(xmedia_float)cur_center_rect.x -
                                                   (xmedia_float)match_id_center_rect_ptr->center_rect.x,
                                                   (xmedia_float)cur_center_rect.y -
                                                   (xmedia_float)match_id_center_rect_ptr->center_rect.y};
                    xmedia_double temp_v = dot_product(standard_direction, cur_direction);
                    //当id进入或者离开时，更新id中心点的最新位置，此时就只会计算一次越线
                    match_id_center_rect_ptr->center_rect.x = cur_center_rect.x;
                    match_id_center_rect_ptr->center_rect.y = cur_center_rect.y;
                    //正方向进入
                    if(temp_v > 0) {
                        output_info->svp_pass_flow_stat_result.enter_region_num_count++;
                    }
                    //反方向离开
                    if(temp_v < 0) {
                        output_info->svp_pass_flow_stat_result.leave_region_num_count++;
                    }
                }
            }
        }
    }
    return XMEDIA_SUCCESS;
}

//云化的客流量统计
xmedia_s32 xmedia_process_frame_svp_pass_flow_stat_cloud(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info)
{
    memset(&output_info->svp_result, 0x00, sizeof(xmedia_svp_detect_result_info));
    xmedia_s32 ret;
    time_t current_time;
    xmedia_s32 i = 0, m = 0;

    //更新目标框的首次出现时中心坐标
    xmedia_s32 x1, y1, x2, y2;
    xmedia_svp_center_rect cur_center_rect;
    xmedia_svp_draw_line ai_draw_line;
    xmedia_svp_track_id_array *match_array_id_ptr = NULL;
    memset(&cur_center_rect, 0, sizeof(xmedia_svp_center_rect));
    {
        xmedia_svp_detect_result_info svp_result;
        ret = xmedia_svp_process(handle, svp_src_img, &svp_result);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_ai_process failed");
            return XMEDIA_FAILURE;
        }
        //结果合并
        copy_result_data(&output_info->svp_result, svp_result);
    }

    current_time = time(NULL); 
    if (output_info->svp_result.target_num > 0) {
        for (i = 0; i < output_info->svp_result.target_num; i++) {
            //消除长时间未更新的id
            for (m = 0; m < ALG_MAX_TRACK_ID_NUM; m++) {
                if ((track_id_array_cloud[m].flag_used == XMEDIA_TRUE) && (current_time - track_id_array_cloud[m].last_match_time >= TRACK_ID_CLEAR_TIME)) {
                    track_id_array_cloud[m].flag_used = XMEDIA_FALSE;
                    track_id_array_cloud[m].enter_flag = XMEDIA_FALSE;
                    track_id_array_cloud[m].leave_flag = XMEDIA_FALSE;
                }
            }

            xmedia_bool match_id_flag = XMEDIA_FALSE;
            /* 将 (x1,y1,x2,y2) 表示法转换成 (x,y,w,h) 表示法 */
            x1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y2 / 2) * 2;
            cur_center_rect.x = (x1 + x2) / 2;
            cur_center_rect.y = (y1 + y2) / 2;
            //将云化传入的四边形的上沿线设置为判断进出的标准线
            ai_draw_line.line_x[0] = input_info->svp_rect_region.rect_x[0];
            ai_draw_line.line_y[0] = input_info->svp_rect_region.rect_y[0];
            ai_draw_line.line_x[1] = input_info->svp_rect_region.rect_x[1];
            ai_draw_line.line_y[1] = input_info->svp_rect_region.rect_y[1];

            xmedia_bool cloud_flag = XMEDIA_TRUE;
            update_track_id_array(track_id_array_cloud, current_time, &cur_center_rect, output_info->svp_result.targets[i].tracker_id,
                &match_id_flag, &match_array_id_ptr, ai_draw_line, cloud_flag);
            xmedia_s32 is_intersect_flag = -1;
            if(match_id_flag == XMEDIA_TRUE) {
                //如果id已经进入和离开过一次，则不再进行流量计数
                if (match_array_id_ptr->enter_flag == XMEDIA_FALSE || match_array_id_ptr->leave_flag == XMEDIA_FALSE) {
                    Line standard_line = {ai_draw_line.line_x[0],ai_draw_line.line_y[0],
                                          ai_draw_line.line_x[1],ai_draw_line.line_y[1]};
                    Line rect_line = {match_array_id_ptr->center_rect.x, match_array_id_ptr->center_rect.y, cur_center_rect.x, cur_center_rect.y};
                    is_intersect_flag = intersection(rect_line, standard_line);
                }
            }

            //满足越一条线
            if (is_intersect_flag == 0) {
                xmedia_vector standard_direction = {(xmedia_float)input_info->svp_draw_line.line_direction_x[1] -
                                                    (xmedia_float)input_info->svp_draw_line.line_direction_x[0],
                                                    (xmedia_float)input_info->svp_draw_line.line_direction_y[1] -
                                                    (xmedia_float)input_info->svp_draw_line.line_direction_y[0]};
                xmedia_vector cur_direction = {(xmedia_float)cur_center_rect.x -(xmedia_float)match_array_id_ptr->center_rect.x,
                                               (xmedia_float)cur_center_rect.y - (xmedia_float)match_array_id_ptr->center_rect.y};
                xmedia_double temp_v = dot_product(standard_direction, cur_direction);
                //当id进入或者离开时，更新id中心点的最新位置，此时就只会计算一次越线

                match_array_id_ptr->center_rect.x = cur_center_rect.x;
                match_array_id_ptr->center_rect.y = cur_center_rect.y;
                //正方向进入
                if (temp_v > 0) {
                    output_info->svp_pass_flow_stat_result.enter_region_num_count++;
                    match_array_id_ptr->enter_flag = XMEDIA_TRUE;
                }
                //反方向离开
                if (temp_v < 0) {
                    output_info->svp_pass_flow_stat_result.leave_region_num_count++;
                    match_array_id_ptr->leave_flag = XMEDIA_TRUE;
                }
            }
        }
    }
    return XMEDIA_SUCCESS;
}
