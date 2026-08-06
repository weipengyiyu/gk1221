#ifndef _AV_DATA_BUFFER_H_ 
#define _AV_DATA_BUFFER_H_

#ifdef __cplusplus
extern "C"{
#endif

#define MAX_PACK_NUM (5)        //h264和h265 I帧的最大包数

typedef enum {
    QUEUE_LIVE555_RTSP_VIDEO = 0,   //live555 rtsp视频流队列
    QUEUE_LIVE555_RTSP_VIDE1 = 1,
    QUEUE_RECORD_VIDEO_CHN0 = 2,     //录制视频流队列
    QUEUE_RECORD_VIDEO_CHN1 = 3,     //录制视频流队列
    QUEUE_RECORD_VIDEO_CHN2 = 4,     //录制视频流队列
    QUEUE_RECORD_VIDEO_CHN3 = 5,     //录制视频流队列
    QUEUE_RECORD_AUDIO_CHN0 = 6,     //录制音频流队列
    QUEUE_MAX
} QUEUE_ID_E;

/* 音视频数据帧结构 */
typedef struct AVFrame_S{
    /* 音视频公共数据 */
    int type;         //数据类型,0 视频;1 音频
    char *frameData;                //音视频帧数据
    int frameLen;                   //整帧长度
    int seq;                        //帧序号
    long long timeStamp;            //时间戳，单位为us/ms（音频帧时间戳，视频数据帧时间戳：I、P帧）

    /* 视频独有数据 */
    int vcodecType;            //视频帧编码格式
    int width;                                   //视频帧宽
    int height;                                  //视频帧高
    int I_flg;                                   //是否为I帧标志
    int packCount;                               //包个数（音频为一个包，视频h264的I帧为4个包，h265的I帧为5个包）
    int packOffset[MAX_PACK_NUM];                //每个包在frameData中的偏移量
    int packLen[MAX_PACK_NUM];                   //每个包的包长
    long long packtimeStamp[MAX_PACK_NUM];       //每个包的时间戳
    int packType[MAX_PACK_NUM];  //包类型（pps、sps、I、p帧等）

	struct AVFrame_S *prevFrame;

    struct AVFrame_S *nextFrame;
}AVFrame_S;

int AVFrameQueue_Create(QUEUE_ID_E QueueId, int maxLen);
int AVFrameQueue_SendFrame(QUEUE_ID_E QueueId, void *frame, int frameType);
int AVFrameQueue_GetFrame(QUEUE_ID_E QueueId, int timeoutMs, AVFrame_S **avFrame);
int AVframeQueue_ReleaseFrame(AVFrame_S **avFrame);
int AVFrameQueue_Reset(QUEUE_ID_E QueueId);
int AVFrameQueue_Destroy(QUEUE_ID_E QueueId);

#ifdef __cplusplus
}
#endif

#endif