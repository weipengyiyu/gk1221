
#ifndef STORAGE_MANAGEMENT_H
#define STORAGE_MANAGEMENT_H

#define SMLOGE printf
#define SMLOGW printf
#define SMLOGD printf
#define SMLOGI printf

#define MAX_FILE_PATH_SIZE (128)
#define MAX_FILE_NAME_SIZE (128)

typedef struct
{
    int deviceType;                         //设备类型，一个产品对应一个
    long long startStamp;                   //录像开始时间（单位为秒）
    long long endStamp;                     //录像接收时间（单位为秒）
    int vcodecType;       //视频编码类型
}JM_FileNode_S;

typedef struct
{
    char fileName[MAX_FILE_NAME_SIZE];                          //文件名
    char filePath[MAX_FILE_PATH_SIZE];                          //文件路径
    char filePathName[MAX_FILE_PATH_SIZE + MAX_FILE_NAME_SIZE];  //文件路径+文件名
}JM_FilePath_S;

typedef enum{
    AV_FORMAT_MP4 = 0,
    AV_FORMAT_AVI,
    AV_FORMAT_BUTT
}JM_AV_FORMAT_E;


/************************文件管理*************************/

/* 初始化视频文件管理模块（初始化录制格式、文件索引表等） */
int JM_AVRecordFile_init(JM_AV_FORMAT_E format);

/* 去初始化视频文件管理模块 */
int JM_AVRecordFile_deinit();

/*********** 视频文件录制 ***********/

/* 创建文件准备（空间不足时删除最早的文件，获取要创建的文件名） */
char *JM_AVRecordFile_prepare(int channel);

/* 录制文件同步（将临时文件重命名） */
int JM_AVRecordFile_sync(int channel, long long startTs, long long endTs, int vEncodeType);

/*********** 视频文件回放 ***********/

/* 获取连续的视频录制时间段 */
int JM_AVRecordFile_GetTimeRange(long long startTime, long long endTime, int page, int numInPage, JM_FileNode_S *fileNodeList, int *count);

/* 根据索引获取文件名 */
int JM_AVRecordFile_GetFilePathById(int fileIndex, char *filePath);

/* 根据时间戳获取文件索引 */
int JM_AVRecordFile_GetFileIdByTs(long long timestamp);

/* 获取下一个文件索引 */
int JM_AVRecordFile_GetNextId(int index);

/* 获取索引项信息 */
int JM_AVRecordFile_GetInfoById(int index, JM_FileNode_S *fileNode);

#endif