#include "boundary_detect.h"

//越界侦测优化
#define HISTORY_POINT_NUM 30
typedef struct {
    xmedia_s32 last_vec_x[HISTORY_POINT_NUM];
    xmedia_s32 last_vec_y[HISTORY_POINT_NUM];
    xmedia_u8 last_vec_size;
} pass_history_point_info;

pass_history_point_info g_pass_history_point_info[XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM];
xmedia_svp_boundary_output_info g_temp_output_info[MAX_REGION_NUM];

// 函数用来判断三条边是否构成三角形（这里用来判断是否共线）
xmedia_bool isTriangle(xmedia_float a, xmedia_float b, xmedia_float c) {
    return a + b > c && a + c > b && b + c > a;
}

// 计算两点之间的距离
xmedia_float distance(xmedia_float x1, xmedia_float x2, xmedia_float y1, xmedia_float y2) {
    return sqrt(pow(x2 - x1, 2) + pow(y2 - y1, 2));
}

// 判断两条线段是否共线
xmedia_s32 areCollinear(Line l1, Line l2) {
    // 计算斜率
    xmedia_float slope1 = (l1.y2 - l1.y1) / (l1.x2 - l1.x1);
    xmedia_float slope2 = (l2.y2 - l2.y1) / (l2.x2 - l2.x1);

    // 如果斜率相等并且3点不构成三角形，则认为共线
    xmedia_float a = distance(l1.x1, l2.x2, l1.y1, l2.y2);
    xmedia_float b = distance(l2.x1, l2.x2, l2.y1, l2.y2);
    xmedia_float c = distance(l1.x1, l2.x1, l1.y1, l2.y1);
    if (slope1 == slope2 && !isTriangle(a, b, c)) {
        return 1;
    }
    return 0;
}

//周界检测时判断某点是否在多边形内 并判断在哪一个内
xmedia_u32 is_in_rect_boundary(xmedia_s32 center_x,xmedia_s32 center_y, xmedia_svp_draw_rect_region svp_rect_region)
{
    xmedia_u32 intersection_point_num = 0, intersection_point_num_up = 0, intersection_point_num_down = 0;
    // Line rect_l1, rect_l2, rect_l3, rect_l4, rect_l5, rect_l6;
    xmedia_u32 x1, x2, x3, x4, x5, x6;
    xmedia_u32 y1, y2, y3, y4, y5, y6;
    xmedia_u32 region_right_x, region_right_y;
    // Line l1;
    for (xmedia_u32 i = 0; i < svp_rect_region.rect_num; i++)
    {
        intersection_point_num = 0;
        x1 = svp_rect_region.rect_x[i*6];
        x2 = svp_rect_region.rect_x[i*6 + 1];
        x3 = svp_rect_region.rect_x[i*6 + 2];
        x4 = svp_rect_region.rect_x[i*6 + 3];

        y1 = svp_rect_region.rect_y[i*6];
        y2 = svp_rect_region.rect_y[i*6 + 1];
        y3 = svp_rect_region.rect_y[i*6 + 2];
        y4 = svp_rect_region.rect_y[i*6 + 3];

        region_right_x = 640;
        region_right_y = center_y;

        Line l1 = {center_x, center_y, region_right_x, region_right_y};
        Line l1_down = {center_x, center_y - 2, region_right_x, region_right_y - 2};
        Line l1_up = {center_x, center_y + 2, region_right_x, region_right_y + 2};

        Line rect_l1 = {x1, y1, x2, y2};
        Line rect_l2 = {x2, y2, x3, y3};
        Line rect_l3 = {x3, y3, x4, y4};

        //通过判断目标中心点向右发射的线段与区域的每条线的交点个数来判断目标的位置，奇数歌交点在区域内部，偶数个交点在区域外部
        //考虑特殊的情况，在中心点上下两像素的位置各发射一条线段，当这两条线段与区域各个线的交点个数都减少时
        //证明此时处于特殊的位置，需要把中心点的线段交点个数减1
        if (intersection(rect_l1, l1) == 0 && areCollinear(rect_l1, l1) == 0) intersection_point_num++;
        if (intersection(rect_l2, l1) == 0 && areCollinear(rect_l2, l1) == 0) intersection_point_num++;
        if (intersection(rect_l3, l1) == 0 && areCollinear(rect_l3, l1) == 0) intersection_point_num++;

        if (intersection(rect_l1, l1_down) == 0 && areCollinear(rect_l1, l1_down) == 0) intersection_point_num_down++;
        if (intersection(rect_l2, l1_down) == 0 && areCollinear(rect_l2, l1_down) == 0) intersection_point_num_down++;
        if (intersection(rect_l3, l1_down) == 0 && areCollinear(rect_l3, l1_down) == 0) intersection_point_num_down++;

        if (intersection(rect_l1, l1_up) == 0 && areCollinear(rect_l1, l1_up) == 0) intersection_point_num_up++;
        if (intersection(rect_l2, l1_up) == 0 && areCollinear(rect_l2, l1_up) == 0) intersection_point_num_up++;
        if (intersection(rect_l3, l1_up) == 0 && areCollinear(rect_l3, l1_up) == 0) intersection_point_num_up++;
        if (svp_rect_region.region_edge_num[i] == 4){
            Line rect_l4 = {x4, y4, x1, y1};
            if (intersection(rect_l4, l1) == 0 && areCollinear(rect_l4, l1) == 0) intersection_point_num++;
            if (intersection(rect_l4, l1_down) == 0 && areCollinear(rect_l4, l1_down) == 0) intersection_point_num_down++;
            if (intersection(rect_l4, l1_up) == 0 && areCollinear(rect_l4, l1_up) == 0) intersection_point_num_up++;
        }
        else if (svp_rect_region.region_edge_num[i] == 5){
            x5 = svp_rect_region.rect_x[i*6 + 4];
            y5 = svp_rect_region.rect_y[i*6 + 4];
            Line rect_l4 = {x4, y4, x5, y5};
            Line rect_l5 = {x5, y5, x1, y1};

            if (intersection(rect_l4, l1) == 0 && areCollinear(rect_l4, l1) == 0) intersection_point_num++;
            if (intersection(rect_l5, l1) == 0 && areCollinear(rect_l5, l1) == 0) intersection_point_num++;

            if (intersection(rect_l4, l1_down) == 0 && areCollinear(rect_l4, l1_down) == 0) intersection_point_num_down++;
            if (intersection(rect_l5, l1_down) == 0 && areCollinear(rect_l5, l1_down) == 0) intersection_point_num_down++;

            if (intersection(rect_l4, l1_up) == 0 && areCollinear(rect_l4, l1_up) == 0) intersection_point_num_up++;
            if (intersection(rect_l5, l1_up) == 0 && areCollinear(rect_l5, l1_up) == 0) intersection_point_num_up++;
        }else if (svp_rect_region.region_edge_num[i] == 6){
            x5 = svp_rect_region.rect_x[i*6 + 4];
            y5 = svp_rect_region.rect_y[i*6 + 4];
            x6 = svp_rect_region.rect_x[i*6 + 5];
            y6 = svp_rect_region.rect_y[i*6 + 5];
            Line rect_l4 = {x4, y4, x5, y5};
            Line rect_l5 = {x5, y5, x6, y6};
            Line rect_l6 = {x6, y6, x1, y1};

            if (intersection(rect_l4, l1) == 0 && areCollinear(rect_l4, l1) == 0) intersection_point_num++;
            if (intersection(rect_l5, l1) == 0 && areCollinear(rect_l5, l1) == 0) intersection_point_num++;
            if (intersection(rect_l6, l1) == 0 && areCollinear(rect_l6, l1) == 0) intersection_point_num++;

            if (intersection(rect_l4, l1_down) == 0 && areCollinear(rect_l4, l1_down) == 0) intersection_point_num_down++;
            if (intersection(rect_l5, l1_down) == 0 && areCollinear(rect_l5, l1_down) == 0) intersection_point_num_down++;
            if (intersection(rect_l6, l1_down) == 0 && areCollinear(rect_l6, l1_down) == 0) intersection_point_num_down++;

            if (intersection(rect_l4, l1_up) == 0 && areCollinear(rect_l4, l1_up) == 0) intersection_point_num_up++;
            if (intersection(rect_l5, l1_up) == 0 && areCollinear(rect_l5, l1_up) == 0) intersection_point_num_up++;
            if (intersection(rect_l6, l1_up) == 0 && areCollinear(rect_l6, l1_up) == 0) intersection_point_num_up++;
        }
        if (intersection_point_num_down < intersection_point_num && intersection_point_num_up < intersection_point_num){
            intersection_point_num--;
        }

        //交点为奇数，则在区域内部，偶数，在区域外部
        if(intersection_point_num % 2 != 0)
        {
            return i + 1;
        }
    }

    return 0;
}

//更新历史坐标
xmedia_s32 xmedia_update_last_point_vec(xmedia_svp_boundary_output_info *output_info,
    xmedia_u32 id, xmedia_s32 center_x, xmedia_s32 center_y)
{
    xmedia_u32 temp_size = g_pass_history_point_info[id].last_vec_size;
    if(temp_size < HISTORY_POINT_NUM)
    {
        g_pass_history_point_info[id].last_vec_x[temp_size] = center_x;
        g_pass_history_point_info[id].last_vec_y[temp_size] = center_y;
        g_pass_history_point_info[id].last_vec_size++;
    }
    else
    {
        //整体平移
        for (xmedia_u8 t = 0; t < HISTORY_POINT_NUM - 1; t++)
        {
            g_pass_history_point_info[id].last_vec_x[t] = g_pass_history_point_info[id].last_vec_x[t+1];
            g_pass_history_point_info[id].last_vec_y[t] = g_pass_history_point_info[id].last_vec_y[t+1];
        }
        g_pass_history_point_info[id].last_vec_x[HISTORY_POINT_NUM-1] = center_x;
        g_pass_history_point_info[id].last_vec_y[HISTORY_POINT_NUM-1] = center_y;
    }

    //计算方向
    xmedia_u32 size;
    if(temp_size < MAX_RESERVE_POINT_NUM) size = g_pass_history_point_info[id].last_vec_size;
    else size = MAX_RESERVE_POINT_NUM;

    //计算坐标均值
    xmedia_s32 sum_x = 0;
    xmedia_s32 sum_y = 0;
    for (xmedia_u8 t = 0; t < size; t++)
    {
        sum_x += g_pass_history_point_info[id].last_vec_x[t];
        sum_y += g_pass_history_point_info[id].last_vec_y[t];
    }

    if(size > 0)
    {
        output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[id].last_x = sum_x/size;
        output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[id].last_y = sum_y/size;
    }
    else
    {
        output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[id].last_x = center_x;
        output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[id].last_y = center_y;
    }

    return XMEDIA_SUCCESS;
}

//越界侦测
xmedia_s32 xmedia_update_pass_boundary_info(xmedia_svp_boundary_input_info *input_info,
    xmedia_svp_boundary_output_info *output_info)
{
    // 数组置0 该数组用于记录本次更新中哪些索引有被访问
    memset(&output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec, 0,
        sizeof(output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec));
    memset(&output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec, 0,
        sizeof(output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec));

    xmedia_s32 x1, y1, x2, y2;

    if (output_info->svp_result.target_num > 0)
    {
        for (xmedia_u8 i = 0; i < output_info->svp_result.target_num; i++)
        {
            /* 将 (x1,y1,x2,y2) 表示法转换成 (x,y,w,h) 表示法 */
            x1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y2 / 2) * 2;

            xmedia_s32 center_x = (x1 + x2) / 2;
            xmedia_s32 center_y = (y1 + y2) / 2;

            xmedia_u8 first_no_use_id = 0;
            xmedia_u8 add_new_id = 0;

            //将该tracker_id 加入跟踪信息记录数组/记录表 记录情况
            //遍历每一个记录 查找是否存在该id，如果存在，则信息增加该值 更新处理
            for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
            {
                if(0 == output_info->boundary_result.svp_pass_boundary_info.track_use_vec[t]) continue;

                //查找是否存在该id 如果存在 则更新 在自己创建的集合中找一下这个数据 找不到说明是首次添加
                if(output_info->boundary_result.svp_pass_boundary_info.track_id_vec[t] == output_info->svp_result.targets[i].tracker_id &&
                    output_info->boundary_result.svp_pass_boundary_info.class_vec[t] == output_info->svp_result.targets[i].class_type)
                {
                     //如果存在则+1  跟踪的数目加1 同时更新track_use_now_pixel_vec  表征该次数组发生了更新
                    output_info->boundary_result.svp_pass_boundary_info.track_num_vec[t]++;
                    output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec[t] = 1;

                    //记录该检测结果已经更新进边界信息中
                    add_new_id = 1;
                    //loss置0
                    output_info->boundary_result.svp_pass_boundary_info.track_num_loss_vec[t] = 0;

                    xmedia_update_last_point_vec(output_info,t,center_x,center_y);

                    //当前目标上一次坐标
                    xmedia_float last_x = output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[t].last_x;
                    xmedia_float last_y = output_info->boundary_result.svp_pass_boundary_info.pass_boundary_point_vec[t].last_y;

                    //计算差值  A是last  B是center
                    //c是line_x first D是second
                   xmedia_vector AB = {(xmedia_float)center_x - (xmedia_float)last_x,
                                       (xmedia_float)center_y - (xmedia_float)last_y};

                    //在三个里边判断与哪个相交
                    for (xmedia_u8 m = 0; m < input_info->svp_draw_line.line_num; m++)
                    {
                        Line l2 = {input_info->svp_draw_line.line_x[2 * m], input_info->svp_draw_line.line_y[2 * m],
                                   input_info->svp_draw_line.line_x[2*m + 1], input_info->svp_draw_line.line_y[2*m + 1]};

                        //增加边框跨越检测
                        xmedia_u8 temp = -1;
                        if(0 == input_info->svp_line_thresh.process_method)
                        {
                            Line rect_l1 = {x1,y1,x2,y1};
                            Line rect_l2 = {x2,y1,x2,y2};
                            Line rect_l3 = {x2,y2,x1,y2};
                            Line rect_l4 = {x1,y2,x1,y1};
                            xmedia_u8 temp_rect_l1 = intersection(rect_l1, l2);
                            xmedia_u8 temp_rect_l2 = intersection(rect_l2, l2);
                            xmedia_u8 temp_rect_l3 = intersection(rect_l3, l2);
                            xmedia_u8 temp_rect_l4 = intersection(rect_l4, l2);

                            //更新状态
                            if(0 == temp_rect_l1 || 0 == temp_rect_l2 || 0 == temp_rect_l3 || 0 == temp_rect_l4)
                            {
                                temp = 0;
                            }
                        }

                        if(temp == 0)
                        {
                            xmedia_vector direction = {(xmedia_float)input_info->svp_draw_line.line_direction_x[2*m + 1] -
                                                       (xmedia_float)input_info->svp_draw_line.line_direction_x[2*m],
                                                       (xmedia_float)input_info->svp_draw_line.line_direction_y[2*m + 1] -
                                                       (xmedia_float)input_info->svp_draw_line.line_direction_y[2*m]};
                            xmedia_double temp_v = dot_product(direction,AB);
                            if(temp_v > 0) output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[t] = 1;
                            if(temp_v < 0) output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[t] = 2;

                            output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec[t].id_status_vec[m] = 1;
                            output_info->boundary_result.svp_pass_boundary_info.pass_vec[t] = 1;
                        }
                        else
                        {
                            // output_info->boundary_result.ai_pass_boundary_info.pass_vec[t] = 0; //没有交集    在有目标的情况下
                        }
                    }
                }
            }
            //找一个空白数组 存储结果
            for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
            {
                if (0 == output_info->boundary_result.svp_pass_boundary_info.track_use_vec[t])
                {
                    first_no_use_id = t;
                    break;
                }
            }

            //如果不存在 则在数组里找个没有用的 增加该id
            //首次添加  在数组中查找没有使用过的id
            if(add_new_id == 0)
            {
                output_info->boundary_result.svp_pass_boundary_info.track_id_vec[first_no_use_id] = output_info->svp_result.targets[i].tracker_id;
                output_info->boundary_result.svp_pass_boundary_info.track_use_vec[first_no_use_id] = 1;  //置为1 说明使用过
                output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec[first_no_use_id] = 1;
                output_info->boundary_result.svp_pass_boundary_info.track_num_vec[first_no_use_id]++;
                //loss置0
                output_info->boundary_result.svp_pass_boundary_info.track_num_loss_vec[first_no_use_id] = 0;

                {
                    g_pass_history_point_info[first_no_use_id].last_vec_size = 0;
                    xmedia_update_last_point_vec(output_info,first_no_use_id,center_x,center_y);
                }

                {
                    //初始化
                    output_info->boundary_result.svp_pass_boundary_info.pass_vec[first_no_use_id] = 0;
                    if(0 == input_info->svp_line_thresh.process_method)
                    {
                        for (xmedia_u8 m = 0; m < input_info->svp_draw_line.line_num; m++)
                        {
                            Line l2 = {input_info->svp_draw_line.line_x[2 * m], input_info->svp_draw_line.line_y[2 * m],
                                       input_info->svp_draw_line.line_x[2*m + 1], input_info->svp_draw_line.line_y[2*m + 1]};
                            Line rect_l1 = {x1,y1,x2,y1};
                            Line rect_l2 = {x2,y1,x2,y2};
                            Line rect_l3 = {x2,y2,x1,y2};
                            Line rect_l4 = {x1,y2,x1,y1};
                            xmedia_u8 temp_rect_l1 = intersection(rect_l1, l2);
                            xmedia_u8 temp_rect_l2 = intersection(rect_l2, l2);
                            xmedia_u8 temp_rect_l3 = intersection(rect_l3, l2);
                            xmedia_u8 temp_rect_l4 = intersection(rect_l4, l2);
                            //更新状态
                            if(0 == temp_rect_l1 || 0 == temp_rect_l2 || 0 == temp_rect_l3 || 0 == temp_rect_l4)
                            {
                                output_info->boundary_result.svp_pass_boundary_info.pass_vec[first_no_use_id] = 1;
                                output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec[first_no_use_id].id_status_vec[m] = 1;
                            }
                        }
                    }
                }
                // //判断有没有跨越 如果存在交集 则说明在跨越 否则就没有跨越 但是需要添加到数组  一次不能判断方向 不报警
                output_info->boundary_result.svp_pass_boundary_info.class_vec[first_no_use_id] = output_info->svp_result.targets[i].class_type;

                output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[first_no_use_id] = 0;
            }
        }
    }

    //周界检测  刷新周界检测结果 如果当前没有更新 则将目标loss +1
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        if (1 != output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec[t]) {
                output_info->boundary_result.svp_pass_boundary_info.track_num_loss_vec[t] += 1;
        }
    }

    //刷新  如果丢失则清空数组
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        if(output_info->boundary_result.svp_pass_boundary_info.track_num_loss_vec[t] > 5 &&
            output_info->boundary_result.svp_pass_boundary_info.track_use_vec[t] != 0)
        {
            output_info->boundary_result.svp_pass_boundary_info.track_id_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.track_num_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.track_num_loss_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.track_use_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.track_use_now_pixel_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.pass_vec[t] = 0;
            output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[t] = 0;

            for(xmedia_u8 k = 0; k < MAX_LINE_NUM; k++)
            {
                output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec[t].id_status_vec[k] = 0;
            }
        }
    }

    //以线为统计单位的状态更新
    memset(&output_info->boundary_result.line_aim_info_vec, 0, sizeof(output_info->boundary_result.line_aim_info_vec));
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        //如果大于0 说明存在跨越
        if(output_info->boundary_result.svp_pass_boundary_info.pass_vec[t] > 0)
        {
            for(xmedia_u8 k = 0; k < MAX_LINE_NUM; k++)
            {
                if(output_info->boundary_result.svp_pass_boundary_info.pass_line_id_vec[t].id_status_vec[k] > 0)
                {
                    //判断与阈值是否一致
                    xmedia_u8 line_id = k;

                    output_info->boundary_result.line_aim_info_vec[line_id].pass_event = 1;

                    xmedia_u8 idx = output_info->boundary_result.line_aim_info_vec[line_id].size;
                    output_info->boundary_result.line_aim_info_vec[line_id].id_vec[idx] = t;

                    //区分一下人车
                    if (output_info->boundary_result.svp_pass_boundary_info.class_vec[t] == XMEDIA_SVP_CLASS_TYPE_PERSON)
                    {
                        output_info->boundary_result.line_aim_info_vec[line_id].id_person_vec[idx] = t;
                        output_info->boundary_result.line_aim_info_vec[line_id].person_num++;
                    }
                    if(output_info->boundary_result.svp_pass_boundary_info.class_vec[t] == XMEDIA_SVP_CLASS_TYPE_CAR)
                    {
                        output_info->boundary_result.line_aim_info_vec[line_id].id_car_vec[idx] = t;
                        output_info->boundary_result.line_aim_info_vec[line_id].car_num++;
                    }
                    //size +1
                    output_info->boundary_result.line_aim_info_vec[line_id].size++;
                    //如果阈值为0  只要越界就告警
                    if((0 == input_info->svp_line_thresh.direction_vec[line_id] &&
                        output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[t] != 0) ||
                        (0 != input_info->svp_line_thresh.direction_vec[line_id] &&
                        output_info->boundary_result.svp_pass_boundary_info.pass_vec_direction[t] ==
                        input_info->svp_line_thresh.direction_vec[line_id]))
                    {
                        output_info->boundary_result.line_aim_info_vec[line_id].warn_status = 1;
                    }
                }
            }
        }
    }

    return XMEDIA_SUCCESS;
}

//周界检测 非越界
xmedia_s32 xmedia_update_boundary_info(xmedia_svp_boundary_input_info *input_info, xmedia_svp_boundary_output_info *output_info)
{
    //数组置0 该数组用于记录本次更新中哪些索引有被访问
    memset(&output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec, 0,
        sizeof(output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec));
    xmedia_s32 x1, y1, x2, y2;

    if (output_info->svp_result.target_num > 0)
    {
        for (xmedia_u8 i = 0; i < output_info->svp_result.target_num; i++)
        {
            /* 将 (x1,y1,x2,y2) 表示法转换成 (x,y,w,h) 表示法 */
            x1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y2 / 2) * 2;

            //判断属于哪个框 采用面积法 如果面积比输入区域大 说明在外边 否则在内部
            xmedia_s32 center_x = (x1 + x2) / 2;
            xmedia_s32 center_y = (y1 + y2) / 2;

            //如果区域为空  则默认整个区域作为检测区域
            xmedia_u32 bool_in_id = 0;
            if(0 == input_info->svp_rect_region.rect_num)
            {
                bool_in_id = 1;
            }
            else if(0 == input_info->svp_boundary_thresh.process_method) //如果是车 采用中心
            {
                //车采用中心
                if(output_info->svp_result.targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_CAR)
                {
                    //以下是判断是否在区域面积内
                    //采用面积法判断中心点是否在四边形内 返回id区域编号值 从1开始
                    bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
                }

                //人采用底部
                if(output_info->svp_result.targets[i].class_type ==XMEDIA_SVP_CLASS_TYPE_PERSON)
                {
                    //底部
                    center_y = y2;
                    bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
                }
            }
            else if(1 == input_info->svp_boundary_thresh.process_method)    //1  车底部 人中心
            {
                //人采用底部
                if(output_info->svp_result.targets[i].class_type == XMEDIA_SVP_CLASS_TYPE_PERSON)
                {
                    //以下是判断是否在区域面积内
                    //采用面积法判断中心点是否在四边形内 返回id区域编号值 从1开始
                    bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
                }

                //车采用底部
                if(output_info->svp_result.targets[i].class_type ==XMEDIA_SVP_CLASS_TYPE_CAR)
                {
                    //底部
                    center_y = y2;
                    bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
                }
            }
            else if(2 == input_info->svp_boundary_thresh.process_method)  //都用中心
            {
                bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
            }
            else if(3 == input_info->svp_boundary_thresh.process_method)   //都用底部
            {
                //底部
                center_y = y2;
                bool_in_id = is_in_rect_boundary(center_x, center_y, input_info->svp_rect_region);
            }
            else  //按照边框
            {
                xmedia_u32 bool_in_1 = is_in_rect_boundary(x1, y1, input_info->svp_rect_region);
                xmedia_u32 bool_in_2 = is_in_rect_boundary(x2, y1, input_info->svp_rect_region);
                xmedia_u32 bool_in_3 = is_in_rect_boundary(x2, y2, input_info->svp_rect_region);
                xmedia_u32 bool_in_4 = is_in_rect_boundary(x1, y2, input_info->svp_rect_region);
                //判断四个是否一致
                xmedia_u32 same_id = 0;
                if(bool_in_1 != 0) same_id =bool_in_1;
                if(bool_in_2 != 0) same_id =bool_in_2;
                if(bool_in_3 != 0) same_id =bool_in_3;
                if(bool_in_4 != 0) same_id =bool_in_4;

                //判断四个是否相同
                if(0 == same_id) bool_in_id = 0;  //说明没有任何交集
                else
                {
                    if(bool_in_1 != 0) bool_in_id = bool_in_1;
                    else if(bool_in_2 != 0) bool_in_id = bool_in_2;
                    else if(bool_in_3 != 0) bool_in_id = bool_in_3;
                    else bool_in_id = bool_in_4;
                }
            }

            //如果目标不在区域内 则不计入统计 但并不马上置0  留到最后的loss判断 否则会一直跳 待定？
            if(0 == bool_in_id)
            {
                continue;
            }

            xmedia_u8 first_no_use_id = 0;
            xmedia_u8 add_new_id = 0;
            //将该tracker_id 加入跟踪信息记录数组/记录表 记录情况
            //遍历每一个记录 查找是否存在该id，如果存在，则信息增加该值 更新处理
            for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
            {
                //查找是否存在该id 如果存在 则更新
                if (output_info->boundary_result.svp_boundary_info[0].track_id_vec[t] == output_info->svp_result.targets[i].tracker_id &&
                    output_info->boundary_result.svp_boundary_info[0].class_vec[t] == output_info->svp_result.targets[i].class_type)
                {
                    //因为目标检测不区分区域  id不变 即使在id不变情况下 不在区域内的也不是有效的id
                    //判断当前目标所在的框id 与 上一帧是否相同
                    //如果是从区域外进入的
                    if (0 == output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t])
                    {
                        //之所以该部分不置0  是因为很容易出现跳动
                    }
                    else
                    {
                        //如果发生了区域切换 并且非0  则置跟踪数目置0
                        if (output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t] != bool_in_id)
                        {
                            //换区域 stay time置0
                            output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] = 0;
                        }
                    }

                    //记录当前id  并且更新到target中
                    output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t] = bool_in_id;

                    //如果存在则+1  跟踪的数目加1 同时更新track_use_now_pixel_vec  表征该次数组发生了更新
                    output_info->boundary_result.svp_boundary_info[0].track_num_vec[t]++;
                    output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec[t] = 1;
                    output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] = 1;

                    //记录该检测结果已经更新进边界信息中
                    add_new_id = 1;
                    //loss置0
                    output_info->boundary_result.svp_boundary_info[0].track_num_loss_vec[t] = 0;
                    break;
                }
            }

            //如果不存在 则在数组里找个没有用的 增加该id
            //首次添加  在数组中查找没有使用过的id
            if (add_new_id == 0)
            {
                xmedia_u8 temp_t;
                for (temp_t = 0; temp_t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; temp_t++)
                {
                    if (0 == output_info->boundary_result.svp_boundary_info[0].track_use_vec[temp_t])
                    {
                        first_no_use_id = temp_t;
                        break;
                    }
                }

                //判断当前目标所在的框id 与 上一帧是否相同
                //如果上一帧为0 说明在区域外
                if (0 == output_info->boundary_result.svp_boundary_info[0].boundary_region_id[first_no_use_id])
                {

                }
                else
                {
                    //如果发生区域更替 则跟踪数目等置0
                    if(output_info->boundary_result.svp_boundary_info[0].boundary_region_id[first_no_use_id] != bool_in_id)
                    {
                        //换区域 stay time置0
                        output_info->boundary_result.svp_boundary_info[0].track_num_vec[first_no_use_id] = 0;
                    }
                }

                output_info->boundary_result.svp_boundary_info[0].boundary_region_id[first_no_use_id] = bool_in_id;
                output_info->boundary_result.svp_boundary_info[0].track_id_vec[first_no_use_id] = output_info->svp_result.targets[i].tracker_id;
                output_info->boundary_result.svp_boundary_info[0].class_vec[first_no_use_id] = output_info->svp_result.targets[i].class_type;
                output_info->boundary_result.svp_boundary_info[0].track_use_vec[first_no_use_id] = 1;  //置为1 说明使用过
                output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec[first_no_use_id] = 1;
                output_info->boundary_result.svp_boundary_info[0].track_num_vec[first_no_use_id]++;
                output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[first_no_use_id] = 1;
                //loss置0
                output_info->boundary_result.svp_boundary_info[0].track_num_loss_vec[first_no_use_id] = 0;
            }
        }
    }

    //周界检测  刷新周界检测结果 如果当前没有更新 则将目标loss +1
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        //如果当前没有被访问 则loss加1
        if(1 != output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec[t])
        {
            output_info->boundary_result.svp_boundary_info[0].track_num_loss_vec[t] += 1;
        }
    }

    //刷新  如果丢失则清空数组
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        //loss大 但是存在track 5->0
        //在下面这个if语句中调整允许中间丢帧的数量
        if (output_info->boundary_result.svp_boundary_info[0].track_num_loss_vec[t] >
            input_info->svp_boundary_thresh.loss_count)
        {
            if(output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] > 2 &&
                output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] > 0)
            {
                //离开信号
                output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] = 2;
            }
            else
            {
                output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] = 0;
            }

            output_info->boundary_result.svp_boundary_info[0].track_id_vec[t] = 0;
            output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] = 0;
            output_info->boundary_result.svp_boundary_info[0].track_num_loss_vec[t] = 0;
            output_info->boundary_result.svp_boundary_info[0].track_use_vec[t] = 0;
            output_info->boundary_result.svp_boundary_info[0].track_use_now_pixel_vec[t] = 0;
            //不能置0 置0后离开将不知道是哪个区域 离开区域
            // output_info->boundary_result.svp_boundary_info.boundary_region_id[t] = 0;

            //是否入侵  入侵清0
            output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] = 0;

            output_info->boundary_result.svp_boundary_info[0].class_vec[t] = 0;
            output_info->boundary_result.svp_boundary_info[0].instrusion_warn_vec[t] = 0;  //告警清零

            //离开区域清0  合法停车
            output_info->boundary_result.svp_boundary_info[0].car_legal_parking_vec[t] = 0;

            //离开区域清0  徘徊状态清0
            output_info->boundary_result.svp_boundary_info[0].wandering_vec[t] = 0;

            //离开区域清0  逗留检测状态清0
            output_info->boundary_result.svp_boundary_info[0].stay_detection_vec[t] = 0;
        }
        else
        {
            if(output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] < 2)
            {
                // //只算边界部分
                // if(output_info->boundary_result.svp_boundary_info[0].track_boundary_or_in[t] == 1)
                // {
                    //进入区域
                    output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] = 1;
                // }
            }
            else
            {
                //都不符合
                output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] = 0;
            }
        }
    }

    //刷新跟踪的时间 也就是停留时间
    xmedia_u8 frame_rate = input_info->frame_rate;
    if(0 == frame_rate) frame_rate = 30;    //默认按照30帧算
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        output_info->boundary_result.svp_boundary_info[0].track_time_vec[t] =
            output_info->boundary_result.svp_boundary_info[0].track_num_vec[t]*1.0/frame_rate;
    }

    //以上都是以目标为对象的信息  加处理  以区域为对象  统计区域内的目标信息 20240229
    memset(&output_info->boundary_result.region_aim_info_vec,0,sizeof(output_info->boundary_result.region_aim_info_vec));
    for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
    {
        if (0 == output_info->boundary_result.svp_boundary_info[0].track_use_vec[t])
        {
            if(output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] == 2)
            {
                xmedia_u8 region_id = output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t];
                output_info->boundary_result.region_aim_info_vec[region_id-1].leave_region = 1;
            }
            continue;   //有效的才纳入
        }

        xmedia_u8 region_id = output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t];

        if(region_id > 0)
        {
            //将信息放入对应的region数组中
            xmedia_u8 size = output_info->boundary_result.region_aim_info_vec[region_id-1].size;
            output_info->boundary_result.region_aim_info_vec[region_id-1].id_vec[size] = region_id;

            //区分一下人车
            if (output_info->boundary_result.svp_boundary_info[0].class_vec[t] == XMEDIA_SVP_CLASS_TYPE_PERSON &&
                output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] > 0)
            {
                output_info->boundary_result.region_aim_info_vec[region_id-1].id_person_vec[size] = t;
                output_info->boundary_result.region_aim_info_vec[region_id-1].person_num++;
            }
            if (output_info->boundary_result.svp_boundary_info[0].class_vec[t] == XMEDIA_SVP_CLASS_TYPE_CAR &&
                output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] > 0)
            {
                output_info->boundary_result.region_aim_info_vec[region_id-1].id_car_vec[size] = t;
                output_info->boundary_result.region_aim_info_vec[region_id-1].car_num++;
            }

            //区域入侵
            if (output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] > 0) {
                output_info->boundary_result.region_aim_info_vec[region_id-1].instrusion_event = 1;
            }
            //进入区域
            if (1 == output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t])
            {
                //加时间判断 刚开始进入才算
                if(output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] < 2)
                {
                    output_info->boundary_result.region_aim_info_vec[region_id-1].enter_region = 1;
                }
            }
            //离开区域
            if (2 == output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t])
            {
                output_info->boundary_result.region_aim_info_vec[region_id-1].leave_region = 1;
                output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t] = 0;
            }
            //告警
            if (output_info->boundary_result.svp_boundary_info[0].instrusion_warn_vec[t] > 0) {
                output_info->boundary_result.region_aim_info_vec[region_id-1].warn_status = 1;
            }
            //非法停车
            if (output_info->boundary_result.svp_boundary_info[0].car_legal_parking_vec[t] > 0) {
                output_info->boundary_result.region_aim_info_vec[region_id-1].car_legal_parking = 1;
            }
            //徘徊检测
            if (output_info->boundary_result.svp_boundary_info[0].wandering_vec[t] > 0) {
                output_info->boundary_result.region_aim_info_vec[region_id-1].wandering_status = 1;
            }
            //逗留检测
            if (output_info->boundary_result.svp_boundary_info[0].stay_detection_vec[t] > 0) {
                output_info->boundary_result.region_aim_info_vec[region_id-1].stay_detection_status = 1;
            }
            size++;
        }
    }

    return XMEDIA_SUCCESS;
}

//周界检测类型 区域入侵事件判断 告警判断 进入区域 离开区域等
xmedia_s32 xmedia_svp_boundary_type_detect(xmedia_svp_boundary_input_info *input_info, xmedia_svp_boundary_output_info *output_info)
{
    if (output_info->svp_result.target_num > 0)
    {
        //遍历结果 去数组中找到对应信息
        for (xmedia_u8 i = 0; i < output_info->svp_result.target_num; i++)
        {
            for (xmedia_u8 t = 0; t < XMEDIA_SVP_BOUNDARY_MAX_AIM_NUM; t++)
            {
                //在数组 查找到对应的id
                if(output_info->boundary_result.svp_boundary_info[0].track_id_vec[t] == output_info->svp_result.targets[i].tracker_id &&
                    output_info->boundary_result.svp_boundary_info[0].class_vec[t] == output_info->svp_result.targets[i].class_type )
                {
                    //获取region的id
                    xmedia_u8 region_id = output_info->boundary_result.svp_boundary_info[0].boundary_region_id[t];

                    //检测1:区域入侵事件判断
                    if(0 != region_id)
                    {
                        //区域入侵事件 哪个区域入侵  一会在loss那清空
                        output_info->boundary_result.svp_boundary_info[0].instrusion_event_vec[t] = 1;
                        output_info->boundary_result.svp_boundary_info[0].aim_tupe_vec[t] = output_info->svp_result.targets[i].class_type;

                        output_info->boundary_result.region_aim_info_vec[region_id-1].instrusion_event = 1;
                    }

                    //检测2：告警判断 大于某个时间告警  这个时间一会配置传入
                    if (0 != region_id)
                    {
                        if(output_info->boundary_result.svp_boundary_info[0].track_time_vec[t] >= input_info->svp_boundary_thresh.stay_time[region_id-1])
                        {
                            output_info->boundary_result.svp_boundary_info[0].instrusion_warn_vec[t] = 1;
                            output_info->boundary_result.region_aim_info_vec[region_id-1].warn_status = 1;
                        }
                    }

                    // 检测3：徘徊检测 时间大于徘徊时间
                    if(0 != region_id)
                    {
                        if(output_info->boundary_result.svp_boundary_info[0].track_time_vec[t] >= input_info->svp_boundary_thresh.wandering_time[region_id-1])
                        {
                            output_info->boundary_result.svp_boundary_info[0].wandering_vec[t] = 1;
                            output_info->boundary_result.region_aim_info_vec[region_id-1].wandering_status = 1;
                        }
                        else
                        {
                            output_info->boundary_result.svp_boundary_info[0].wandering_vec[t] = 0;
                        }
                    }

                    //检测4：非法停车
                    if(0 != region_id)
                    {
                        if(XMEDIA_SVP_CLASS_TYPE_CAR == output_info->svp_result.targets[i].class_type)
                        {
                            if(output_info->boundary_result.svp_boundary_info[0].track_time_vec[t] >= input_info->svp_boundary_thresh.stay_car_time[region_id-1])
                            {
                                output_info->boundary_result.svp_boundary_info[0].car_legal_parking_vec[t] = 1;
                                output_info->boundary_result.region_aim_info_vec[region_id-1].car_legal_parking = 1;
                            }
                            else
                            {
                                output_info->boundary_result.svp_boundary_info[0].car_legal_parking_vec[t] = 0;
                            }
                        }
                    }

                    //检测5:逗留检测
                    if(0 != region_id)
                    {
                        if(output_info->boundary_result.svp_boundary_info[0].track_time_vec[t] >= input_info->svp_boundary_thresh.stay_detection_time[region_id-1])
                        {
                            output_info->boundary_result.svp_boundary_info[0].stay_detection_vec[t] = 1;
                            output_info->boundary_result.region_aim_info_vec[region_id-1].stay_detection_status = 1;
                        }
                        else
                        {
                            output_info->boundary_result.svp_boundary_info[0].stay_detection_vec[t] = 0;
                        }
                    }

                    //检测6：进入区域
                    if(0 != region_id)
                    {
                        if(output_info->boundary_result.svp_boundary_info[0].track_num_vec[t] < 2)
                        {
                            // *****进入区域*****
                            //只算边界部分
                            // if(output_info->boundary_result.svp_boundary_info[0].track_boundary_or_in[t] == 1)
                            // {
                                output_info->boundary_result.svp_boundary_info[0].enter_or_leave_vec[t] = 1;
                                output_info->boundary_result.region_aim_info_vec[region_id-1].enter_region = 1;
                            // }
                        }
                    }

                    //检测7:离开区域  这个要在loss地方实现
                    if(0 != region_id)
                    {

                    }

                    //检测8：人员聚集 这个是判断框内有多少目标  在外侧实现
                    // break;
                }
            }
        }
    }

    //检测8 人员聚集
    for(xmedia_u8 region_id = 0; region_id < input_info->svp_rect_region.rect_num; region_id++)
    {
        //人数大于阈值 就是人员聚集
        if(output_info->boundary_result.region_aim_info_vec[region_id].person_num >= input_info->svp_boundary_thresh.person_num[region_id])
        {
            // 人员聚集
            output_info->boundary_result.region_aim_info_vec[region_id].person_gathering = 1;
        }
        else
        {
            output_info->boundary_result.region_aim_info_vec[region_id].person_gathering = 0;
        }
    }

    //根据loss 释放报警 在这里还是之前释放 待定
    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_check_boundary_information(xmedia_svp_handle_info* handle_info,
    xmedia_svp_boundary_input_info *input_info, xmedia_svp_base_module *g_svp_module[])
{
    //合法性检查 判断要检测的目标类型
    if((input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_PERSON_ONLY) || (input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_CAR_ONLY)){
        if ((handle_info->g_aisdk_handle_vec[0] < 0) || (handle_info->g_aisdk_handle_vec[0] >= XMEDIA_SVP_MAX_GROUP_NUM)) {
            SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle_info->g_aisdk_handle_vec[0]);
            return XMEDIA_FAILURE;
        }
        if (g_svp_module[handle_info->g_aisdk_handle_vec[0]] == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle_info->g_aisdk_handle_vec[0]);
            return XMEDIA_FAILURE;
        }

        if ((input_info->run_type != XMEDIA_BOUNDARY_RECT_ONLY_TYPE) &&
                (input_info->run_type != XMEDIA_BOUNDARY_RECT_AND_LINE) &&
                (input_info->run_type != XMEDIA_BOUNDARY_LINE_TYPE)) {
            SVP_TRACE(MODULE_DBG_ERR, "run_type error!\n");
            return XMEDIA_FAILURE;
        }
    } else {
        if (input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_PERSON_CAR_AND) {
            if ((handle_info->g_aisdk_handle_vec[0] < 0) || (handle_info->g_aisdk_handle_vec[0] >= XMEDIA_SVP_MAX_GROUP_NUM)) {
                SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle_info->g_aisdk_handle_vec[0]);
                return XMEDIA_FAILURE;
            }
            if ((handle_info->g_aisdk_handle_vec[1] < 0) || (handle_info->g_aisdk_handle_vec[1] >= XMEDIA_SVP_MAX_GROUP_NUM)) {
                SVP_TRACE(MODULE_DBG_ERR, "handle2=%d, invalid! \n", handle_info->g_aisdk_handle_vec[1]);
                return XMEDIA_FAILURE;
            }
            if (g_svp_module[handle_info->g_aisdk_handle_vec[0]] == XMEDIA_NULL) {
                SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle_info->g_aisdk_handle_vec[0]);
                return XMEDIA_FAILURE;
            }
            if (g_svp_module[handle_info->g_aisdk_handle_vec[1]] == XMEDIA_NULL) {
                SVP_TRACE(MODULE_DBG_ERR, "process error. handle2=%d, invalid!\n", handle_info->g_aisdk_handle_vec[1]);
                return XMEDIA_FAILURE;
            }
            if ((input_info->run_type != XMEDIA_BOUNDARY_RECT_ONLY_TYPE) &&
                    (input_info->run_type != XMEDIA_BOUNDARY_RECT_AND_LINE) &&
                    (input_info->run_type != XMEDIA_BOUNDARY_LINE_TYPE)) {
                SVP_TRACE(MODULE_DBG_ERR, "run_type error!\n");
                return XMEDIA_FAILURE;
            }
        }else {
            SVP_TRACE(MODULE_DBG_ERR, "process set detect type!\n");
            return XMEDIA_FAILURE;
        }
    }

    if (input_info->run_type == XMEDIA_BOUNDARY_RECT_ONLY_TYPE || input_info->run_type == XMEDIA_BOUNDARY_RECT_AND_LINE) {
        if((input_info->svp_rect_region.rect_num < 0) || (input_info->svp_rect_region.rect_num > 3)){
            SVP_TRACE(MODULE_DBG_ERR, "rect num:%d error!\n", input_info->svp_rect_region.rect_num);
            return XMEDIA_FAILURE;
        }

        for(xmedia_u8 i = 0; i < input_info->svp_rect_region.rect_num * 4; i++)
        {
            if((input_info->svp_rect_region.rect_x[i] < 0) || (input_info->svp_rect_region.rect_x[i] > 640)){
                SVP_TRACE(MODULE_DBG_ERR, "rect x:%d, error!\n", input_info->svp_rect_region.rect_x[i]);
                return XMEDIA_FAILURE;
            }
            if((input_info->svp_rect_region.rect_y[i] < 0) ||(input_info->svp_rect_region.rect_y[i] > 640)){
                SVP_TRACE(MODULE_DBG_ERR, "rect y:%d, error!\n", input_info->svp_rect_region.rect_y[i]);
                return XMEDIA_FAILURE;
            }
        }

        for(xmedia_u8 i = 0; i < input_info->svp_rect_region.rect_num; i++)
        {
            for (xmedia_u8 j = 0; j < input_info->svp_rect_region.region_edge_num[i]; j++) {
                if(input_info->svp_rect_region.rect_y[i * 6 + j] < 2 || input_info->svp_rect_region.rect_y[i * 6 + j] > 358) {
                    SVP_TRACE(MODULE_DBG_ERR, "ai_rect_region: %d, rect_y: %d error! y must be in [2, 358]\n",
                        i, input_info->svp_rect_region.rect_y[i * 6 + j]);
                    return XMEDIA_FAILURE;
                }
            }
            if(input_info->svp_boundary_thresh.stay_time[i] < 0) {
                SVP_TRACE(MODULE_DBG_ERR, "stay_time, error!\n");
                return XMEDIA_FAILURE;
            }
            if (input_info->svp_boundary_thresh.stay_car_time[i] < 0) {
                SVP_TRACE(MODULE_DBG_ERR, "stay_car_time, error!\n");
                return XMEDIA_FAILURE;
            }
            if (input_info->svp_boundary_thresh.person_num[i] < 0) {
                SVP_TRACE(MODULE_DBG_ERR, "person num, error!\n");
                return XMEDIA_FAILURE;
            }
            if (input_info->svp_boundary_thresh.wandering_time[i] < 0) {
                SVP_TRACE(MODULE_DBG_ERR, "wandering_time, error!\n");
                return XMEDIA_FAILURE;
            }
            if (input_info->svp_boundary_thresh.stay_detection_time[i] < 0) {
                SVP_TRACE(MODULE_DBG_ERR, "stay_detection_time, error!\n");
                return XMEDIA_FAILURE;
            }
        }
    }

    if (input_info->run_type == XMEDIA_BOUNDARY_LINE_TYPE || input_info->run_type == XMEDIA_BOUNDARY_RECT_AND_LINE) {
        if ((input_info->svp_draw_line.line_num < 1) || (input_info->svp_draw_line.line_num > 3)) {
            SVP_TRACE(MODULE_DBG_ERR, "line num:%d error!\n", input_info->svp_draw_line.line_num);
            return XMEDIA_FAILURE;
        }

        for (xmedia_u8 i = 0;i < input_info->svp_draw_line.line_num * 2;i++)
        {
            if ((input_info->svp_draw_line.line_x[i] < 0) || (input_info->svp_draw_line.line_x[i] > 640)) {
                SVP_TRACE(MODULE_DBG_ERR, "line x:%d, error!\n", input_info->svp_draw_line.line_x[i]);
                return XMEDIA_FAILURE;
            }
            if ((input_info->svp_draw_line.line_y[i] < 0) || (input_info->svp_draw_line.line_y[i] > 640)) {
                SVP_TRACE(MODULE_DBG_ERR, "line y:%d, error!\n", input_info->svp_draw_line.line_y[i]);
                return XMEDIA_FAILURE;
            }
            if ((input_info->svp_draw_line.line_direction_x[i] < 0) || (input_info->svp_draw_line.line_direction_x[i] > 640)) {
                SVP_TRACE(MODULE_DBG_ERR, "line direction x:%d, error!\n", input_info->svp_draw_line.line_direction_x[i]);
                return XMEDIA_FAILURE;
            }
            if ((input_info->svp_draw_line.line_direction_y[i] < 0) || (input_info->svp_draw_line.line_direction_y[i] > 640)) {
                SVP_TRACE(MODULE_DBG_ERR, "line direction y:%d, error!\n", input_info->svp_draw_line.line_direction_y[i]);
                return XMEDIA_FAILURE;
            }
        }

        for(xmedia_u8 i = 0; i < input_info->svp_draw_line.line_num; i++)
        {
            if((input_info->svp_line_thresh.direction_vec[i] < 0) || (input_info->svp_line_thresh.direction_vec[i] > 2)) {
                SVP_TRACE(MODULE_DBG_ERR, "line set direction, error!\n");
                return XMEDIA_FAILURE;
            }
        }
    }

    return XMEDIA_SUCCESS;
}

//单帧跟踪处理
xmedia_s32 xmedia_process_frame_svp_boundary(xmedia_svp_handle_info* handle_info, xmedia_svp_input_image svp_src_img,
    xmedia_svp_boundary_input_info *input_info,xmedia_svp_boundary_output_info *output_info)
{
    memset(&output_info->svp_result, 0x00, sizeof(xmedia_svp_detect_result_info));

    xmedia_s32 ret;

    /*单独 人 或者 单独 车*  在串行的时候也会走这里*/
    if(-1 != handle_info->g_aisdk_handle_vec[0] && (input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_PERSON_ONLY ||
        input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_CAR_ONLY || input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_PERSON_CAR_AND))
    {
        xmedia_svp_detect_result_info svp_result;
        ret = xmedia_svp_process(handle_info->g_aisdk_handle_vec[0], &svp_src_img, &svp_result);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_svp_process failed");
            return XMEDIA_FAILURE;
        }
        //结果合并
        copy_result_data(&output_info->svp_result, svp_result);
    }

    /* 人车串行 */
    if (-1 != handle_info->g_aisdk_handle_vec[1] && input_info->detect_type == XMEDIA_SVP_CLASS_TYPE_PERSON_CAR_AND)
    {
        //第二个模型
        xmedia_svp_detect_result_info svp_result_second;
        ret = xmedia_svp_process(handle_info->g_aisdk_handle_vec[1], &svp_src_img, &svp_result_second);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_svp_process \n");
            return XMEDIA_FAILURE;
        }

        copy_result_data(&output_info->svp_result, svp_result_second);
    }

    // ==========周界检测
    // 给track_id 加个1 这样在周界初始化时候可以都初始为0  以判断是否
    for (xmedia_u32 i = 0; i < output_info->svp_result.target_num; i++)
    {
        output_info->svp_result.targets[i].tracker_id += 1;
    }

    if(input_info->run_type == XMEDIA_BOUNDARY_RECT_ONLY_TYPE || input_info->run_type == XMEDIA_BOUNDARY_RECT_AND_LINE)
    {
        //m每个单独跑 以此支持交集区域
        for(xmedia_u8 id = 0; id < input_info->svp_rect_region.rect_num; id++)
        {
            xmedia_svp_boundary_input_info temp_input_info;
            memcpy(&temp_input_info, input_info, sizeof(xmedia_svp_boundary_input_info));

            //移动区域的位置 把输入的区域全部变成0输入
            {
                temp_input_info.svp_boundary_thresh.stay_time[0] = input_info->svp_boundary_thresh.stay_time[id];
                temp_input_info.svp_boundary_thresh.wandering_time[0] = input_info->svp_boundary_thresh.wandering_time[id];
                temp_input_info.svp_boundary_thresh.stay_detection_time[0] = input_info->svp_boundary_thresh.stay_detection_time[id];
                temp_input_info.svp_boundary_thresh.stay_car_time[0] = input_info->svp_boundary_thresh.stay_car_time[id];
                temp_input_info.svp_boundary_thresh.person_num[0] = input_info->svp_boundary_thresh.person_num[id];
                temp_input_info.svp_boundary_thresh.process_method = input_info->svp_boundary_thresh.process_method;
                //xmedia_ai_draw_rect_region
                temp_input_info.svp_rect_region.rect_num = 1;
                temp_input_info.svp_rect_region.region_edge_num[0] = input_info->svp_rect_region.region_edge_num[id];
                for (xmedia_u8 t = 0; t < 6; t++)
                {
                    temp_input_info.svp_rect_region.rect_x[t] = input_info->svp_rect_region.rect_x[6*id + t];
                    temp_input_info.svp_rect_region.rect_y[t] = input_info->svp_rect_region.rect_y[6*id + t];
                }
            }

            //周界检测 要以类型+track_id 两个一起当做唯一标签才可以
            memcpy(&g_temp_output_info[id].svp_result, &output_info->svp_result, sizeof(xmedia_svp_detect_result_info));
            ret = xmedia_update_boundary_info(&temp_input_info, &g_temp_output_info[id]);
            if (ret != XMEDIA_SUCCESS) {
                SVP_TRACE(MODULE_DBG_ERR, "xmedia_update_boundary_info error\n" );
                return XMEDIA_FAILURE;
            }
            xmedia_svp_boundary_type_detect(&temp_input_info, &g_temp_output_info[id]);
            //结果合并进去
            //结果copy到输出变量中
            memcpy(&output_info->boundary_result.region_aim_info_vec[id], &g_temp_output_info[id].boundary_result.region_aim_info_vec[0],
                sizeof(xmedia_svp_region_aim_info));
            memcpy(&output_info->boundary_result.svp_boundary_info[id], &g_temp_output_info[id].boundary_result.svp_boundary_info[0],
                sizeof(xmedia_svp_track_boundary_info));
        }
    }

    if(input_info->run_type == XMEDIA_BOUNDARY_LINE_TYPE || input_info->run_type == XMEDIA_BOUNDARY_RECT_AND_LINE)
    {
        //==========跨越侦测
        ret = xmedia_update_pass_boundary_info(input_info,output_info);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_update_pass_boundary_info error\n");
            return XMEDIA_FAILURE;
        }
    }

    return XMEDIA_SUCCESS;
}
