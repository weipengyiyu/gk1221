#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <pthread.h>
#include "storage_management.h"

// #include "mp4v2/mp4v2.h"

#define MB_SIZE (1024 * 1024)               //1MB���ֽڴ�С
#define SD_CARD_RESERVED_SPACE (100)          //SD��Ԥ���ռ�(��λMB)

char g_sdMountPath[64] = "/mnt/sd/record";   //sd������·��
char g_fileSuffix[8] = ".mp4";              //Ҫ¼�Ƶ��ļ���ʽ��Ĭ��Ϊmp4����ʼ��ʱ��ָ����ʽ
char g_channelDirName[4][16] = {"chn0", "chn1", "chn2", "chn3"};

static void charReplace(char *str, char src, char dest)
{
    int i;
    int len = strlen(str);

    for (i = 0; i < len; i++)
    {
        if (str[i] == src)
        {
            str[i] = dest;
        }
    }

    return ;
}

static void strptime32(char *strDataTime, struct tm *tm)
{
    if (strDataTime == NULL || tm == NULL)
    {
        SMLOGE("strDataTime or tm is NULL\n");
        return ;
    }
    
    sscanf(strDataTime,"%4d%2d%2d%2d%2d%2d",
            &(tm->tm_year), &(tm->tm_mon), &(tm->tm_mday),
                &(tm->tm_hour), &(tm->tm_min), &(tm->tm_sec));
    tm->tm_year -= 1900;
    tm->tm_mon -= 1;
}

static long long dateToTs(long long dateTime)
{
    struct tm tmp_time;
    // time_t t;
    long long t;
    char strDateTime[15] = {0};

    sprintf(strDateTime,"%lld",dateTime);
    strptime32(strDateTime, &tmp_time);
    t = mktime(&tmp_time);

    return t;
}

#if 0
static long long tsToDate(long long timestamp)
{
    time_t tt;
    struct tm *tm_date;
    char dateStr[15] = {0};
    long long dateTime;

    tt = timestamp;
    tm_date = localtime(&tt); //tyz: 20240904

    tm_date->tm_hour = tm_date->tm_hour;
    // if(tm_date->tm_hour > 24)
    // {
    //     tm_date->tm_hour = tm_date->tm_hour - 24;
    // }

    sprintf(dateStr,"%4d%02d%02d%02d%02d%02d", 
        tm_date->tm_year + 1900, tm_date->tm_mon + 1, tm_date->tm_mday, tm_date->tm_hour, tm_date->tm_min, tm_date->tm_sec);

    sscanf(dateStr,"%lld",&dateTime);

    return dateTime;
}
#endif

#if 1
static long long tsToDate(long long timestamp) {
    time_t tt = timestamp;
    struct tm *tm_date = localtime(&tt);
    char dateStr[50] = {0};
    long long dateTime;

    if (!tm_date) {
        return 0; // 错误处理
    }

       sprintf(dateStr,"%4d%02d%02d%02d%02d%02d", 
        tm_date->tm_year + 1900, tm_date->tm_mon + 1, tm_date->tm_mday, tm_date->tm_hour, tm_date->tm_min, tm_date->tm_sec);


//      #define OUTPUT_MP4_FILE "output.mp4"  
//    MP4FileHandle mp4_file = MP4Create(OUTPUT_MP4_FILE ,0);
//     if (mp4_file == MP4_INVALID_FILE_HANDLE) {
//         fprintf(stderr, "Error: Could not create MP4 file '%s'\n", OUTPUT_MP4_FILE);
//         // fclose(h265_file);
//         return 1;
//     }

    sscanf(dateStr, "%lld", &dateTime);
    return dateTime;
}

#endif



static long long getYMD(long long timestamp)
{
    time_t tt;
    struct tm *tm_date;
    char dateStr[25] = {0};
    long long ymdTime;

    tt = timestamp;
    tm_date = localtime(&tt);

    tm_date->tm_hour = tm_date->tm_hour ;
    

    sprintf(dateStr,"%4d%02d%02d", tm_date->tm_year + 1900, tm_date->tm_mon + 1, tm_date->tm_mday);
    
    //     if (strftime(dateStr, sizeof(dateStr), "%Y%m%d%H%M%S", tm_date) == 0) {
    //     return 0; // 格式化失败
    // }

    sscanf(dateStr,"%lld",&ymdTime);

    return ymdTime;
}

static int setSdMountPath(const char *path)
{
    if (NULL == path)
    {
        SMLOGE("error, path is null\n");
        return -1;
    }
    
    strcpy(g_sdMountPath, path);

    if (g_sdMountPath[strlen(g_sdMountPath) - 1] == '/')
    {
        g_sdMountPath[strlen(g_sdMountPath) - 1] = '\0';
    }
    
    return 0;
}

static int getSdMountPath(char *path)
{
    if (NULL == path)
    {
        SMLOGE("error, path is null\n");
        return -1;
    }

    strcpy(path, g_sdMountPath);
    return 0;
}

static char *getTempFilePath(int channel)
{
    static char fileName[4][128] = {0};
    char sdMountPath[64] = {0};

    getSdMountPath(sdMountPath);
    sprintf(fileName[channel],"%s/%s/temp%s",sdMountPath, g_channelDirName[channel], g_fileSuffix);

    return fileName[channel];
}

static int getFilePath(int channel, const JM_FileNode_S *fileNode, JM_FilePath_S *filePath)
{
    if (NULL == fileNode)
    {
        SMLOGE("error, fileNode is null\n");
        return -1;
    }

    char sdMountPath[64] = {0};
    getSdMountPath(sdMountPath);

    //�����ļ�·��
    sprintf(filePath->filePath,"%s/%s/%lld", sdMountPath, g_channelDirName[channel], getYMD(fileNode->startStamp));

    printf("---tyz getFilePath filePath->filePath = %s\n", filePath->filePath);

    //�����ļ�������ʽΪ���豸����_��ʼʱ��_����ʱ��_��Ƶ���뷽ʽ.��Ƶ��ʽ���� ����232746_20221107164133_20221107164233_1.mp4
    sprintf(filePath->fileName,"%d_%lld_%lld_%d%s", fileNode->deviceType, 
            tsToDate(fileNode->startStamp), tsToDate(fileNode->endStamp), fileNode->vcodecType, g_fileSuffix);
    
    printf("---tyz getFilePath filePath->fileName = %s\n", filePath->fileName);


    //�����ļ�·��+�ļ���

    sprintf(filePath->filePathName,"%s/%s", filePath->filePath, filePath->fileName);    

    printf("---tyz getFilePath filePath->fileName = %s\n", filePath->filePathName);
    return 0;
}

int isDirectoryEmpty(const char* path) {
    DIR* dir = opendir(path);
    if (dir == NULL) {
        SMLOGE("opendir error!!!\n");
        return 0;
    }

    struct dirent* entry = NULL;
    while ((entry = readdir(dir)) != NULL) // �����ļ���
    {
        if (entry->d_type == DT_REG) // �������ͨ�ļ�
        {
            closedir(dir);
            return 0;
        }
    }

    closedir(dir);
    return 1;  // �ļ���Ϊ��
}

int isDirectoryExists(const char* path) {
    struct stat fileStat;
    if (stat(path, &fileStat) == 0) {
        return S_ISDIR(fileStat.st_mode);  // �����Ƿ�ΪĿ¼
    }

    return 0;  // �ļ��в�����
}

/********************************** �ļ����������� *****************************/

/* ��Ƶ�ļ������� */
typedef struct
{
    int headIndex; //ͷ�ڵ��±�
    int tailIndex; //β�ڵ��±�
    int count;  //Ԫ�ظ���
    int listSize; //�ļ��ڵ��б���С
    JM_FileNode_S *fileNodeList; //�ļ��ڵ���Ϣ�б�
}RecordFileList_S;

static RecordFileList_S g_fileList = {
    .headIndex = 0,
    .tailIndex = -1,
    .count = 0,
    .listSize = 1000,
    .fileNodeList = NULL
};

static pthread_mutex_t g_fileListMutex = PTHREAD_MUTEX_INITIALIZER;

static int autoSpace()
{
    int listSize = g_fileList.listSize + 1000; //ÿ���б���С����1000

    //ֻ����Ԫ�ظ��������б���С����������ռ�
    if ((g_fileList.count >= g_fileList.listSize) && (g_fileList.fileNodeList != NULL))
    {
        //���·���ռ�
        g_fileList.fileNodeList = (JM_FileNode_S *)realloc(g_fileList.fileNodeList, sizeof(JM_FileNode_S) * listSize);
        if (g_fileList.fileNodeList == NULL)
        {
            return -1;
        }

        //����ͷ�±���ڱ�βʱ����Ҫ��[g_fileList.headIndex,g_fileList.count]��Ԫ�����º��Ƶ��·���ռ�ı�β
        if (g_fileList.headIndex > g_fileList.tailIndex)
        {
            int i;
            int moveNumber;         //��Ҫ������Ƶ�Ԫ�ظ���
            int oldListTailIndex;   //�ɵ��ļ��ļ��б�β����

            oldListTailIndex = g_fileList.listSize - 1;
            moveNumber = g_fileList.listSize - g_fileList.headIndex;
            for (i = listSize - 1; i >= listSize - moveNumber; i--,oldListTailIndex--)
            {
                g_fileList.fileNodeList[i] = g_fileList.fileNodeList[oldListTailIndex];
            }

            g_fileList.headIndex = listSize - moveNumber;
        }

        g_fileList.listSize = listSize;
    }
    else if (g_fileList.fileNodeList == NULL)
    {
        g_fileList.fileNodeList = (JM_FileNode_S *)malloc(sizeof(JM_FileNode_S) * g_fileList.listSize);
        if (g_fileList.fileNodeList == NULL)
        {
            return -1;
        }
    }

    return 0;
}

#if 0
static int addFileNode(JM_FileNode_S *fileNode)
{
    if (NULL == fileNode){
        return -1;
    }

    pthread_mutex_lock(&g_fileListMutex);
    //�ļ��б����������·���ռ䣬����֮ǰ���ļ��ڵ���Ϣд���·���Ŀռ���
    if (autoSpace() != 0)
    {
        SMLOGE("error, autoSpace failed\n");
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }
    
    
    //β�ڵ��±�����ƽ�һ����λ
    g_fileList.tailIndex = (g_fileList.tailIndex + 1) % g_fileList.listSize;

    //���ڵ�����ļ���β��
    memcpy(&(g_fileList.fileNodeList[g_fileList.tailIndex]), fileNode, sizeof(JM_FileNode_S));

    //�ļ������ļ��ڵ�����һ
    g_fileList.count++;
    pthread_mutex_unlock(&g_fileListMutex);
    
    return 0;
}
#endif

/*  */
static int deleteFileNode()
{
    int ret = 0;
    int index = 0;
    int delTimes = 0;

    pthread_mutex_lock(&g_fileListMutex);
    if (g_fileList.fileNodeList == NULL)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    if (g_fileList.count == 0)
    {
        SMLOGW("warning, record file list is null!!!\n");
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    JM_FilePath_S stFilePath;
    // SM_EncInfo_S encInfo;
    // SM_GetEecInfo(&encInfo);

    //�������ļ�������ʼ��ѯɾ���ļ����ͺš��汾��һ�¼���ɾ�����������߼�����Ҫ��
    for (index = 0; ((index < g_fileList.count) && (delTimes < 3)); index++)
    {
        memset(&stFilePath, 0, sizeof(JM_FilePath_S));
        /* ɾ��ʱ��Ҫ���˲�ͬ�ͺŵĿ�¼�ļ� */
        // if (atoi(encInfo.deviceType) != g_fileList.fileNodeList[(g_fileList.headIndex + index) % g_fileList.listSize].deviceType)
        // {
        //     continue;
        // }
        /* �ͺš��汾���� */
        getFilePath(0, &g_fileList.fileNodeList[(g_fileList.headIndex + index) % g_fileList.listSize], &stFilePath);
        ret = remove(stFilePath.filePathName);
        if (ret != 0)
        {
            SMLOGE("remove failed!,file name is %s\n",stFilePath.filePathName);
            delTimes++;
            continue;
        }

        SMLOGI("remove successful!,file name is %s\n",stFilePath.filePathName);

        //����ļ���Ϊ����ɾ�����ļ���
        if (isDirectoryEmpty(stFilePath.filePath))
        {
            ret = rmdir(stFilePath.filePath); // ɾ�����ļ���
            if (ret != 0)
            {
                SMLOGE("rmdir failed!,file path is %s\n", stFilePath.filePath);
            }
            else
            {
                SMLOGI("rmdir successful!,file path is %s\n", stFilePath.filePath);
            }
        }
        
        break;
    }
    
    if ((index == g_fileList.count) || (delTimes == 3))
    {
        SMLOGE("error, delete file failed!!\n");
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }
    
    //���ɾ���Ľڵ�֮ǰ��������ͳһ������һ����λ
    for (; index > 0; index--)
    {
        memcpy(&(g_fileList.fileNodeList[(g_fileList.headIndex + index) % g_fileList.listSize]),
        &(g_fileList.fileNodeList[(g_fileList.headIndex + index - 1) % g_fileList.listSize]),
        sizeof(JM_FileNode_S));
    }

    //ͷ�ڵ��±�����ƽ�һ����λ,�ļ������ļ��ڵ�����һ
    g_fileList.headIndex = (g_fileList.headIndex + 1) % g_fileList.listSize;
    g_fileList.count--;
    pthread_mutex_unlock(&g_fileListMutex);
    
    return 0;
}

static int findFileNodeId(long long timestamp)
{
    int left = 0, right = 0, mid = 0, converMid = 0;
    JM_FileNode_S tmp;

    pthread_mutex_lock(&g_fileListMutex);
    if (g_fileList.fileNodeList == NULL)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    left = g_fileList.headIndex;
    right = g_fileList.headIndex + g_fileList.count;

	while(left <= right)
    {
        mid = (left + right) / 2;
        converMid = mid % g_fileList.listSize;
        tmp = g_fileList.fileNodeList[converMid];
		if(tmp.startStamp <= timestamp && tmp.endStamp >= timestamp)
        {
            pthread_mutex_unlock(&g_fileListMutex);
			return (converMid);
		}
        else if(tmp.startStamp > timestamp)
        {
			right = mid-1;
		}
        else if(tmp.endStamp < timestamp)
        {
            left = mid+1;
		}
	}
    pthread_mutex_unlock(&g_fileListMutex);
    
	return -1;    
}

static int getFileNodeInfo(int index, JM_FileNode_S *fileNode)
{
    pthread_mutex_lock(&g_fileListMutex);
    if (g_fileList.fileNodeList == NULL)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }
    
    if ((index < 0) || (index > g_fileList.listSize) || (NULL == fileNode))
    {
        SMLOGE("error, index be not in It's not on the [0,%d) scale or fileNode is null\n", g_fileList.listSize);
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    if ((g_fileList.fileNodeList[index].startStamp == 0) || (g_fileList.fileNodeList[index].endStamp == 0))
    {
        SMLOGE("error, is not date\n");
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }
    
    memcpy(fileNode, &(g_fileList.fileNodeList[index]), sizeof(JM_FileNode_S));
    pthread_mutex_unlock(&g_fileListMutex);

    return 0;
}

static int getNextFileNodeId(int index)
{
    pthread_mutex_lock(&g_fileListMutex);
    if (g_fileList.fileNodeList == NULL)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    if ((index < 0) || (index > g_fileList.listSize))
    {
        SMLOGE("error, index be not in It's not on the [0,%d) scale\n", g_fileList.listSize);
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    int ret = -1;

    if (g_fileList.headIndex < g_fileList.tailIndex)
    {
        if ((index + 1 >= g_fileList.headIndex) && (index + 1 <= g_fileList.tailIndex))
        {
            ret = index + 1;
        }
    }
    else if (g_fileList.headIndex > g_fileList.tailIndex)
    {
        if ((index + 1 >= g_fileList.headIndex) || (index + 1 <= g_fileList.tailIndex))
        {
            ret = (index + 1) % g_fileList.listSize;
        }
    }
    pthread_mutex_unlock(&g_fileListMutex);

    return ret;
}

int iterateDirectory(const char* dirname) {
    int ret;
    int deviceType;
    long long startTime, endTime;
    int vcodecType;
    DIR* dir;
    struct dirent* entry;
    struct stat fileStat;
    
    // ��Ŀ¼
    dir = opendir(dirname);
    if (dir == NULL) {
        SMLOGE("opendir error!!!\n");
        return -1;
    }
    
    // ��ȡĿ¼�е���Ŀ
    while ((entry = readdir(dir)) != NULL) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", dirname, entry->d_name);
        
        // ��ȡ�ļ�/Ŀ¼��Ϣ
        if (lstat(path, &fileStat) < 0) {
            SMLOGE("lstat error!!!\n");
            continue;
        }
        
        if (S_ISDIR(fileStat.st_mode)) {
            // �����Ŀ¼����ݹ���� iterateDirectory ����
            if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
                iterateDirectory(path);
            }
        }
        else {
            // ������ļ�������� processFile �������д���
            charReplace(entry->d_name, '_', ' ');
            charReplace(entry->d_name, '.', ' ');
            ret = sscanf(entry->d_name,"%d %lld %lld %d %*s", &deviceType, &startTime, &endTime, (int *)&vcodecType);
            if (ret != 4)
            {
                continue;
            }

            //����ռ䣬����֮ǰ���ļ��ڵ���Ϣд���·���Ŀռ���
            if (autoSpace() != 0)
            {
                SMLOGE("error, autoSpace failed\n");
                closedir(dir);
                return -1;
            }

            g_fileList.fileNodeList[g_fileList.count].deviceType = deviceType;
            g_fileList.fileNodeList[g_fileList.count].startStamp = dateToTs(startTime);
            g_fileList.fileNodeList[g_fileList.count].endStamp = dateToTs(endTime);
            g_fileList.fileNodeList[g_fileList.count].vcodecType = vcodecType;
            g_fileList.tailIndex = g_fileList.count;
            g_fileList.count++;
        }
    }
    
    // �ر�Ŀ¼
    closedir(dir);

    return 0;
}

#if 0
/* ��ʼ���ļ������� */
static int updateFileList()
{
	int ret = 0;
    char sdMountPath[64] = {0};

    //1.�����ļ��б�
    getSdMountPath(sdMountPath);

    pthread_mutex_lock(&g_fileListMutex);
    //��ʼ���ļ�������
    g_fileList.headIndex = 0;
    g_fileList.tailIndex = -1;
    g_fileList.count = 0;
    g_fileList.listSize = 1000;

    ret = iterateDirectory(sdMountPath);
    if (ret != 0)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    //2.����ʱ��� С->��
    JM_FileNode_S tmp;
    int i, j;

    for (i = 0; i < g_fileList.count - 1; i++)
    {
        for (j = 0; j < g_fileList.count - 1 - i; j++)
        {
            if (g_fileList.fileNodeList[j].startStamp > g_fileList.fileNodeList[j + 1].startStamp)
            {
                tmp = g_fileList.fileNodeList[j + 1];
                g_fileList.fileNodeList[j + 1] = g_fileList.fileNodeList[j];
                g_fileList.fileNodeList[j] = tmp;
            }
        }
    }
    pthread_mutex_unlock(&g_fileListMutex);

    return 0;
}
#endif
/* ��ʼ����Ƶ�ļ�����ģ�飨��ʼ��¼�Ƹ�ʽ���ļ���������sd������·���ȣ���ʹ�ô�ģ��ӿ�ǰ�����ȵ��ô˽ӿ� */
int JM_AVRecordFile_init(JM_AV_FORMAT_E format)
{
    // int ret = 0;
    switch (format)
    {
        case AV_FORMAT_MP4:
        {
            strcpy(g_fileSuffix, ".mp4");
            break;
        }

        case AV_FORMAT_AVI:
        {
            strcpy(g_fileSuffix, ".avi");
            break;
        }
        
        default:
        {
            return -1;
        }
    }

    //sd������·����ʼ��
    // SM_SDCARD_INFO_S sdcardInfo;
    // ret = SM_SDCard_getInfo(&sdcardInfo);
    // if (ret < 0)
    // {
    //     SMLOGE("SM_SDCard_getInfo error\n");
    //     return -1;
    // }
    // setSdMountPath(sdcardInfo.stSDCardPartInfo[0].cPath);

    //��ʼ���ļ�������
    // ret = updateFileList();
    // if (ret < 0)
    // {
    //     SMLOGE("updateFileList error\n");
    //     return -1;
    // }

    //����ͨ��¼��Ŀ¼��Ŀ¼�����ڣ��򴴽�Ŀ¼
    for (size_t i = 0; i < 4; i++)
    {
        char sdMountPath[64] = {0};
        char chnDirName[128] = {0};

        getSdMountPath(sdMountPath);
        sprintf(chnDirName,"%s/%s",sdMountPath, g_channelDirName[i]);
        if(!isDirectoryExists(chnDirName))
        {
            umask(0);
            if (mkdir(chnDirName, 0777) != 0) {
                SMLOGE("mkdir error!!!\n");
                return -1;
            }      
        }
    }
    
    return 0;
}

/* ȥ��ʼ����Ƶ�ļ�����ģ�� */
int JM_AVRecordFile_deinit()
{
    //sd������·������Ϊ��
    setSdMountPath("");

    //¼�Ƹ�ʽ����ΪĬ��ֵ
    strcpy(g_fileSuffix, ".mp4");

    pthread_mutex_lock(&g_fileListMutex);
    
    //�ͷŴ���ļ��б��Ŀռ�
    if (g_fileList.fileNodeList != NULL)
    {
        free(g_fileList.fileNodeList);
        g_fileList.fileNodeList = NULL;
    }
    
    pthread_mutex_unlock(&g_fileListMutex);
    return 0;
}


/************************************* ��Ƶ¼����ؽӿ� ********************************/
/* ���sd���ռ䣬���ڿռ䲻��ʱɾ��ʱ�����С���ļ� */
int rmOldFile()
{
    int ret;
    int sdSpace = 200; //sd�����ÿռ�
    int delete_count = 50;  //����ɾ������
    // SM_SDCARD_INFO_S sdcardInfo;

    while (delete_count--)
    {
        //��ȡsd����Ϣ
        // ret = SM_SDCard_getInfo(&sdcardInfo);
        // if (ret < 0)
        // {
        //     SMLOGE("SM_SDCard_getInfo error\n");
        //     return -1;
        // }

        // sdSpace = sdcardInfo.stSDCardPartInfo[0].u64FreeSize/MB_SIZE;

        //��ʣ��洢�ռ�С��Ԥ���ռ�ʱ��ɾ�����ϵ��ļ�
        if (sdSpace < SD_CARD_RESERVED_SPACE)
        {
            ret = deleteFileNode();
            if (ret < 0)
            {
                SMLOGE("deleteFileNode error\n");
                break;
            }

            SMLOGI("The free space of an sd card is %dMB, smaller than %dMB . The oldest file is deleted.\n", sdSpace, SD_CARD_RESERVED_SPACE);
        }
        else
        {
            break;
        }
    }

    return 0;
}

/* �����ļ�׼����ɾ��������ļ�����ȡҪ�������ļ�����·���� */
char *JM_AVRecordFile_prepare(int channel)
{
    // int ret;

    // ret = rmOldFile();
    // if (ret < 0)
    // {
    //     SMLOGE("rmOldFile error\n");
    //     return NULL;
    // }

    return getTempFilePath(channel);
}

/* ¼���ļ�ͬ��������ʱ�ļ��������� */
// int JM_AVRecordFile_sync(long long startTs, long long endTs, SM_VIDEO_PAYLOAD_TYPE vEncodeType)
int JM_AVRecordFile_sync(int channel, long long startTs, long long endTs, int vEncodeType)
{
    int ret;
    JM_FileNode_S fileNode;
    JM_FilePath_S stFilePath;

    // SM_EncInfo_S encInfo;
    // SM_GetEecInfo(&encInfo);

 // fileNode.deviceType = atoi(encInfo.deviceType);
    fileNode.deviceType = 1;
    fileNode.startStamp = startTs;
    fileNode.endStamp = endTs;
    fileNode.vcodecType = vEncodeType;

    getFilePath(channel, &fileNode, &stFilePath);
    printf("---tyz getFilePath=%s \n" , stFilePath.filePath);
    //Ŀ¼�����ڣ��򴴽�Ŀ¼
    if(!isDirectoryExists(stFilePath.filePath))
    {
        umask(0);
        if (mkdir(stFilePath.filePath, 0777) != 0) {
            SMLOGE("mkdir error!!!\n");
            return -1;
        }      
    }

    ret = rename(getTempFilePath(channel), stFilePath.filePathName);
    if (ret < 0)
    {
        SMLOGE("error, rename failed\n");
        return -1;
    }

    //�������ɹ����ļ���Ϣ����¼���ļ��б�
    // ret = addFileNode(&fileNode);
    // if (ret < 0)
    // {
    //     SMLOGE("error, addFileNode failed\n");
    //     return -1;
    // }
    
    
    return 0;    
}

/************************************* ��Ƶ�ط���ؽӿ� ********************************/

/* ��ȡ��������Ƶ¼��ʱ��� */
int JM_AVRecordFile_GetTimeRange(long long startTime, long long endTime, int page, int numInPage, JM_FileNode_S *fileNodeList, int *count)
{
    int i = 0, j = 0, transId;
    int pageTmp = page;
    int numInPageTmp = numInPage;
    int rangeCount = 0;
    JM_FileNode_S *fileNodeListTmp = fileNodeList;

    rangeCount = 0;
    pthread_mutex_lock(&g_fileListMutex);
    //�б�Ϊ����ֱ�ӷ���
    if (g_fileList.fileNodeList == NULL)
    {
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }
    
    //����û�з��Ϸ�Χ������Ƶ¼���ļ�
    for (i = 0; i < g_fileList.count; i++)
    {
        transId = (g_fileList.headIndex + i) % g_fileList.listSize;

        if ((g_fileList.fileNodeList[transId].startStamp <= startTime) 
            && g_fileList.fileNodeList[transId].endStamp > startTime )
        {
            fileNodeListTmp[j].startStamp = startTime;
            break;
        }
        else if ((g_fileList.fileNodeList[transId].startStamp > startTime)
            && (g_fileList.fileNodeList[transId].startStamp < endTime))
        {
            fileNodeListTmp[j].startStamp = g_fileList.fileNodeList[transId].startStamp;
            break;
        }
    }
    
    //û���ҵ���ֱ�ӷ���
    if (i == g_fileList.count)
    {
        SMLOGE("No file matching the scope was found!\n");
        pthread_mutex_unlock(&g_fileListMutex);
        return -1;
    }

    //�ļ�����ʱ����Ҫ��ѯ�Ľ���ʱ�䷶Χ��
    transId = (g_fileList.headIndex + i) % g_fileList.listSize;
    fileNodeListTmp[j].vcodecType = g_fileList.fileNodeList[transId].vcodecType;

    if (g_fileList.fileNodeList[transId].endStamp < endTime)
    {
         fileNodeListTmp[j].endStamp = g_fileList.fileNodeList[transId].endStamp;
         i++;
    }
    else //�ļ�����ʱ�������Ҫ��ѯ�Ľ���ʱ��(ֱ�ӷ��ؽ��)
    {
        fileNodeListTmp[rangeCount].endStamp = endTime;
        rangeCount = j + 1; //j + 1����ҳ���ʱ�����
        pthread_mutex_unlock(&g_fileListMutex);
        return 0;
    }

    for (; i < g_fileList.count; i++)
    {

        //¼��ʱ��Ƭ������������������ҳ��ʱ�������Ϊ64��j+1Ϊ65ʱ�͵�����һҳ����
        if (j + 1 > numInPageTmp)
        {
            //�ж�ҳ��������
            if (pageTmp > 0)
            {
                //��֮ǰ�ֶε�ֵ����
                fileNodeListTmp[0] = fileNodeListTmp[j];
                j = 0;
                pageTmp--;

            }
            else if(pageTmp == 0)
            {
                SMLOGW("numInPage is %d,page is full\n",j + 1);
                break;
            }
            else
            {
                SMLOGW("page Values are not legal, is %d\n",pageTmp);
                break;
            }
        }
        
        transId = (g_fileList.headIndex + i) % g_fileList.listSize;

        //�ļ�����ʱ����Ҫ��ѯ�Ľ���ʱ�䷶Χ��
        if (g_fileList.fileNodeList[transId].endStamp <= endTime)
        {
            if (((g_fileList.fileNodeList[transId].startStamp == fileNodeListTmp[j].endStamp) || (g_fileList.fileNodeList[transId].startStamp == fileNodeListTmp[j].endStamp + 1))
                && (fileNodeListTmp[j].vcodecType == g_fileList.fileNodeList[transId].vcodecType))
            {
                fileNodeListTmp[j].endStamp = g_fileList.fileNodeList[transId].endStamp;
            }
            else
            {
                j++;
                fileNodeListTmp[j].startStamp = g_fileList.fileNodeList[transId].startStamp;
                fileNodeListTmp[j].endStamp = g_fileList.fileNodeList[transId].endStamp;
                fileNodeListTmp[j].vcodecType = g_fileList.fileNodeList[transId].vcodecType;
            }
        }
        else if (g_fileList.fileNodeList[transId].startStamp < endTime)
        {
            if (((g_fileList.fileNodeList[transId].startStamp == fileNodeListTmp[j].endStamp) || (g_fileList.fileNodeList[transId].startStamp == fileNodeListTmp[j].endStamp + 1))
                && (fileNodeListTmp[j].vcodecType == g_fileList.fileNodeList[transId].vcodecType))
            {
                fileNodeListTmp[j].endStamp = endTime;
            }
            else
            {
                j++;
                fileNodeListTmp[j].startStamp = g_fileList.fileNodeList[transId].startStamp;
                fileNodeListTmp[j].endStamp = endTime;
                fileNodeListTmp[j].vcodecType = g_fileList.fileNodeList[transId].vcodecType;
            }

            break;
        }
        else if(g_fileList.fileNodeList[transId].startStamp >= endTime)
        {
            break;
        }
    }
    pthread_mutex_unlock(&g_fileListMutex);

    rangeCount = j+1;
    *count = rangeCount;

    return 0;
}

/* ����������ȡ�ļ��� */
int JM_AVRecordFile_GetFilePathById(int fileIndex, char *filePath)
{
    if (NULL == filePath)
    {
        SMLOGE("error,index Does not exist\n");
        return -1;
    }

    int ret;
    JM_FileNode_S fileNode;
    JM_FilePath_S stFilePath;

    ret = getFileNodeInfo(fileIndex, &fileNode);
    if (ret < 0)
    {
        SMLOGE("error, getFileNodeInfo failed");
        return -1;
    }
    
    getFilePath(0, &fileNode, &stFilePath);

    strcpy(filePath, stFilePath.filePathName);
    
    return 0;
}

/* ����ʱ�����ȡ�ļ����� */
int JM_AVRecordFile_GetFileIdByTs(long long timestamp)
{
    return findFileNodeId(timestamp);
}

/* ��ȡ��һ���ļ����� */
int JM_AVRecordFile_GetNextId(int index)
{
    return getNextFileNodeId(index);
}

/* ��ȡ��������Ϣ */
int JM_AVRecordFile_GetInfoById(int index, JM_FileNode_S *fileNode)
{
    return getFileNodeInfo(index, fileNode);
}