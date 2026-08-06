/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#ifndef __XMEDIA_VDEC_H__
#define __XMEDIA_VDEC_H__

#include "common.h"
#include "xmedia_vb.h"
#include "xmedia_video_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

typedef enum {
    XMEDIA_VDEC_SEND_MODE_STREAM = 0,
    XMEDIA_VDEC_SEND_MODE_FRAME,
    XMEDIA_VDEC_SEND_MODE_MAX
} xmedia_vdec_send_mode;

typedef struct {
    xmedia_u32 max_chan_num;
    xmedia_u32 max_pic_width;
    xmedia_u32 max_pic_height;
    xmedia_u32 min_pic_width;
    xmedia_u32 min_pic_height;
    xmedia_video_vb_source vb_src;
} xmedia_vdec_mod_param;

typedef struct
{
    xmedia_bool enable;
    xmedia_u32 max_userdata_size; /* unit in byte, (0, 65536] */
} xmedia_vdec_userdata_attr;

typedef struct
{
    xmedia_bool enable;
    xmedia_u32 line_cnt; /* low-latency line numbers */
} xmedia_vdec_lowdelay_attr;

typedef struct {
    xmedia_payload_type vdec_type;
    xmedia_vdec_send_mode send_mode;
    xmedia_u32 pic_width;
    xmedia_u32 pic_height;
    xmedia_u32 stream_buf_size;
    xmedia_u32 frame_buf_size; /* vb_src 为private时有效*/
    xmedia_u32 frame_buf_cnt; /* vb_src 为private时有效*/
    xmedia_s32 err_threshold;  /* 预留, 范围：[0,100] */
    xmedia_vdec_userdata_attr userdata_attr;
    xmedia_vdec_lowdelay_attr lowdelay_attr;
    xmedia_video_compress_mode compress_mode; /* 只支持 NONE/SEG_LOSSLESS */
    xmedia_video_format video_format;  /* yuv输出格式，调用get_frame接口时生效 */
} xmedia_vdec_chn_attr;

typedef struct {
    xmedia_u64 pts;
    xmedia_u32 len;
    xmedia_u8 *ATTRIBUTE addr;
    xmedia_bool end_of_stream;
} xmedia_vdec_stream;

typedef struct {
    xmedia_bool is_started;
    xmedia_bool is_eos_report;
    xmedia_u32 width;
    xmedia_u32 height;
    xmedia_payload_type vdec_type;
    xmedia_u32 stream_buf_free;      /* 空闲的码流buffer大小,单位：字节. */
    xmedia_u32 stream_buf_used;      /* 已使用的buffer大小,单位：字节. */
    xmedia_u32 left_stream_frames;   /* 码流buffer中待解码的帧数,流模式发送时无效 */
    xmedia_u32 recv_stream_frames;   /* 码流buffer中已接收码流帧数,流模式发送时无效 */
    xmedia_u32 total_dec_frm_num;
    xmedia_u32 total_err_frm_num;
    xmedia_u32 left_dec_frm_num;     /* 图像队列中已解码未取走的pic数目*/
    xmedia_s32 stream_err_num;       /* 码流解析错误次数 */
    xmedia_u64 latest_frame_pts;     /* 最新解码图像的pts */
} xmedia_vdec_chn_status;

typedef struct {
    xmedia_bool is_valid;
    xmedia_u8 *ATTRIBUTE vir_addr;
    xmedia_u32 buf_len;
    xmedia_u32 usd_len;
    xmedia_u64 phy_addr;
} xmedia_vdec_userdata;

typedef struct {
    xmedia_u32 pic_vb_pool;
} xmedia_vdec_chn_pool;

/*
 *  函数功能：vdec模块初始化
 *  函数参数：
 *      无
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_vdec_init(xmedia_void);

/*
 *  函数功能：vdec模块去初始化
 *  函数参数：
 *      无
 *  返回值：
 *      XMEDIA_SUCCESS - 函数执行成功
 *      XMEDIA_FAILURE - 函数执行失败
 */
xmedia_s32 xmedia_vdec_exit(xmedia_void);

/*
 * 函数功能: 设置vdec模块参数
 * 函数参数：
 *     mod_param - 输入参数,vdec模块参数,全局参数,与通道无关
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_READY - 系统没有准备好
 *     XMEDIA_ERRCODE_INVALID_PARAM - 通道参数超过合法范围
 */
xmedia_s32 xmedia_vdec_set_mod_param(const xmedia_vdec_mod_param *mod_param);

/*
 * 函数功能: 获取vdec模块参数
 * 函数参数：
 *     mod_param - 输出参数,vdec模块参数,全局参数,与通道无关
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_READY - 系统没有准备好
 */
xmedia_s32 xmedia_vdec_get_mod_param(xmedia_vdec_mod_param *mod_param);

/*
 * 函数功能: 创建一个vdec通道
 * 函数参数：
 *     chn -      输入参数, 创建vdec通道的通道号
 *     chn_attr - 输入参数, vdec通道属性参数
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_READY - 系统没有准备好
 *     XMEDIA_ERRCODE_EXIST - 通道已经存在
 *     XMEDIA_ERRCODE_INVALID_PARAM - 通道参数超过合法范围
 *     XMEDIA_ERRCODE_NOT_ENOUGH_MEMORY - 内存不足
 */
xmedia_s32 xmedia_vdec_create_chn(xmedia_s32 chn, const xmedia_vdec_chn_attr *chn_attr);

/*
 * 函数功能: 销毁一个vdec通道
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_PERMITTED - 操作不允许
 */
xmedia_s32 xmedia_vdec_destroy_chn(xmedia_s32 chn);

/*
 * 函数功能: 复位vdec通道
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_PERMITTED - 操作不允许
 */
xmedia_s32 xmedia_vdec_reset_chn(xmedia_s32 chn);

/*
 * 函数功能: vdec开始接收用户发送的码流
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_PERMITTED - 操作不允许
 */
xmedia_s32 xmedia_vdec_start_recv_stream(xmedia_s32 chn);

/*
 * 函数功能: vdec停止接收用户发送的码流
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 */
xmedia_s32 xmedia_vdec_stop_recv_stream(xmedia_s32 chn);

/*
 * 函数功能: 向vdec通道发送码流数据
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     stream -   输入参数, 码流信息参数
 *     milli_sec - 输入参数,     超时方式
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_INVALID_PARAM - 通道参数超过合法范围
 *     XMEDIA_ERRCODE_NOT_PERMITTED - 操作不允许
 *     XMEDIA_ERRCODE_BUFFER_FULL - 码流buffer满
 */
xmedia_s32 xmedia_vdec_send_stream(xmedia_s32 chn, const xmedia_vdec_stream *stream, const xmedia_s32 milli_sec);

/*
 * 函数功能: 获取vdec通道属性参数
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     chn_attr - 输出参数, vdec通道属性参数
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 */
xmedia_s32 xmedia_vdec_get_chn_attr(xmedia_s32 chn, xmedia_vdec_chn_attr *attr);

/*
 * 函数功能: 设置vdec通道属性参数
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     chn_attr - 输入参数, vdec通道属性参数
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_PERMITTED - 操作不允许
 *     XMEDIA_ERRCODE_INVALID_PARAM - 通道参数超过合法范围
 */
xmedia_s32 xmedia_vdec_set_chn_attr(xmedia_s32 chn, const xmedia_vdec_chn_attr *attr);

/*
 * 函数功能: 查询vdec通道状态
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     status -   输出参数, vdec通道状态参数
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 */
xmedia_s32 xmedia_vdec_query_status(xmedia_s32 chn, xmedia_vdec_chn_status *status);

/*
 * 函数功能: 获取vdec道的解码图像
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     frame_info - 输入参数, 获取的解码图像信息
 *     milli_sec - 输入参数,     超时方式
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_BUFFER_EMPTY - 解码图像缓冲区空
 */
xmedia_s32 xmedia_vdec_get_frame(xmedia_s32 chn, xmedia_video_frame_info *frame_info, const xmedia_s32 milli_sec);

/*
 * 函数功能: 释放vdec道的解码图像
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     frame_info - 输入参数, 释放的解码图像信息
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 */
xmedia_s32 xmedia_vdec_release_frame(xmedia_s32 chn, const xmedia_video_frame_info *frame_info);

/*
 * 函数功能: 将解码通道绑定到某个视频缓存VB池中
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     pool -     输入参数, 视频缓存VB池信息
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_SUPPORT - 该vb模式不支持此操作
 *     XMEDIA_ERRCODE_INVALID_PARAM - 无效参数
 */
xmedia_s32 xmedia_vdec_attach_vb_pool(xmedia_s32 chn, const xmedia_vdec_chn_pool *pool);

/*
 * 函数功能: 将解码通道从某个视频缓存VB池中解绑定
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_NOT_SUPPORT - 该vb模式不支持此操作
 */
xmedia_s32 xmedia_vdec_detach_vb_pool(xmedia_s32 chn);

/*
 * 函数功能: 获取vdec道的用户数据
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     userdata - 输入参数, 获取的用户数据信息
 *     milli_sec - 输入参数,     超时方式
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 *     XMEDIA_ERRCODE_BUFFER_EMPTY - 用户数据队列缓冲区空
 */
xmedia_s32 xmedia_vdec_get_userdata(xmedia_s32 chn, xmedia_vdec_userdata *userdata, const xmedia_s32 milli_sec);

/*
 * 函数功能: 释放vdec道的用户数据
 * 函数参数：
 *     chn -      输入参数, vdec通道号
 *     userdata - 输入参数, 释放的用户数据信息
 * 返回值：
 *     XMEDIA_SUCCESS - 函数执行成功
 *     XMEDIA_FAILURE - 函数执行失败
 *     XMEDIA_ERRCODE_INVALID_CHN_ID - 通道号超出范围
 *     XMEDIA_ERRCODE_NULL_PTR - 空指针
 *     XMEDIA_ERRCODE_NOT_INIT - 通道没有初始化
 *     XMEDIA_ERRCODE_NOT_EXIST - 通道不存在
 */
xmedia_s32 xmedia_vdec_release_userdata(xmedia_s32 chn, const xmedia_vdec_userdata *userdata);

/*
 * 函数功能: 获取解码帧存大小
 * 函数参数：
 *     type -      输入参数, 协议类型
 *     width -     输入参数,码流宽
 *     height -    输入参数,码流高
 *     cmp_mode -  输入参数,压缩模式
 * 返回值：
 *     buf_size - 计算输出的buffer大小
 */
xmedia_u32 xmedia_vdec_get_frame_buffer_size(xmedia_payload_type type, xmedia_u32 width, xmedia_u32 height, xmedia_video_compress_mode cmp_mode);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif

