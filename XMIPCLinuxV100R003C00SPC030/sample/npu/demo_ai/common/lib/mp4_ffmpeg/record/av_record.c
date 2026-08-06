#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/prctl.h>
#include <sys/statfs.h>
#include "av_record.h"
#include "mux_demux.h"
#include "../dataBuffer/av_dataBuffer.h"
#include "sample_comm_venc.h"

#include "libavformat/avformat.h"
#include "sample_comm.h"


#define RECORD_TIME (1 * 60) //文件切片时间，单位：秒

static int g_recordState = 0;
JM_AV_FORMAT_E g_format = AV_FORMAT_MP4; //默认为mp4格式

static long long g_recordSize = 0;
static float g_recordSchedule = 0.0;

sd_venc_Config g_sd_venc_Config;

static void getAVDataCallback_chn0(int contentType, void *pStreamInfo)
{
    if (NULL == pStreamInfo)
    {
        SMLOGE("pStreamInfo is null\n");
        return ;
    }

    // 视频数据
    if (contentType == 0)
    {
        AVFrameQueue_SendFrame(QUEUE_RECORD_VIDEO_CHN0, pStreamInfo, contentType);
    }
    else if (contentType == 1) //音频数据
    {
    //  AVFrameQueue_SendFrame(QUEUE_RECORD_AUDIO_CHN0, pStreamInfo, contentType);
    }
    else
    {
        SMLOGW("data illegal,is not video or audio data\n");
        return;
    }
    
    return;
}

static void getAVDataCallback_chn1(int contentType, void *pStreamInfo)
{
    if (NULL == pStreamInfo)
    {
        SMLOGE("pStreamInfo is null\n");
        return ;
    }

    // 视频数据
    if (contentType == 0)
    {
        AVFrameQueue_SendFrame(QUEUE_RECORD_VIDEO_CHN1, pStreamInfo, contentType);
    }
    else if (contentType == 1) //音频数据
    {
    // AVFrameQueue_SendFrame(QUEUE_RECORD_AUDIO_CHN0, pStreamInfo, contentType);
    }
    else
    {
        SMLOGW("data illegal,is not video or audio data\n");
        return;
    }
    
    return;
}

static void getAVDataCallback_chn2(int contentType, void *pStreamInfo)
{
    if (NULL == pStreamInfo)
    {
        SMLOGE("pStreamInfo is null\n");
        return ;
    }

    // 视频数据
    if (contentType == 0)
    {
        AVFrameQueue_SendFrame(QUEUE_RECORD_VIDEO_CHN2, pStreamInfo, contentType);
    }
    else if (contentType == 1) //音频数据
    {
    // AVFrameQueue_SendFrame(QUEUE_RECORD_AUDIO_CHN0, pStreamInfo, contentType);
    }
    else
    {
        SMLOGW("data illegal,is not video or audio data\n");
        return;
    }
    
    return;
}

static void getAVDataCallback_chn3(int contentType, void *pStreamInfo)
{
    if (NULL == pStreamInfo)
    {
        SMLOGE("pStreamInfo is null\n");
        return ;
    }

    //视频数据
    if (contentType == 0)
    {
        AVFrameQueue_SendFrame(QUEUE_RECORD_VIDEO_CHN3, pStreamInfo, contentType);
    }
    else if (contentType == 1) //音频数据
    {
        // AVFrameQueue_SendFrame(QUEUE_RECORD_AUDIO_CHN0, pStreamInfo, contentType);
    }
    else
    {
        SMLOGW("data illegal,is not video or audio data\n");
        return;
    }
    
    return;
}

RegisterAVStreamRecordFunc g_avStreamRecordCallbak[4] = {getAVDataCallback_chn0, getAVDataCallback_chn1, getAVDataCallback_chn2, getAVDataCallback_chn3};

static int getStreamInfo(JM_AVStreamInfo_S *streamInfo)
{
    if (NULL == streamInfo)
    {
        SMLOGE("error, streamInfo is null\n");
        return -1;
    }
    
     JM_AVStreamInfo_S *info = streamInfo;
     info->vcodecType = 1;
     g_sd_venc_Config.venc_out_fps =  g_config.rec_fps;
     g_sd_venc_Config.venc_width = g_config.rec_width ;
     g_sd_venc_Config.venc_height = g_config.rec_height ;
    
    info->frameRate = g_sd_venc_Config.venc_out_fps;
    info->gopSize   = g_sd_venc_Config.venc_out_fps;

    info->width  = g_sd_venc_Config.venc_width;
    info->height = g_sd_venc_Config.venc_height;
   
    printf("---tyz av_record gop= %d frame_rate=%d width=%d height=%d \n",info->gopSize,info->frameRate,info->width,info->height);
 
    info->acodecType     = 1;
    info->samplesRate    = 48000;
    info->channelNumber  = 1;
    info->bitsPerSample  = 16;
    info->samplePerFrame = 1024;

    return 0;
}

static void* keepRecordThread(void* argc)
{
	prctl(PR_SET_NAME, __FUNCTION__);
    int ret;
    JM_AV_FORMAT_E format = AVMUX_ID_MP4;
    JM_AVMuxDemux_S *avMux = NULL;
    void *handle = NULL;
    int channel = *(int *)argc;
    QUEUE_ID_E queueId = 0;

    printf("###############chn=%d\n",channel);
   
    //查找对应格式的封装器
    if (format == AV_FORMAT_MP4)
    {
        avMux = JM_AVMuxdemux_find(AVMUX_ID_MP4);
    }
    else if (format == AV_FORMAT_AVI)
    {
        avMux = JM_AVMuxdemux_find(AVMUX_ID_AVI);
    }

    if (NULL == avMux)
    {
        SMLOGE("no %d mux\n",format);
        goto end;
    }

    

    switch (channel)
    {
    case 0:
        queueId = QUEUE_RECORD_VIDEO_CHN0;
        break;
    case 1:
        queueId = QUEUE_RECORD_VIDEO_CHN1;
        break;
    case 2:
        queueId = QUEUE_RECORD_VIDEO_CHN2;
        break;
    case 3:
        queueId = QUEUE_RECORD_VIDEO_CHN3;
        break;
    
    default:
        queueId = QUEUE_RECORD_VIDEO_CHN0;
        break;
    }

    // 创建视频数据缓冲区
    ret = AVFrameQueue_Create(queueId, 240);
    if (ret < 0)
    {
        goto end;
    }

    ret = ipcamera_comm_register_avStreamRecord_callback(channel, g_avStreamRecordCallbak[channel]);
    if (ret < 0)
    {
        goto end;
    }

    //获取音视频码流属性信息
    JM_AVStreamInfo_S streamInfo;
    ret = getStreamInfo(&streamInfo);
    if (ret < 0)
    {
        goto end;
    }

    int wait_first_Iframe = 0;
    long long prevFrameTs    ;                 
    int preFrameHeight       ;               
    int preFrameCodecType  = 0  ;                  
    time_t startTs,endTs     ;
    AVFrame_S *aFrame = NULL ;
    AVFrame_S *vFrame = NULL ;

    while (g_recordState)
    {
        usleep(1 * 1000); //延时1ms防止cpu空转
          
        //将之前获取的音视频数据帧释放
        if (NULL != vFrame)
        {
            AVframeQueue_ReleaseFrame(&vFrame);
            vFrame = NULL;    
        }

        AVFrameQueue_GetFrame(queueId, 0, &vFrame);
        g_sd_venc_Config.sd_free_size = 1 ;

        if(g_sd_venc_Config.sd_free_size == 0)
        {
            printf("---tyz g_recordState sd_free_size=%d \n " , g_sd_venc_Config.sd_free_size);
            wait_first_Iframe = 0 ;
            continue;
        }

        if (wait_first_Iframe == 0) {
            if (NULL != vFrame){
                
                //记录视频开始录制的事件
                time(&startTs); 
                // if ((vFrame->I_flg == 1) && (startTs > 1640966400))  // if (vFrame->I_flg == 1)
                if (vFrame->I_flg == 1)
                { 
                    wait_first_Iframe = 1;
                    preFrameHeight = vFrame->height;
                    preFrameCodecType = vFrame->vcodecType;
                    prevFrameTs = vFrame->timeStamp;
                }
            }
            else
            {
               preFrameCodecType = 0 ;  
            }
           
            if (wait_first_Iframe == 0)
            {
                continue;
            }
        }
                                          
        if (NULL != vFrame)
        {   
            g_recordSchedule = (float)(vFrame->timeStamp - prevFrameTs) / (float)(RECORD_TIME * 1000 * 1000);
            if (((vFrame->timeStamp - prevFrameTs >= RECORD_TIME * 1000 * 1000) && (vFrame->I_flg == 1))
                || (wait_first_Iframe == 1)
                || (preFrameHeight != vFrame->height)
                || (preFrameCodecType != vFrame->vcodecType))
            {
                SMLOGI("###################Video File Slicing, channel=%d version=\n",channel );
                wait_first_Iframe = -1; 
                prevFrameTs = vFrame->timeStamp;

                g_recordSize = 0;

                if (NULL != handle)
                {
                    avMux->close(handle);
                    handle = NULL;
                    time(&endTs);

                    if(JM_AVRecordFile_sync(channel, startTs, endTs, preFrameCodecType) < 0)
                    {
                        SMLOGE("error,JM_AVRecordFile_sync faild\n");
                        // break;
                        continue;
                    }
                    startTs = endTs;
                }

                   handle = avMux->open(JM_AVRecordFile_prepare(channel));
                if (handle == NULL)
                {
                    SMLOGE("error,handle is null\n");
                    // break;
                     continue;
                }

                streamInfo.vcodecType = vFrame->vcodecType;
                streamInfo.height     = vFrame->height;
                streamInfo.width      = vFrame->width;
                streamInfo.frameRate  = g_sd_venc_Config.venc_out_fps ;
                streamInfo.gopSize    = g_sd_venc_Config.venc_out_fps ;

                avMux->setInfo(handle , &streamInfo);
            }


            ret = avMux->write(handle, vFrame);
            if (ret < 0)
            {
                SMLOGE("error, avMux->write video failed ret = %d\n", ret);
                 continue;
            }

            g_recordSize     += vFrame->frameLen;

            preFrameHeight    = vFrame->height;
            preFrameCodecType = vFrame->vcodecType;
        }

        if (NULL != aFrame)
        {
            ret = avMux->write(handle, aFrame);
            if (ret < 0)
            {
                SMLOGE("error, avMux->write audeo failed ret = %d\n", ret);
                 continue;
            }
        }
    }

end:   
    //录制任务结束后，将文件关闭
    if (NULL != handle)
    {
        avMux->close(handle);
        handle = NULL;
        time(&endTs);
        JM_AVRecordFile_sync(channel, startTs, endTs, 1);
    }

    //标志置位
    g_recordState = 0;

    //注销回调
        ipcamera_comm_register_avStreamRecord_callback(channel, NULL);

    //释放未释放的音视频数据帧空间
    if (NULL != vFrame)
    {
        AVframeQueue_ReleaseFrame(&vFrame);
    }

    // 销毁音视频队列
    AVFrameQueue_Destroy(queueId);

    return NULL;
}

static pthread_t g_keepRecordThreadPid[4];

static int keepRecordStart()
{
    if (g_recordState == 1)
    {
        SMLOGE("error, keep record task already start!\n");
        return -1;
    }
    
    g_recordState = 1;
    int chnCount = 1;
    int chnId[4] = {0, 1, 2, 3};
    int i;
    for (i = 0; i < chnCount; i++)
    {
        printf("===============channel %d record tesk start\n",chnId[i]);
        pthread_create(&g_keepRecordThreadPid[i], NULL, keepRecordThread, (void *)&chnId[i]);
        pthread_detach(g_keepRecordThreadPid[i]);
    }

    //延时1秒
    sleep(1);

    return 0;
}


static int recordStop()
{
    if (g_recordState == 0)
    {
        SMLOGE("error, No recording task!\n");
        return -1;
    }

    g_recordState = 0;
    SMLOGI("***********************record tesk end!\n");
    return 0;
}

int JM_AVRecord_init(JM_AV_FORMAT_E format)
{
    int ret;

    g_format = format;

    //检查sd是否挂载
    // char sdMountPath[64] = "/mnt/sd";
    // JM_AVRecordFile_GetSdCardMountPath(sdMountPath);

    // struct statfs disk_info;
    // if (statfs(sdMountPath, &disk_info) != 0) {
    //     printf("statfs failed!\n");
    //     return -1;
    // }

    // unsigned long long block_size = disk_info.f_bsize;
    // unsigned long long total_size = block_size * disk_info.f_blocks;
    // unsigned long long free_size = block_size * disk_info.f_bfree;
    // unsigned long long available_size = block_size * disk_info.f_bavail;
    // const int mb_size = 1024 * 1024;
    // const int mix_total = 1024; //1GB
    // const int mix_free = 1024; //1GB

    // if ((total_size / mb_size < mix_total) || (free_size / mb_size < mix_free))
    // {
    //     printf("total_size or free_size is Too small! total_size=%lldMB, free_size=%lldMB\n", total_size / mb_size, free_size / mb_size);
    //     return -1;
    // }

    //初始化录制和回放文件管理模块
    ret = JM_AVRecordFile_init(format);
    if (ret < 0)
    {
        SMLOGE("JM_AVRecordFile_init error\n");
        return -1;
    }

    //启动录制任务
    keepRecordStart();

    return 0;
}

int JM_AVRecord_deinit()
{
    int ret, result = 0;

    result |= ret = recordStop();
    if (ret < 0){
        SMLOGE("error, is not record task\n");
    }

   result |= ret = JM_AVRecordFile_deinit();
    if (ret < 0){
        SMLOGE("error, JM_AVRecordFile_deinit failed\n");
    }

    return result;
}

long long JM_AVRecord_getRrcordSize()
{
    return g_recordSize / (1024 * 1024);
}

float JM_AVRecord_getRrcordSchedule()
{
    return g_recordSchedule * 100;
}