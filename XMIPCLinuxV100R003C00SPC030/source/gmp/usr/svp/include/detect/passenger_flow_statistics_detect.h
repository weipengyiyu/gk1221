#ifndef __PASSENGER_FLOW_STATISTICS_DETECT__
#define __PASSENGER_FLOW_STATISTICS_DETECT__

#include "svp_comm.h"
#include "yolov5.h"
#include "svp_bytetracker.h"
#include "svp_movement.h"

#ifdef __cplusplus
extern "C" {
#endif

// 客流量统计初始id数组大小
#define ALG_MAX_TRACK_ID_NUM 50
// 客流量统计更新id数组的时间
#define TRACK_ID_CLEAR_TIME 7

typedef struct {
    xmedia_s32 track_id;     // 原始id
    xmedia_bool flag_used;   // 是否使用
    xmedia_svp_rect rect;    // id首次出现时坐标
    xmedia_svp_center_rect center_rect; // id首次出现时中心坐标
    time_t last_match_time;  // id最近一次出现时间
    xmedia_bool enter_flag;  // 云化时判断此id是否已经进入过一次
    xmedia_bool leave_flag;  // 云化时判断此id是否已经离开过一次
} xmedia_svp_track_id_array;

//非云化的客流量统计
xmedia_s32 xmedia_process_frame_svp_pass_flow_stat(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info);

//云化的客流量统计
xmedia_s32 xmedia_process_frame_svp_pass_flow_stat_cloud(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info);

#ifdef __cplusplus
}
#endif

#endif
