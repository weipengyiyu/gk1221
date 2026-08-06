#include "ipu_sdk_sample.h"
#include <sys/time.h>

#include <unistd.h>
#include "stdio.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <string.h>

#include "ipu_sdk_common.h"
#include "xmedia_svp.h"
#include "svp_core.h"
/*

static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout inout)
{
    if (inout.tensor != NULL) {
        free(inout.tensor);
    }
}
*/

int IPUSDKSAMPLE::xmedia_cl_graph_loadmodel_fromMem_WithKey(const std::string model_path, const unsigned char* ext_key, xmedia_cl_context context)
{

    return 0;
}


IPUSDKSAMPLE::IPUSDKSAMPLE() 
{

}

IPUSDKSAMPLE::~IPUSDKSAMPLE() 
{
    
}


int IPUSDKSAMPLE::Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format)
{

    svp_model.load_mode = model_type;
    svp_model.pathname = (char*)model_path.c_str();
    svp_model.format = format;
    int ret = npu_load_model(&svp_model, &npu_model);
    if (ret != 0) {
      printf("model  %s load error\n", model_path.c_str());
      return ret;
    }
    input = npu_model.input;
    output = npu_model.output;
    graph = npu_model.graph;

    return XMEDIA_CL_SUCCESS;
}

int IPUSDKSAMPLE::DeInit()
{
    //xmedia_cl_s32 i = 0;
    //释放资源
    //free_inout_tensor_mem(input);
    //free_inout_tensor_mem(output);
    npu_unload_model(&npu_model);
    /*
    xmedia_cl_s32 err;
    if (graph != NULL) {
        err = xmedia_cl_graph_unload(graph);
        if (err != XMEDIA_CL_SUCCESS) {
            printf("xmedia_cl_graph_unload err, errno %d\n", err);
            return err;
        }
    }*/
    //-------------------------------------------------------
    return 0;
}



int IPUSDKSAMPLE::Predict()
{
    input.tensor[0].addr = input_vir;
    npu_run_model(&npu_model, input_phy);
    return 0;
}
