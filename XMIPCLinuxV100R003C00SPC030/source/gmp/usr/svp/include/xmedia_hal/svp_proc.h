#ifndef __SVP_PROC_H__
#define __SVP_PROC_H__

#include "xmedia_svp.h"
#include "svp_comm.h"
#include "xmedia_npu.h"
#include "face_recognition.h"
#include "video_attribute_nn.h"
#include "gesture_recognition.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SVP_STRING_LEN_256 256
#define SVP_STRING_LEN_64 64
#define SVP_STRING_LEN_32 32
#define SVP_STRING_LEN_16 16
#define SVP_STRING_LEN_8  8
#define SVP_STRING_LEN_3  3

typedef struct {
    xmedia_char alg_type[SVP_STRING_LEN_16];
    xmedia_char input_format[SVP_STRING_LEN_8];
    xmedia_char model_type[SVP_STRING_LEN_8];
    xmedia_char low_bitrate[SVP_STRING_LEN_64];
    xmedia_char advance_isp[SVP_STRING_LEN_16];
} svp_base_proc_info;

typedef struct {
    xmedia_char input_format[SVP_STRING_LEN_8];
    xmedia_char model_type[SVP_STRING_LEN_8];
} svp_base_fr_proc_info;


typedef struct {
    xmedia_char region_rect[SVP_STRING_LEN_256];
} svp_roi_proc_info;

typedef struct {
    xmedia_u32 handle_num;
    xmedia_bool handle_flag[XMEDIA_SVP_MAX_GROUP_NUM];
    xmedia_float framerate;                  // 帧率
    xmedia_float frm_cnt;                    // 每秒的帧数
    xmedia_u64 last_frm_time;                // 上一次处理时间
    xmedia_u64 cur_time;                     // 当前时间
} xmedia_svp_dbg_info;

typedef struct {
    xmedia_u32  buff_len_total;
    xmedia_u32  remain_buf;
    xmedia_char *vir_addr;
} svp_proc_info;

xmedia_void detect_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void detect_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void fr_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void fr_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void fva_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void fva_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void lpr_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void lpr_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void vehicle_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void vehicle_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void gesture_proc_update_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_void gesture_proc_unupdate_info(xmedia_bool is_create, xmedia_s32 index, xmedia_svp_dbg_info *dbg_info);
xmedia_s32 svp_init_proc(xmedia_void);
xmedia_void svp_deinit_proc(xmedia_void);

#ifdef __cplusplus
}
#endif

#endif
