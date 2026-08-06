#ifndef IPU_BASE_SAMPLE_H_
#define IPU_BASE_SAMPLE_H_

#include <iostream>
#include <vector>

#include "xmedia_cl.h"
#include "xmedia_sys.h"
#include "svp_core.h"
typedef struct Tensor_S{
    int channel;
    int height;
    int width;
    float *data;
} Tensor;

#define OPEN_ENCRYPT    1


#ifndef ALIGN_DOWN
#define ALIGN_DOWN(value, align) (((value)/(align))*(align))
#endif

#define XMM1 1

#define ALIGN_BYTE 16
#define DEFAULT_INOUT_NUM 16
#define ALIGN_FUNC(A, ALIGN) \
    ((((A) % (ALIGN)) == 0) ? (A) : ((A) + (ALIGN) - ((A) % (ALIGN))))


class IPUSDKSAMPLE {
public:
    IPUSDKSAMPLE();
    virtual ~IPUSDKSAMPLE();

    //为了内存优化 找出所有模型中最大的值
    // int Find_Max_VariableSize(std::vector<std::string>& all_model_path);
    virtual int xmedia_cl_graph_loadmodel_fromMem_WithKey(const std::string model_path, const unsigned char* ext_key, xmedia_cl_context context);

    virtual int Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format);

    virtual int Predict();
    
    virtual int DeInit();

    xmedia_cl_u32 worksize, weightsize, inputsize = 0, outputsize = 0;

    xmedia_cl_u32 input_num = 0, output_num = 0;

    xmedia_cl_tensor_info_inout input = { 0 }, output = { 0 };

    xmedia_cl_s32 output_size[DEFAULT_INOUT_NUM] = { 0 };

    xmedia_void * input_vir = NULL;
    xmedia_cl_u64 input_phy;
    xmedia_npu_model npu_model;
    xmedia_svp_modules svp_model;
    xmedia_cl_graph graph = NULL; 

};

#endif // IPU_BASE_COMMON_H_
