#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/time.h>

#include "sample_comm.h"
#include "av_dataBuffer.h"

#include "sample_comm_venc.h"
#include "sample_comm_isp.h"

#define QUEUE_ID_CHECK(queue_id) \
do{ \
    if(queue_id >= QUEUE_MAX){ \
        printf("The queue ID does not exist\n"); \
        return -1; \
    } \
}while(0)

typedef struct AVFrameQueue_S{
    AVFrame_S *front;
    AVFrame_S *rear;
    int len;
    int maxLen;
}AVFrameQueue_S;

static AVFrameQueue_S *g_QueueList[QUEUE_MAX] = {NULL};
static pthread_mutex_t g_mutex[QUEUE_MAX] = {PTHREAD_MUTEX_INITIALIZER};
static pthread_cond_t  g_cond[QUEUE_MAX]  = {PTHREAD_COND_INITIALIZER};

static int isEmpty(AVFrameQueue_S *queue)
{
    if (NULL == queue) return -1;
    return (queue->len == 0 ? 1 : 0);
}

static int isFull(AVFrameQueue_S *queue)
{
    if (NULL == queue) return -1;
    return (queue->len == queue->maxLen ? 1 : 0);
}

static void delQueueHead(AVFrameQueue_S *queue)
{
    if (NULL == queue || isEmpty(queue)) return;
    AVFrame_S *temp;
    temp = queue->front;
    queue->front = temp->nextFrame;
	if (queue->front){
		queue->front->prevFrame = NULL;
	}
    queue->len -= 1;
	if (queue->len <= 0){
		queue->rear = NULL;
	}
    free(temp->frameData);
    free(temp);
    return ;
}

/* 创建并初始化一个音视频帧队列 */
int AVFrameQueue_Create(QUEUE_ID_E QueueId, int maxLen)
{
    QUEUE_ID_CHECK(QueueId);

    if (maxLen < 0)
    {
        printf("error maxLen < 0\n");
        return -1;
    }
    
    pthread_mutex_lock(&g_mutex[QueueId]);
    if (NULL != g_QueueList[QueueId])
    {
        printf("queue %d already create\n",QueueId);
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return 0;
    }

    AVFrameQueue_S *pQueue = NULL;
    pQueue = (AVFrameQueue_S *)malloc(sizeof(AVFrameQueue_S));
    if (NULL == pQueue)
    {
        printf("malloc error\n");
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return -1;
    }
    
    pQueue->front = NULL;
    pQueue->rear = NULL;
    pQueue->len = 0;
    pQueue->maxLen = maxLen;

    g_QueueList[QueueId] = pQueue;
    pthread_mutex_unlock(&g_mutex[QueueId]);
    return 0;
}

/* 队尾插入数据 */
int AVFrameQueue_SendFrame(QUEUE_ID_E QueueId, void *frame, int frameType)
{
    QUEUE_ID_CHECK(QueueId);
    // printf("---tyz AVFrameQueue_SendFrame =%d  frameType=%d \n",QueueId ,frameType);
    if (NULL == frame)
    {
        printf("avframe is null,error\n");
        return -1;
    }

    pthread_mutex_lock(&g_mutex[QueueId]);
    AVFrameQueue_S *pQueue = g_QueueList[QueueId];
    AVFrame_S *pAVFrame = NULL;
    char *frameData = NULL;

    if (NULL == pQueue)
    {
        printf("queue %d is null,error\n",QueueId);
        goto error;
    }

    //队列满则删除队头数据（最老的数据）
    if (isFull(pQueue))
    {
     	printf("isFull(pQueue)QueueId=%d\n", QueueId);
        delQueueHead(pQueue);
    }
    
    pAVFrame = (AVFrame_S *)malloc(sizeof(AVFrame_S));
    if (NULL == pAVFrame)
    {
        printf("malloc error\n");
        goto error;
    }
    memset(pAVFrame, 0, sizeof(AVFrame_S));

    //0 视频，1 音频
    if (frameType == 0)
    {
        xmedia_venc_stream *vFrame = (xmedia_venc_stream *)frame;  
        if (vFrame->pack_count > MAX_PACK_NUM)
        {
            printf("The number of packets exceeds the limit,error\n");
            goto error;
        }
        
        pAVFrame->type = 0;
        pAVFrame->vcodecType = 1;
        // pAVFrame->width = 1920;
        // pAVFrame->height = 1080;
        pAVFrame->seq = vFrame->seq;
        pAVFrame->packCount = vFrame->pack_count;
        pAVFrame->timeStamp = vFrame->pack[vFrame->pack_count - 1].pts; //只获取有效帧的时间戳（海思的有效帧都是最后一个包）
        pAVFrame->frameLen = 0;
        pAVFrame->I_flg = 0;

        switch (QueueId)
        {
        case QUEUE_RECORD_VIDEO_CHN0:
        case QUEUE_RECORD_VIDEO_CHN1:
        case QUEUE_RECORD_VIDEO_CHN2:
            pAVFrame->width = 1920;
            pAVFrame->height = 1080;
            break;

        case QUEUE_RECORD_VIDEO_CHN3:
            pAVFrame->width = 3840;
            pAVFrame->height = 2160;
            break;
        
        default:
            pAVFrame->width = 1920;
            pAVFrame->height = 1080;
            break;
        }

        //计算整帧长，赋值此帧其他属性值
        for (int i = 0; i < pAVFrame->packCount; i++)
        {
            pAVFrame->packOffset[i] = pAVFrame->frameLen;
            pAVFrame->frameLen += vFrame->pack[i].len - vFrame->pack[i].offset;
            pAVFrame->packLen[i] = vFrame->pack[i].len - vFrame->pack[i].offset;
            pAVFrame->packType[i] = vFrame->pack[i].data_type.h265e_type;
			pAVFrame->packtimeStamp[i] = vFrame->pack[i].pts;
        }

        if (pAVFrame->packCount > 1)
        {
            pAVFrame->I_flg = 1;
        }
        
        frameData = (char *)malloc(pAVFrame->frameLen);
        if (NULL == frameData)
        {
            printf("malloc error\n");
            goto error;
        }

        //拷贝数据
        for (int i = 0; i < pAVFrame->packCount; i++)
        {
            memcpy(frameData + pAVFrame->packOffset[i], vFrame->pack[i].vir_addr + vFrame->pack[i].offset, vFrame->pack[i].len - vFrame->pack[i].offset);
        }        

        pAVFrame->frameData = frameData;
        pAVFrame->nextFrame = NULL;
    }
    else if (frameType == 1)
    {
        // SM_AUDIO_STREAM_S *aFrame = (SM_AUDIO_STREAM_S *)frame;
        // pAVFrame->type = AV_STREAM_TYPE_AUDIO;
        // pAVFrame->timeStamp = aFrame->u64TimeStamp;
        // pAVFrame->seq = aFrame->u32Seq;

        // frameData = (char *)malloc(aFrame->u32Len);
        // if (NULL == frameData)
        // {
        //     printf("malloc error\n");
        //     goto error;
        // }
        
        // memcpy(frameData, aFrame->pu8Addr, aFrame->u32Len);
        // pAVFrame->frameData = frameData;
        // pAVFrame->frameLen = aFrame->u32Len;
        // pAVFrame->nextFrame = NULL;
		// pAVFrame->prevFrame = NULL;
    }
    else
    {
        printf("unknow data error\n");
        goto error;
    }    

    if (isEmpty(pQueue))
    {
    	pAVFrame->prevFrame = NULL;
        pQueue->rear = pAVFrame;
        pQueue->front = pAVFrame;
    }
    else
    {
        pQueue->rear->nextFrame = pAVFrame;
		pAVFrame->prevFrame = pQueue->rear;
        pQueue->rear = pAVFrame;
    }
    
    pQueue->len += 1;
    pthread_cond_signal(&g_cond[QueueId]);
    pthread_mutex_unlock(&g_mutex[QueueId]);

    return 0;

error:
    if (pAVFrame)
    {
        free(pAVFrame);
    }
    if (frameData)
    {
        free(frameData);
    }

    pthread_mutex_unlock(&g_mutex[QueueId]);
    
    return -1;
}

/* 从队头获取数据 */
int AVFrameQueue_GetFrame(QUEUE_ID_E QueueId, int timeoutMs, AVFrame_S **avFrame)
{   
    QUEUE_ID_CHECK(QueueId);
    // printf("---TYZ 0006 AVFrameQueue_GetFrame \n"); 
    if (NULL == avFrame)
    {
        printf("avFrame is null\n");
        return -1;
    }
    
    pthread_mutex_lock(&g_mutex[QueueId]);
    AVFrameQueue_S *pQueue = g_QueueList[QueueId];

    if (NULL == pQueue)
    {
        printf("queue %d is null,error\n", QueueId);
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return -1;
    }

    if (isEmpty(pQueue) && (timeoutMs > 0))
    {   
        struct timeval now;
        struct timespec outtime;

        gettimeofday(&now, NULL);
        outtime.tv_sec = now.tv_sec + (timeoutMs / 1000);
        outtime.tv_nsec = now.tv_usec * 1000 + (timeoutMs % 1000) * 1000 * 1000;

        outtime.tv_sec += outtime.tv_nsec / (1000 * 1000 * 1000);
        outtime.tv_nsec = outtime.tv_nsec % (1000 * 1000 * 1000);

        pthread_cond_timedwait(&g_cond[QueueId], &g_mutex[QueueId], &outtime);
        // pthread_cond_wait(&g_cond[QueueId],&g_mutex[QueueId]);
    }
    
    //超时后pthread_cond_timedwait接口会解锁，队列可能被AVFrameQueue_Destroy接口销毁（多线程并发时），这里对队列指针重新赋值
    pQueue = g_QueueList[QueueId];

    if (isEmpty(pQueue))
    {
        if (timeoutMs > 0)
        {
        // printf("get pQueue %d avdata timeout\n", QueueId);
        }
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return -2;
    }
    
    AVFrame_S *pTemp;
    pTemp = pQueue->front;
    pQueue->front = pTemp->nextFrame;
	if (pQueue->front){
		pQueue->front->prevFrame = NULL;
	}
    pQueue->len -= 1;
	if (pQueue->len <= 0){
		pQueue->rear = NULL;
	}

    *avFrame = pTemp;
    pthread_mutex_unlock(&g_mutex[QueueId]);

    return 0;
}

//释放音视频帧数据
int AVframeQueue_ReleaseFrame(AVFrame_S **avFrame)
{
    if (NULL == avFrame || NULL == *avFrame)
    {
        printf("avFrame or *avFrame is null\n");
        return -1;
    }

    free((*avFrame)->frameData);
    free((*avFrame));
    (*avFrame) = NULL;

    return 0;
}


int AVFrameQueue_Reset(QUEUE_ID_E QueueId)
{
    QUEUE_ID_CHECK(QueueId);

    pthread_mutex_lock(&g_mutex[QueueId]);
    AVFrameQueue_S *pQueue = g_QueueList[QueueId];
    if (NULL == pQueue)
    {
        printf("queue is null,error\n");
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return -1;
    }

    while (!isEmpty(pQueue))
    {
        delQueueHead(pQueue);
    }

    pQueue->front = NULL;
    pQueue->rear = NULL;
    pQueue->len = 0;

    pthread_mutex_unlock(&g_mutex[QueueId]);

    return 0;
}


int AVFrameQueue_Destroy(QUEUE_ID_E QueueId)
{
    QUEUE_ID_CHECK(QueueId);

    pthread_mutex_lock(&g_mutex[QueueId]);
    AVFrameQueue_S *pQueue = g_QueueList[QueueId];
    if (NULL == pQueue)
    {
        printf("queue is null,error\n");
        pthread_mutex_unlock(&g_mutex[QueueId]);
        return -1;
    }

    while (!isEmpty(pQueue))
    {
        delQueueHead(pQueue);
    }
    free(pQueue);
    g_QueueList[QueueId] = NULL;
    pthread_mutex_unlock(&g_mutex[QueueId]);

    return 0;
}
