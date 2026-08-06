/*
 * Copyright (c) Hunan xmedia,Chengdu xmedia,Shandong xmedia. 2021. All rights reserved.
 */

#ifdef __cplusplus
#if __cplusplus
extern "C"{
#endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <math.h>
#include <unistd.h>
#include <signal.h>
#include "sample_comm.h"
#include "sample_comm_sys.h"
#include "sample_comm_vdec.h"
#define TMP_STRM_USE_MMZ 1

typedef struct {
    xmedia_u8 *user_buf;
    xmedia_s32 left_len;
}shear_frame_in;

typedef struct {
    xmedia_bool find_start;
    xmedia_bool find_end;
    xmedia_s32  frame_len;
}shear_frame_out;

static xmedia_video_vb_source  g_vdec_vb_source  = XMEDIA_VIDEO_VB_SOURCE_PRIVATE;

#if 0
#define PRINTF_VDEC_CHN_STATUS(Chn, status) \
do{\
    printf("\033[0;33m ---------------------------------------------------------------------------------------------------\033[0;39m\n");\
    printf("\033[0;33m chn:%d, Type:%d, bStart:%d, DecodeFrames:%d, LeftPics:%d, LeftBytes:%d, LeftFrames:%d, RecvFrames:%d  \033[0;39m\n",\
        Chn,\
        status.enType,\
        status.bStartRecvStream,\
        status.u32DecodeStreamFrames,\
        status.u32LeftPics,\
        status.u32LeftStreamBytes,\
        status.u32LeftStreamFrames,\
        status.u32RecvStreamFrames);\
    printf("\033[0;33m FormatErr:%d,    s32PicSizeErrSet:%d,  s32StreamUnsprt:%d,  s32PackErr:%d,  u32PrtclNumErrSet:%d,  s32RefErrSet:%d,  s32PicBufSizeErrSet:%d  \033[0;39m\n",\
        status.stVdecDecErr.s32FormatErr,\
        status.stVdecDecErr.s32PicSizeErrSet,\
        status.stVdecDecErr.s32StreamUnsprt,\
        status.stVdecDecErr.s32PackErr,\
        status.stVdecDecErr.s32PrtclNumErrSet,\
        status.stVdecDecErr.s32RefErrSet,\
        status.stVdecDecErr.s32PicBufSizeErrSet);\
    printf("\033[0;33m ---------------------------------------------------------------------------------------------------\033[0;39m\n");\
}while(0)

#endif

xmedia_s32 sample_comm_vdec_init(xmedia_void)
{
    return xmedia_vdec_init();
}

xmedia_s32 sample_comm_vdec_exit(xmedia_void)
{
    return xmedia_vdec_exit();
}

xmedia_s32 sample_comm_vdec_init_vb_pool(xmedia_u32 chn_num, sample_vdec_attr *vdec_attr)
{
    return XMEDIA_SUCCESS;
}

xmedia_void sample_comm_vdec_exit_vb_pool(xmedia_void)
{
    return;
}

xmedia_s32 sample_vdec_h265_shear_frame(xmedia_s32 chn, shear_frame_in *find_frame_in, shear_frame_out *find_frame_out)
{
    xmedia_s32  i;
    xmedia_bool new_pic = XMEDIA_FALSE;
    xmedia_u8 *user_buf = find_frame_in->user_buf;

    find_frame_out->find_start  = XMEDIA_FALSE;
    find_frame_out->find_end    = XMEDIA_FALSE;

    for (i = 0; i < find_frame_in->left_len - 6; i++) {
        xmedia_u32 tmp = (user_buf[i+3]&0x7E)>>1;
        new_pic = (user_buf[i+0] == 0 && user_buf[i+1] == 0 && user_buf[i+2] == 1
                    && (tmp >= 0 && tmp <= 21) && ((user_buf[i+5]&0x80) == 0x80) );//first_slice_segment_in_pic_flag

        if (new_pic) {
            find_frame_out->find_start = XMEDIA_TRUE;
            i += 6;
            break;
        }
    }

    if (find_frame_out->find_start == XMEDIA_FALSE) {
        find_frame_out->frame_len = find_frame_in->left_len;
        SAMPLE_PRT("chn %d hevc can not find start code! frame_len=0x%x!\n", chn, find_frame_out->frame_len);
        return XMEDIA_FAILURE;
    }

    for (; i < find_frame_in->left_len - 6; i++) {
        xmedia_u32 tmp = (user_buf[i+3]&0x7E)>>1;
        new_pic = (user_buf[i+0] == 0 && user_buf[i+1] == 0 && user_buf[i+2] == 1
                    &&( tmp == 32 || tmp == 33 || tmp == 34 || tmp == 39 || tmp == 40 || ((tmp >= 0 && tmp <= 21) && (user_buf[i+5]&0x80) == 0x80)));

        if (new_pic) {
            find_frame_out->find_end = XMEDIA_TRUE;
            break;
        }
    }

    find_frame_out->frame_len= i;

    if (find_frame_out->find_end == XMEDIA_FALSE) {
        find_frame_out->frame_len = find_frame_in->left_len;
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}


xmedia_s32 sample_vdec_h264_shear_frame(xmedia_s32 chn, shear_frame_in *find_frame_in, shear_frame_out *find_frame_out)
{
    xmedia_s32  i;
    xmedia_u8 *user_buf = find_frame_in->user_buf;

    find_frame_out->find_start  = XMEDIA_FALSE;
    find_frame_out->find_end    = XMEDIA_FALSE;

    for (i = 0; i <= find_frame_in->left_len - 8; i++) {
        int tmp = user_buf[i+3] & 0x1F;
        if (user_buf[i] == 0 && user_buf[i+1] == 0 && user_buf[i+2] == 1 &&
               (((tmp == 0x5 || tmp == 0x1) && ((user_buf[i+4]&0x80) == 0x80)) ||
                   (tmp == 20 && (user_buf[i+7]&0x80) == 0x80))) {
            find_frame_out->find_start = XMEDIA_TRUE;
            i += 8;
            break;
        }
    }

    if (find_frame_out->find_start == XMEDIA_FALSE) {
        find_frame_out->frame_len = find_frame_in->left_len;
        SAMPLE_PRT("chn %d h264 can not find start code! FrameLen=0x%x!\n", chn, find_frame_out->frame_len);
        return XMEDIA_FAILURE;
    }


    for (; i <= find_frame_in->left_len-8; i++) {
        int tmp = user_buf[i+3] & 0x1F;
        if (user_buf[i] == 0 && user_buf[i+1] == 0 && user_buf[i+2] == 1 &&
            (tmp == 15 || tmp == 7 || tmp == 8 || tmp == 6 ||
            ((tmp == 5 || tmp == 1) && ((user_buf[i+4]&0x80) == 0x80)) ||
            (tmp == 20 && (user_buf[i+7]&0x80) == 0x80))) {
            find_frame_out->find_end = XMEDIA_TRUE;
            break;
        }
    }

    find_frame_out->frame_len = i;

    if (find_frame_out->find_end == XMEDIA_FALSE) {
        find_frame_out->frame_len = find_frame_in->left_len;
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_void* sample_vdec_init_user_buffer(xmedia_s32 chn, xmedia_s32 user_buf_size, xmedia_u64 *user_phy_addr)
{
    xmedia_void *vir_addr  =XMEDIA_NULL;
    xmedia_u64 phy_addr = 0;

    if (user_buf_size < 50*1024*1024) {
        phy_addr = 0;
        vir_addr = malloc(user_buf_size);
        if(vir_addr == NULL) {
            SAMPLE_PRT("chn %d alloc (size=%d) fail!\n",chn, user_buf_size);
            return XMEDIA_NULL;
        }
    } else {
        phy_addr = xmedia_mmz_alloc(XMEDIA_NULL, "tmp_strm_buf", user_buf_size);
        if(phy_addr == XMEDIA_NULL){
            SAMPLE_PRT("chn %d xmedia_mmz_alloc (size=%d) fail!\n",chn, user_buf_size);
            return XMEDIA_NULL;
        }
        vir_addr = xmedia_mmz_map(phy_addr, user_buf_size, XMEDIA_FALSE);
        if(vir_addr == NULL) {
            SAMPLE_PRT("chn %d map (size=%d) fail!\n",chn, user_buf_size);
            return XMEDIA_NULL;
        }
    }
    *user_phy_addr = phy_addr;
    return vir_addr;
}


xmedia_void sample_vdec_free_user_buffer(xmedia_s32 chn, xmedia_s32 user_buf_size,
    xmedia_u64 phy_addr, xmedia_void *vir_addr)
{
    if (vir_addr == XMEDIA_NULL) {

        SAMPLE_PRT("chn:%d, vir_addr is null!\n",chn);
        return;
    }

    if (0 != phy_addr) {
        xmedia_mmz_unmap(vir_addr);
        xmedia_mmz_free(phy_addr);
    } else {
        free(vir_addr);
    }

    return;
}

xmedia_u32 sample_vdec_read_stream(vdec_thread_param *thread, shear_frame_in *find_frame_in, shear_frame_out *find_frame_out)
{
    xmedia_s32 ret = XMEDIA_FALSE;
    xmedia_u32 read_bytes = 0;

    if (XMEDIA_TRUE == thread->shear_read_stm_flag) {
        if (thread->eos_flag == XMEDIA_TRUE) {
            //SAMPLE_PRT("eof no need read\n");
            return 0;
        }
        if (find_frame_in->user_buf) {
            memmove(thread->tmp_buf_vir, find_frame_in->user_buf, find_frame_in->left_len);
        }
        read_bytes = fread(thread->tmp_buf_vir + find_frame_in->left_len, 1, thread->tmp_buf_size - find_frame_in->left_len, thread->es_file);
        find_frame_in->user_buf = thread->tmp_buf_vir;
        find_frame_in->left_len += read_bytes;
        if (find_frame_in->left_len < thread->tmp_buf_size) {
            thread->eos_flag = XMEDIA_TRUE;
            //SAMPLE_PRT("read file end.\n");
        }
        //SAMPLE_PRT("new read addr: 0x%p, len: %u, read_bytes:%u\n",
            //find_frame_in->user_buf, find_frame_in->left_len, read_bytes);
    } else {
        find_frame_in->user_buf = find_frame_in->user_buf + find_frame_out->frame_len;
        find_frame_in->left_len -= find_frame_out->frame_len;
        if (find_frame_in->left_len < 0) {
            SAMPLE_PRT("left len: %d err! shear frame len: %d\n", find_frame_in->left_len, find_frame_out->frame_len);
            return 0;
        }
    }

    if (thread->send_mode == XMEDIA_VDEC_SEND_MODE_FRAME &&
        thread->type == PT_H264) {
        ret = sample_vdec_h264_shear_frame(thread->chn_id, find_frame_in, find_frame_out);
        thread->shear_read_stm_flag = XMEDIA_FALSE;
    } else if (thread->send_mode == XMEDIA_VDEC_SEND_MODE_FRAME &&
        thread->type == PT_H265) {
        ret = sample_vdec_h265_shear_frame(thread->chn_id, find_frame_in, find_frame_out);
        thread->shear_read_stm_flag = XMEDIA_FALSE;
    } else if (thread->send_mode == XMEDIA_VDEC_SEND_MODE_STREAM){
        find_frame_out->frame_len = find_frame_in->left_len;
        find_frame_in->left_len = 0;
        thread->shear_read_stm_flag  = XMEDIA_TRUE;
        ret = XMEDIA_SUCCESS;
    }

    if (XMEDIA_SUCCESS != ret) {
        thread->shear_read_stm_flag = XMEDIA_TRUE;
        if (thread->eos_flag == XMEDIA_TRUE) {
            return find_frame_out->frame_len;
        }
        if (XMEDIA_FALSE == find_frame_out->find_start &&
            find_frame_out->frame_len == thread->tmp_buf_size) {
            // 第一次整个tmp_buf都没找到第一个起始码，则丢一半数据，再继续读数据
            // 不全丢是避免xps在末尾被丢掉
            find_frame_out->frame_len /= 2;
            find_frame_in->user_buf = find_frame_in->user_buf + find_frame_out->frame_len;
            find_frame_in->left_len -= find_frame_out->frame_len;
        }
        // 1.中途发送找不到第一个起始码，只可能是最后遇到了xps但是没有I帧，直接重新读数据
        // 2.找到了start但是没有找到end，直接重新读数据
        return 0;
    }
    //SAMPLE_PRT("frame len: %d, left_len %u!\n",
        //find_frame_out->frame_len, find_frame_in->left_len);

    return find_frame_out->frame_len;
}

xmedia_void * sample_comm_vdec_send_stream(xmedia_void *param)
{
    xmedia_u64 file_len = 0;
    xmedia_bool need_to_read = XMEDIA_TRUE;
    xmedia_vdec_chn_attr chn_attr = {0};
    vdec_thread_param *thread_param =(vdec_thread_param *)param;
    FILE *strm_file = XMEDIA_NULL;
    shear_frame_in  find_frame_in = {0};
    shear_frame_out find_frame_out = {0};
    xmedia_vdec_stream stream = {0};
    xmedia_s32 ret;
    xmedia_u64 pts = 0;
    xmedia_s32 cnt = 0;
    xmedia_u64 phy_addr = 0;
    xmedia_u32 read_bytes = 0;
    xmedia_u32 rewind_cnt = 0;
    xmedia_u64 total_bytes = 0;

    strm_file = thread_param->es_file;

    ret = xmedia_vdec_get_chn_attr(thread_param->chn_id, &chn_attr);
    if(XMEDIA_SUCCESS != ret) {
        SAMPLE_PRT("\nchn %d xmedia_vdec_get_chn_attr fail for 0x%x\n", thread_param->chn_id, ret);
        return (xmedia_void *)(XMEDIA_FAILURE);
    }

    fseek(strm_file, 0L, SEEK_END);
    file_len = ftell(strm_file);
    fseek(strm_file, 0, SEEK_SET);
    thread_param->tmp_buf_size = MIN3(chn_attr.stream_buf_size / 3, 512*1024, file_len);
    //帧模式需要保证tmp_buf_size大于一帧，否则不能按帧送流
    if (thread_param->send_mode == XMEDIA_VDEC_SEND_MODE_FRAME) {
        thread_param->tmp_buf_size = chn_attr.stream_buf_size / 2;
    }

#if TMP_STRM_USE_MMZ
    thread_param->tmp_buf_vir = (xmedia_u8 *)sample_vdec_init_user_buffer(thread_param->chn_id, thread_param->tmp_buf_size, &phy_addr);
#else
    thread_param->tmp_buf_vir=(xmedia_u8 *)malloc(thread_param->tmp_buf_size);
#endif

    if (thread_param->tmp_buf_vir == NULL) {
        SAMPLE_PRT("can't alloc %d in send stream thread:%d\n", thread_param->tmp_buf_size, thread_param->chn_id);
        return (xmedia_void *)(XMEDIA_FAILURE);
    }

    SAMPLE_PRT("\n \033[0;36m chn %d, file:0x%p, send_mode: %d, tmp_size: %u, circle: %d stream_buf_size:%d\033[0;39m\n",
        thread_param->chn_id, thread_param->es_file, thread_param->send_mode, thread_param->tmp_buf_size, thread_param->circle_send, chn_attr.stream_buf_size);

    pts = thread_param->pts_init;
    thread_param->shear_read_stm_flag = XMEDIA_TRUE;
    thread_param->eos_flag = XMEDIA_FALSE;
    need_to_read = XMEDIA_TRUE;

    while (1) {
        if (thread_param->thread_ctrl == THREAD_CTRL_STOP) {
            break;
        } else if (thread_param->thread_ctrl == THREAD_CTRL_PAUSE) {
            sleep(1);
            continue;
        }

        if (need_to_read == XMEDIA_TRUE) {
            read_bytes = sample_vdec_read_stream(thread_param, &find_frame_in, &find_frame_out);
            if (!read_bytes) {
                if (!thread_param->eos_flag) {
                    // SAMPLE_PRT("read frame continue!\n");
                    usleep(10 * 1000);
                    continue;
                }
                if (thread_param->circle_send != XMEDIA_TRUE) {
                    SAMPLE_PRT("prepare exit, total bytes: %llu, rewind times:%d\n",
                        total_bytes, rewind_cnt);
                    break;
                }
                // eos允许addr为null，但不能带有效码流数据
                memset(&stream, 0, sizeof(xmedia_vdec_stream));
                stream.end_of_stream = XMEDIA_TRUE;
                xmedia_vdec_send_stream(thread_param->chn_id, &stream, -1);

                thread_param->eos_flag = XMEDIA_FALSE;
                find_frame_in.user_buf = XMEDIA_NULL;
                find_frame_in.left_len = 0;
                rewind(strm_file);
                rewind_cnt++;
                SAMPLE_PRT("read file end and rewind:%d!!\n", rewind_cnt);
                continue;
            }
            total_bytes += read_bytes;
        }

        stream.pts       = pts;
        stream.addr      = find_frame_in.user_buf;
        stream.len       = find_frame_out.frame_len;
        stream.end_of_stream =  0; //eos 不带有效数据
        ret = xmedia_vdec_send_stream(thread_param->chn_id, &stream, thread_param->milli_sec);
        if (XMEDIA_SUCCESS != ret && thread_param->thread_ctrl != THREAD_CTRL_STOP) {
            //送流失败，继续送
            need_to_read = XMEDIA_FALSE;
            usleep(1000*100);
        } else {
            need_to_read = XMEDIA_TRUE;
            pts += thread_param->pts_increase;
            cnt++;
            //printf("stream_len:%d, pts:%llu, cnt:%d\n\n", find_frame_out.frame_len, pts, cnt);
        }

        if(chn_attr.lowdelay_attr.enable == XMEDIA_TRUE) {
            usleep(thread_param->pts_increase);
        } else if (0 != thread_param->interval_time) {
            usleep(thread_param->interval_time);
        }
    }

    SAMPLE_PRT("chan %d sending  eos！\n",thread_param->chn_id);
    memset(&stream, 0, sizeof(xmedia_vdec_stream) );
    stream.end_of_stream = XMEDIA_TRUE;
    xmedia_vdec_send_stream(thread_param->chn_id, &stream, -1);
    SAMPLE_PRT("chan %d send end  \n",thread_param->chn_id);

    SAMPLE_PRT("\033[0;35m send steam thread %d return ...  \033[0;39m\n", thread_param->chn_id);
    fflush(stdout);
#if TMP_STRM_USE_MMZ
    sample_vdec_free_user_buffer(thread_param->chn_id, thread_param->tmp_buf_size, phy_addr, (xmedia_void *)thread_param->tmp_buf_vir);
#else
    if (thread_param->tmp_buf_vir != XMEDIA_NULL) {
        free(thread_param->tmp_buf_vir);
    }
#endif

    return (xmedia_void *)XMEDIA_SUCCESS;
}

static xmedia_void sample_comm_ctrl_get_status(xmedia_s32 chn_num)
{
    xmedia_s32 i;
    xmedia_vdec_chn_status status;

    for (i = 0; i < chn_num; i++) {
        xmedia_vdec_query_status(i, &status);
        if (status.is_started) {
            printf( "chan[%i] codec_type: %d, num: %u, wxh: %dx%d, pts: %llu\n",
                i, status.vdec_type, status.total_dec_frm_num, status.width, status.height, status.latest_frame_pts);
        }
    }

    return;
}

static xmedia_void sample_comm_ctrl_stop_start(xmedia_s32 chn_num, xmedia_bool is_stop)
{
    xmedia_s32 i;

    if (is_stop == XMEDIA_FALSE) {
        for (i = 0; i < chn_num; i++) {
            xmedia_vdec_stop_recv_stream(i);
            printf("  chan: %d stop.\n", i);
        }
    } else {
        for (i = 0; i < chn_num; i++) {
            xmedia_vdec_start_recv_stream(i);
            printf("  chan: %d start.\n", i);
        }
    }

    return;
}

xmedia_void sample_comm_vdec_cmd_ctrl(xmedia_s32 chn_num, vdec_thread_param *thread_param)
{
    xmedia_bool is_stop = XMEDIA_TRUE;
    char c = 0;

    printf("\n--- keyboard list ---\n");
    printf("  'e' to exit.\n"
           "  'q' to decode status.\n"
           "  's' to stop/start\n");
    printf("-----------------------\n");

    while(1) {
        c = getchar();
        if (c == 'e') {
            break;
        } else if (c == 'q') {
            sample_comm_ctrl_get_status(chn_num);
        } else if (c == 's') {
            is_stop = (is_stop == XMEDIA_TRUE) ? XMEDIA_FALSE : XMEDIA_TRUE;
            sample_comm_ctrl_stop_start(chn_num, is_stop);
        }
    }

    return;
}

xmedia_void * sample_comm_vdec_get_pic(xmedia_void *param)
{
    vdec_thread_param *thread_param =(vdec_thread_param *)param;
    xmedia_s32 ret;
    xmedia_s32 cnt = 0;
    xmedia_video_frame_info frame_info = {0};

    while(1) {
        if (thread_param->thread_ctrl == THREAD_CTRL_STOP) {
            break;
        } else if (thread_param->thread_ctrl == THREAD_CTRL_PAUSE) {
            sleep(1);
            continue;
        }

        ret = xmedia_vdec_get_frame(thread_param->chn_id, &frame_info, thread_param->milli_sec);
        if (XMEDIA_SUCCESS == ret) {
            cnt++;
            ret = xmedia_vdec_release_frame(thread_param->chn_id, &frame_info);
            if (XMEDIA_SUCCESS != ret) {
                SAMPLE_PRT("chn %d xmedia_vdec_release_frame fail for ret=0x%x!\n", thread_param->chn_id, ret);
            }
        } else{
            usleep(10*1000);
        }

        if (0 != thread_param->interval_time) {
            usleep(thread_param->interval_time);
        }

    }

    printf("\033[0;35m chn %d get pic thread return ...  \033[0;39m\n", thread_param->chn_id);

    return (xmedia_void *)XMEDIA_SUCCESS;
}

xmedia_void *sample_comm_vdec_get_usd(xmedia_void *param)
{
    vdec_thread_param *thread_param =(vdec_thread_param *)param;
    xmedia_s32 ret;
    xmedia_vdec_userdata usd_info = {0};
    xmedia_char *tmp_vir_addr = XMEDIA_NULL;

    while(1) {
        if (thread_param->thread_ctrl == THREAD_CTRL_STOP) {
            break;
        } else if (thread_param->thread_ctrl == THREAD_CTRL_PAUSE) {
            sleep(1);
            continue;
        }

        ret = xmedia_vdec_get_userdata(thread_param->chn_id, &usd_info, thread_param->milli_sec);
        if (ret == XMEDIA_SUCCESS) {
            tmp_vir_addr = xmedia_mmz_map(usd_info.phy_addr, usd_info.buf_len, XMEDIA_FALSE);
            if (!tmp_vir_addr) {
                SAMPLE_PRT("usd map failed, phy: 0x%llx, vir: %px\n", usd_info.phy_addr, usd_info.vir_addr);
            } else {
                SAMPLE_PRT("recv usd, valid: %d, phy: 0x%llx, vir: %px, buf_len: %u, usd_len: %u, str: %s\n", usd_info.is_valid, usd_info.phy_addr,
                    usd_info.vir_addr, usd_info.buf_len, usd_info.usd_len, (xmedia_char *)tmp_vir_addr);
            }

            ret = xmedia_vdec_release_userdata(thread_param->chn_id, &usd_info);
            if (ret != XMEDIA_SUCCESS) {
                SAMPLE_PRT("chn %d xmedia_vdec_release_userdata fail for ret=0x%x!\n", thread_param->chn_id, ret);
            }

            xmedia_mmz_unmap(tmp_vir_addr);
            tmp_vir_addr = XMEDIA_NULL;
        } else {
            usleep(10*1000);
        }

        if (0 != thread_param->interval_time) {
            usleep(thread_param->interval_time);
        }
    }

    printf("\033[0;35m chn %d usd thread return ...  \033[0;39m\n", thread_param->chn_id);

    return (xmedia_void *)XMEDIA_SUCCESS;
}

xmedia_void sample_comm_vdec_start_get_pic(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *frm_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        frm_thread[i] = 0;
        pthread_create(&frm_thread[i], 0, sample_comm_vdec_get_pic, (xmedia_void *)&thread_param[i]);
    }

    return;
}

xmedia_void sample_comm_vdec_stop_get_pic(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *frm_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        thread_param[i].thread_ctrl = THREAD_CTRL_STOP;
        if (0 != frm_thread[i]) {
            pthread_join(frm_thread[i], XMEDIA_NULL);
            frm_thread[i] = 0;
        }
    }

    return;
}

xmedia_void sample_comm_vdec_start_get_usd(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *usd_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        usd_thread[i] = 0;
        pthread_create(&usd_thread[i], 0, sample_comm_vdec_get_usd, (xmedia_void *)&thread_param[i]);
    }

    return;
}

xmedia_void sample_comm_vdec_stop_get_usd(xmedia_s32 chn_num, vdec_thread_param *thread_param, pthread_t *usd_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        thread_param[i].thread_ctrl = THREAD_CTRL_STOP;
        if (0 != usd_thread[i]) {
            pthread_join(usd_thread[i], XMEDIA_NULL);
            usd_thread[i] = 0;
        }
    }

    return;
}

xmedia_void sample_comm_vdec_start_send_stream(xmedia_s32 chn_num,
    vdec_thread_param *thread_param, pthread_t *stm_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        stm_thread[i] = (pthread_t)0;
        pthread_create(&stm_thread[i], 0, sample_comm_vdec_send_stream, (xmedia_void *)&thread_param[i]);
    }

    return;
}

xmedia_void sample_comm_vdec_stop_send_stream(xmedia_s32 chn_num,
    vdec_thread_param *thread_param, pthread_t *stm_thread)
{
    xmedia_s32  i;

    for (i = 0; i < chn_num; i++) {
        thread_param[i].thread_ctrl = THREAD_CTRL_STOP;
        xmedia_vdec_stop_recv_stream(i);
        if (0 != stm_thread[i]) {
            pthread_join(stm_thread[i], XMEDIA_NULL);
            stm_thread[i] = 0;
        }
    }

    return;
}

xmedia_s32 sample_comm_vdec_start(xmedia_s32 chn_num, sample_vdec_attr *vdec_attr)
{
    xmedia_s32  i;
    xmedia_vdec_chn_attr chn_attr[VDEC_MAX_CHN_NUM];
    xmedia_vdec_chn_pool stPool;
    xmedia_vdec_mod_param stModParam = {0};

    CHECK_RET(xmedia_vdec_get_mod_param(&stModParam), "xmedia_vdec_get_mod_param");
    stModParam.vb_src = g_vdec_vb_source;
    CHECK_RET(xmedia_vdec_set_mod_param(&stModParam), "xmedia_vdec_set_mod_param");

    for (i = 0; i < chn_num; i++) {
        memcpy(&chn_attr[i], &vdec_attr[i].chn_attr, sizeof(xmedia_vdec_chn_attr));

        SAMPLE_PRT("create para wxh: %dx%d, buf_size: %d\n", chn_attr[i].pic_width, chn_attr[i].pic_height, chn_attr[i].stream_buf_size);
        CHECK_CHN_RET(xmedia_vdec_create_chn(i, &chn_attr[i]), i, "xmedia_vdec_create_chn");


        if (XMEDIA_VIDEO_VB_SOURCE_USER == g_vdec_vb_source) {
            //stPool.hPicVbPool = g_aPicVbPool[i];
            CHECK_CHN_RET(xmedia_vdec_attach_vb_pool(i, &stPool), i, "xmedia_vdec_attach_vb_pool");
        }

        //SAMPLE_PRT("get vdec attr.\n");
        CHECK_CHN_RET(xmedia_vdec_get_chn_attr(i, &chn_attr[i]), i, "xmedia_vdec_get_chn_attr");

        //SAMPLE_PRT("set vdec attr.\n");
        CHECK_CHN_RET(xmedia_vdec_set_chn_attr(i, &chn_attr[i]), i, "xmedia_vdec_set_chn_attr");

        CHECK_CHN_RET(xmedia_vdec_start_recv_stream(i), i, "xmedia_vdec_start_recv_stream");
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_comm_vdec_stop(xmedia_s32 chn_num)
{
    xmedia_s32 i;

    for (i = 0; i < chn_num; i++) {
        CHECK_CHN_RET(xmedia_vdec_stop_recv_stream(i), i, "xmedia_vdec_stop_recv_stream");
        CHECK_CHN_RET(xmedia_vdec_destroy_chn(i), i, "xmedia_vdec_destroy_chn");
    }

    return XMEDIA_SUCCESS;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
