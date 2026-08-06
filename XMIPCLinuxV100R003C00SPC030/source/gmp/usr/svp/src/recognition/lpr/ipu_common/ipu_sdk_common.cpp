#include "ipu_sdk_common.h"
#include <sys/time.h>

#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <string.h>



IPUSDKCOMMON::IPUSDKCOMMON() 
{
    // memset(&m_OfflineModelInfo, 0, sizeof(MI_IPU_OfflineModelStaticInfo_t));
    max_binsize = 0;
}

IPUSDKCOMMON::~IPUSDKCOMMON() 
{

}

static int _getsize_model(char* filename)
{
	FILE *bin_fd;
	unsigned int bin_size = 0;

	bin_fd = fopen(filename, "rb");
	if (!bin_fd) {
		printf("get bin(%s) size fail\n", filename);
		return (-1);
	}

	fseek(bin_fd, 0, SEEK_END);
	bin_size = ftell(bin_fd);
	fseek(bin_fd, 0, SEEK_SET);
	fclose(bin_fd);

	return bin_size;
}

int IPUSDKCOMMON::Find_Max_VariableSize(std::vector<std::string>& all_model_path)
{
    for(size_t i = 0; i<all_model_path.size(); i++)
    {
        int tmp_Maxbinsize;
        char model_path[128] = "";
        int len = all_model_path[i].length();
        all_model_path[i].copy(model_path,len,0);//从零开始拷贝
        std::cout<<"model_path:"<<model_path<<std::endl;
        #if 1
        tmp_Maxbinsize		= _getsize_model(model_path);
        #else
        char *pmem = NULL;
        int fd = 0;
        struct stat sb;
        fd = open(model_path, O_RDONLY);
        if (fd < 0)
        {
            perror("open");
            return -1;
        }
        memset(&sb, 0, sizeof(sb));
        if (fstat(fd, &sb) < 0)
        {
            perror("fstat");
            return -1;
        }
        std::cout<<"the img is 16 byte alignment "<<(sb.st_size&15)<<std::endl;
        pmem = (char *)mmap(NULL, sb.st_size, PROT_READ, MAP_SHARED, fd, 0);
        if (pmem == NULL)
        {
            perror("mmap");
            return -1;
        }

        if(MI_SUCCESS != MI_IPU_GetOfflineModeStaticInfo(H2SerializedReadFunc_2, pmem, &tmp_ModelInfo))
        {
            std::cout<<"get model variable buffer size failed!"<<std::endl;
            return -1;
        }
        munmap(pmem, sb.st_size);
        close(fd);
        #endif
        
        //printf("current tmp bufsize:%ld\n", tmp_Maxbinsize);
        if(tmp_Maxbinsize > max_binsize)
        {
            max_binsize = tmp_Maxbinsize;
        }
    }
    return 0;
}

int IPUSDKCOMMON::Find_All_VariableSize(std::vector<std::string>& all_model_path)
{
    all_binsize.clear();
    for(size_t i = 0; i<all_model_path.size(); i++)
    {
        int tmp_Maxbinsize;
        char model_path[128] = "";
        int len = all_model_path[i].length();
        all_model_path[i].copy(model_path,len,0);//从零开始拷贝
        std::cout<<"model_path:"<<model_path<<std::endl;
        #if 1
        tmp_Maxbinsize		= _getsize_model(model_path);
        #else
        char *pmem = NULL;
        int fd = 0;
        struct stat sb;
        fd = open(model_path, O_RDONLY);
        if (fd < 0)
        {
            perror("open");
            return -1;
        }
        memset(&sb, 0, sizeof(sb));
        if (fstat(fd, &sb) < 0)
        {
            perror("fstat");
            return -1;
        }
        std::cout<<"the img is 16 byte alignment "<<(sb.st_size&15)<<std::endl;
        pmem = (char *)mmap(NULL, sb.st_size, PROT_READ, MAP_SHARED, fd, 0);
        if (pmem == NULL)
        {
            perror("mmap");
            return -1;
        }

        if(MI_SUCCESS != MI_IPU_GetOfflineModeStaticInfo(H2SerializedReadFunc_2, pmem, &tmp_ModelInfo))
        {
            std::cout<<"get model variable buffer size failed!"<<std::endl;
            return -1;
        }
        munmap(pmem, sb.st_size);
        close(fd);
        #endif
        
        //printf("current tmp bufsize:%ld\n", tmp_Maxbinsize);
        all_binsize.push_back(tmp_Maxbinsize);
    }
    return 0;
}

int IPUSDKCOMMON::Create_Device()
{
    xmedia_cl_s32 ret = XMEDIA_CL_SUCCESS;

    xmedia_cl_s32 err_code = 0;
    xmedia_cl_s32 err;

    // 运行时初始化
    if (false == npu_is_init)
    {
        ret = xmedia_cl_init();
        if (ret != XMEDIA_CL_SUCCESS)
        {
            printf("xmedia_cl_init err, errno %d\n", ret);
            return ret;
        }
        npu_is_init = true;
    }
    else
    {
        printf("xmedia_cl_init: already inited. \n");
    }


    //第一次调用该接口获取设备数量
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, NULL, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        goto ERROR;
    }
    devices = (xmedia_cl_device_id *)calloc(num_devices, sizeof(xmedia_cl_device_id));
    if (devices == NULL) {
        printf("calloc err\n");
        ret = XMEDIA_CL_OUT_OF_HOST_MEMORY;
        goto ERROR;
    }

    //第二次调用该接口传递获取到的设备数量申请设备资源
    ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, devices, &num_devices);
    if (ret != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_get_device_ids err, errno %d\n", ret);
        free(devices);
        xmedia_cl_uninit();
        return ret;
    }

    //创建资源管理的对象
    context = xmedia_cl_create_context(num_devices, devices, &err_code);
    if (err_code != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_create_context err, errno %d\n", ret);
        goto ERROR;
    }

    return ret;
ERROR:
    //释放资源
    if (context != NULL) {
        err = xmedia_cl_release_context(context);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_context err, errno %d\n", err);
            return err;
        }
    }
    if (devices != NULL) {
        err = xmedia_cl_release_device_ids(devices, &num_devices);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_device_ids err, errno %d\n", err);
            return err;
        }
        free(devices);
    }

    err = xmedia_cl_uninit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_uninit err, errno %d\n", err);
        return err;
    }
    return XMEDIA_CL_SUCCESS;
}

int IPUSDKCOMMON::Destroy_Device()
{
    xmedia_cl_s32 ret = XMEDIA_CL_SUCCESS;

    xmedia_cl_s32 err;

    if (context != NULL) {
        err = xmedia_cl_release_context(context);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_context err, errno %d\n", err);
            return err;
        }
    }
    if (devices != NULL) {
        err = xmedia_cl_release_device_ids(devices, &num_devices);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_release_device_ids err, errno %d\n", err);
            return err;
        }
        free(devices);
    }

    err = xmedia_cl_uninit();
    if (err != XMEDIA_CL_SUCCESS) {
        printf("xmedia_cl_uninit err, errno %d\n", err);
        return err;
    }

    return ret;
}
