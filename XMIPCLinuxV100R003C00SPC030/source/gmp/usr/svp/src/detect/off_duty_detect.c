#include "off_duty_detect.h"

//判断某点是否在四边形内 并判断在哪一个内
xmedia_u32 is_in_rect(xmedia_s32 center_x,xmedia_s32 center_y, xmedia_svp_draw_rect_region svp_rect_region)
{
    for (xmedia_u32 i = 0; i < svp_rect_region.rect_num; i++)
    {
        xmedia_u32 x1 = svp_rect_region.rect_x[i*4];
        xmedia_u32 x2 = svp_rect_region.rect_x[i*4+1];
        xmedia_u32 x3 = svp_rect_region.rect_x[i*4+2];
        xmedia_u32 x4 = svp_rect_region.rect_x[i*4+3];

        xmedia_u32 y1 = svp_rect_region.rect_y[i*4];
        xmedia_u32 y2 = svp_rect_region.rect_y[i*4+1];
        xmedia_u32 y3 = svp_rect_region.rect_y[i*4+2];
        xmedia_u32 y4 = svp_rect_region.rect_y[i*4+3];

        xmedia_float region_center_x = (x1 + x2 + x3 + x4)*1.0/4;
        xmedia_float region_center_y = (y1 + y2 + y3 + y4)*1.0/4;

        Line l1 = {region_center_x,region_center_y,center_x,center_y};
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
            return i + 1;
        }
    }

    return 0;
}

xmedia_s32 xmedia_process_off_duty_detect(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_off_duty_input_info *input_info, xmedia_svp_off_duty_output_info *output_info)
{
    memset(&output_info->svp_result, 0x00, sizeof(xmedia_svp_detect_result_info));
    memset(&output_info->svp_off_duty_result, 0x00, sizeof(xmedia_svp_track_off_duty_info));
    xmedia_s32 ret;
    xmedia_s32 i = 0;
    //目标框的中心坐标
    xmedia_s32 x1, y1, x2, y2;
    xmedia_svp_center_rect cur_center_rect;
    {
        xmedia_svp_detect_result_info svp_result;
        ret = xmedia_svp_process(handle, svp_src_img, &svp_result);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_svp_process failed\n");
            return XMEDIA_FAILURE;
        }
        //结果合并
        copy_result_data(&output_info->svp_result, svp_result);
    }

    if (output_info->svp_result.target_num > 0) {
        for (i = 0; i < output_info->svp_result.target_num; i++){
            /* 将 (x1,y1,x2,y2) 表示法转换成 (x,y,w,h) 表示法 */
            x1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x1 / 2) * 2;
            y1 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y1 / 2) * 2;
            x2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.x2 / 2) * 2;
            y2 = (xmedia_s32)roundf(output_info->svp_result.targets[i].rect.y2 / 2) * 2;

            cur_center_rect.x = (x1 + x2) / 2;
            cur_center_rect.y = (y1 + y2) / 2;
            //判断目标在哪个区域内，返回区域号，如果没有在任何区域内，则返回0
            xmedia_s32 region_num = is_in_rect(cur_center_rect.x,  cur_center_rect.y, input_info->svp_rect_region);
            if (region_num != 0){
                output_info->svp_result.targets[i].in_or_out = XMEDIA_TRUE;
                output_info->svp_off_duty_result.svp_region[region_num - 1].region_target_num++;
            }
        }
    }
    return XMEDIA_SUCCESS;
}
