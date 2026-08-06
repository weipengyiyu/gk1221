#ifndef IPU_BASE_COMMON_H_
#define IPU_BASE_COMMON_H_

#include "xmedia_cl.h"


#include <iostream>
#include <vector>


class IPUSDKCOMMON {
public:
    IPUSDKCOMMON();
    virtual ~IPUSDKCOMMON();

    // //为了内存优化 找出所有模型中最大的值
    int Find_Max_VariableSize(std::vector<std::string>& all_model_path);

    int Find_All_VariableSize(std::vector<std::string>& all_model_path);

    int Create_Device();

    int Destroy_Device();

    xmedia_cl_context context = NULL;
    

private:
    signed long max_binsize;
    std::vector<signed long> all_binsize;

    bool npu_is_init = false;
    
    xmedia_cl_u32 num_devices = 0;
    xmedia_cl_device_id *devices = NULL;
};

#endif // IPU_BASE_COMMON_H_
