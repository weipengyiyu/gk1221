#ifndef _SM_MUX_DEMUX_H_ 
#define _SM_MUX_DEMUX_H_

#include "../../dataBuffer/av_dataBuffer.h"

#ifdef __cplusplus
extern "C"{
#endif

#define SMLOGE printf
#define SMLOGW printf
#define SMLOGD printf
#define SMLOGI printf

typedef enum{
    AVMUX_ID_MP4 = 0,
    AVDEMUX_ID_MP4,
    AVMUX_ID_AVI,
    AVDEMUX_ID_AVI,
    AVMUXDEMUX_ID_BUTT
}JM_AVMuxDemux_ID_E;

typedef struct JM_AVStreamInfo_S
{
    /* video stream info */
    int vcodecType;     //视频码流编码类型
    int frameRate;      //帧率
    int gopSize;        //gop大小
    int width;          //分辨率宽
    int height;         //分辨率高

    /* audio stream info */
    int acodecType;     //音频码流编码类型
    int samplesRate;    //采样率
    int channelNumber;  //声道数
    int bitsPerSample;  //位深
    int samplePerFrame; //每帧采样点数
}JM_AVStreamInfo_S;

typedef struct JM_AVMuxDemux_S
{
    JM_AVMuxDemux_ID_E id;
    void *(*open)(char *filename);
    int (*write)(void *handle, const AVFrame_S *data);
    int (*read)(void *handle, AVFrame_S *data);
    int (*seek)(void *handle, long long timestamp);
    int (*setInfo)(void *handle, const JM_AVStreamInfo_S *info);
    int (*getInfo)(void *handle, JM_AVStreamInfo_S *info);
    int (*close)(void *handle);
}JM_AVMuxDemux_S;

JM_AVMuxDemux_S *JM_AVMuxdemux_find(JM_AVMuxDemux_ID_E id);

#ifdef __cplusplus
}
#endif

#endif