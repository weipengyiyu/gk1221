#include "vehicle_type.h"
#include <cmath>
//#include "../utils/bmp.h"
#include "../cvi_utils/cvi_media_sdk.h"
#include "../cvi_utils/cvi_ive.h"
//#include "../utils/arm_mat_util.h"
#include <sys/time.h>

static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout)
{
    if (inout != NULL) {
        if (inout->tensor != NULL) {
            free(inout->tensor);
            inout->tensor = NULL;
        }
    }
}
inline void softmax(float *array, int size) 
{
	float max_val = array[0];
	for (int i = 0; i < size; i++) {
		if (array[i] > max_val) {
			max_val = array[i];
		}
	}
	
    float sum = 0.0;
	for (int i = 0; i < size; i++) {
		sum += std::exp(array[i] - max_val);
	}
	for (int i = 0; i < size; i++) {
		array[i] = std::exp(array[i] - max_val) / sum;
	}
}

inline int Argmax(const float *array, int size, float& max_score) {
    float max_value = array[0];
    int index = 0;
    for (int i = 0; i < size; i++) {
        if (max_value < array[i]) {
            max_value = array[i];
            index = i;
        }
    }
    max_score = max_value;
    return index;
}

VehicleType::VehicleType()
{

}

VehicleType::~VehicleType()
{
    DeInit();
}

int VehicleType::Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    int ret = 0;
    //调用基类的初始化方法
    ret = IPUSDKSAMPLE::Init(model_path, model_type, format);
    if(0 != ret)
    {
        return ret;
    }
    if (1) {

        //获取网络固定输入
        m_input_w = input.tensor[0].shape.dims[3];
        m_input_h = input.tensor[0].shape.dims[2];

       xmedia_char *buf_name = (xmedia_char *)"VehicleType_buf";
        ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &input_phy, (xmedia_void**)&input_vir,
                                m_input_h * m_input_w * 3 >> 1);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "VehicleType_buf svp_mmz_alloc_and_map failed!\n");
            return XMEDIA_FAILURE;
        }
        ret = creat_video_frame_byaddr(input_vir, input_phy, m_input_w, m_input_h, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                   &m_align_image, m_align_image_viraddr);

        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "VehicleType creat_video_frame_byaddr failed!\n");
            return XMEDIA_FAILURE;
        }

        for (uint32_t i = 0; i < output.num; i++) {
            Tensor tmp;
            tmp.channel = output.tensor[i].shape.dims[1];
            tmp.height = output.tensor[i].shape.dims[2];
            tmp.width = output.tensor[i].shape.dims[3];
            output_size[i] = output.tensor[i].shape.dims[0] * output.tensor[i].shape.dims[1] * output.tensor[i].shape.pch[1];
            tmp.data = (float *)malloc(output_size[i] * sizeof(float));
            _output_tensor.push_back(tmp);
        }
    }

    return 0;
}

int VehicleType::DeInit()
{
    std::lock_guard<std::mutex> lg(m_mutex);
    IPUSDKSAMPLE::DeInit();
    if (npu_model.graph != NULL) {
      free(npu_model.output_size);
      free_inout_tensor_mem(&npu_model.output);
      free_inout_tensor_mem(&npu_model.input);
      xmedia_cl_graph_unload(npu_model.graph);
      npu_model.graph = NULL;
    }

    for(size_t i = 0; i<_output_tensor.size(); i++)
    {
        if(NULL != _output_tensor[i].data)
        {
            free(_output_tensor[i].data);
            _output_tensor[i].data = NULL;
        }
    }

    if (input_vir != XMEDIA_NULL) {
        svp_mmz_unmap_and_free(input_phy, input_vir);
    }
	return 0;
}

int VehicleType::Process(xmedia_video_frame_info& src_frame, const cv_rect_t& k_box, VehicleTypeResult &result)
{

    std::lock_guard<std::mutex> lg(m_mutex);
    cv_rect_t s_roi;
    s_roi.x = ALIGN_DOWN(k_box.x, 2);
    s_roi.y = ALIGN_DOWN(k_box.y, 2);
    s_roi.width = ALIGN_DOWN(k_box.width, 2);
    s_roi.height = ALIGN_DOWN(k_box.height, 2);

    api_cv_roi_resize(&src_frame, s_roi, &m_align_image);

    IPUSDKSAMPLE::Predict();
    for (uint32_t i = 0; i < output.num; i++)
    {
        unsigned char *i8_8b_out = (unsigned char *)output.tensor[i].addr; // type 1 ,unint8
        float *out_data = _output_tensor[i].data;
        float q_scale = output.tensor[i].quant.scale;
        int q_zp = output.tensor[i].quant.zp;
        for (int ix = 0; ix < output_size[i]; ix++)
        {
            out_data[ix] = q_scale * ((int)(i8_8b_out[ix]) - q_zp);
        }
    }

    float *typeData = (float*)_output_tensor[0].data;
    float *colorData = (float*)_output_tensor[1].data;

    float typeMaxScore = 0.0;
    softmax(typeData, output_size[0]);
    int typeMaxIdx = Argmax(typeData, output_size[0], typeMaxScore);
    
    float colorMaxScore = 0.0;
    softmax(colorData, output_size[1]);
    int colorMaxIdx = Argmax(colorData, output_size[1], colorMaxScore);

    result.typeValue = typeMaxIdx;
    result.typeScore = typeMaxScore;
    result.colorValue = colorMaxIdx;
    result.colorScore = colorMaxScore;
    return 0;
}

int VehicleType::Process(xmedia_video_frame_info& src_frame, xmedia_u64 &image_viraddr, VehicleTypeResult &result)
{
	std::lock_guard<std::mutex> lg(m_mutex);

	xmedia_ive_image_s src_ive_image = FRAME_TO_IVE_IMAGE(src_frame, image_viraddr);
	xmedia_ive_image_s dst_ive_image = FRAME_TO_IVE_IMAGE(m_align_image, m_align_image_viraddr);
	int ret = ive_dma(src_ive_image, dst_ive_image);
  if (ret != 0) {
    printf("ive dma error");
    return ret;
  }
	IPUSDKSAMPLE::Predict();

	for (uint32_t i = 0; i < output.num; i++)
    {
        unsigned char *i8_8b_out = (unsigned char *)output.tensor[i].addr; // type 1 ,unint8
        float *out_data = _output_tensor[i].data;
        float q_scale = output.tensor[i].quant.scale;
        int q_zp = output.tensor[i].quant.zp;
        for (int ix = 0; ix < output_size[i]; ix++)
        {
            out_data[ix] = q_scale * ((int)(i8_8b_out[ix]) - q_zp);
        }
    }

    float *typeData = (float*)_output_tensor[0].data;
    float *colorData = (float*)_output_tensor[1].data;

    float typeMaxScore = 0.0;
    softmax(typeData, output_size[0]);
    int typeMaxIdx = Argmax(typeData, output_size[0], typeMaxScore);
    
    float colorMaxScore = 0.0;
    softmax(colorData, output_size[1]);
    int colorMaxIdx = Argmax(colorData, output_size[1], colorMaxScore);
    
	result.typeValue = typeMaxIdx;
	result.typeScore = typeMaxScore;
	result.colorValue = colorMaxIdx;
	result.colorScore = colorMaxScore;

	return 0;
}
