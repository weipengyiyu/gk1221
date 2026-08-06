#include "license_color.h"
#include "../cvi_utils/cvi_media_sdk.h"
#include "../cvi_utils/cvi_ive.h"
#include <cmath>
#include <sys/time.h>

inline float sigmoid(const float& x)
{
    return (1.0f / ((float)exp((double)(-x)) + 1.0f));
}

inline void sigmoid_all(float* x, const int& size)
{
    for (int i = 0; i < size; i++)
    {
        x[i] = (float)(1.0f / ((double)std::exp((double)(-x[i])) + 1.0f));
    }
    return;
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

CLicenseColor::CLicenseColor()
{

}

CLicenseColor::~CLicenseColor()
{
    DeInit();
}

int CLicenseColor::Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    int ret = 0;
    //调用基类的初始化方法
    ret = IPUSDKSAMPLE::Init(model_path, model_type, format);
    if(XMEDIA_SUCCESS != ret)
    {
        return ret;
    }

    m_input_w = input.tensor[0].shape.dims[3];
    m_input_h = input.tensor[0].shape.dims[2];
    xmedia_char *buf_name = (xmedia_char *)"CLicenseColor_buf";
    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &input_phy, (xmedia_void**)&input_vir,
                                m_input_h * m_input_w * 3 >> 1);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "CLicenseColor_buf svp_mmz_alloc_and_map failed!\n");
        return XMEDIA_FAILURE;
    }
    ret = creat_video_frame_byaddr(input_vir, input_phy, m_input_w, m_input_h, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                               &m_align_image, m_align_image_viraddr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "CLicenseColor creat_video_frame_byaddr failed!\n");
        return XMEDIA_FAILURE;
    }

    for (xmedia_cl_u32 i = 0; i < output.num; i++) {
        Tensor tmp;
      output_size[i] = output.tensor[i].shape.dims[0] * output.tensor[i].shape.dims[1] * output.tensor[i].shape.pch[1];
        tmp.data = (float *)malloc(output_size[i] * sizeof(float));
        _output_tensor.push_back(tmp);
    }

    return XMEDIA_SUCCESS;
}

int CLicenseColor::DeInit()
{
	std::lock_guard<std::mutex> lg(m_mutex);
	IPUSDKSAMPLE::DeInit();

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

	return XMEDIA_SUCCESS;
}


int CLicenseColor::Process(xmedia_video_frame_info& src_frame, cv_rect_t& k_box, cv_point_t* key_points, int& plate_color, float &color_score)
{

    std::lock_guard<std::mutex> lg(m_mutex);



    cv_rect_t s_roi(k_box.x - k_box.width*0.1, k_box.y - k_box.height*0.1, k_box.width*1.2, k_box.height*1.2);
    //cv_rect_t s_roi(k_box.x, k_box.y, k_box.width, k_box.height);


    cv_rect_t src_roi(0, 0, src_frame.frame.width, src_frame.frame.height);
    s_roi = GetRectIntersect(src_roi, s_roi);
    
    s_roi.x = ALIGN_DOWN(s_roi.x, 2);
    s_roi.y = ALIGN_DOWN(s_roi.y, 2);
    s_roi.width = ALIGN_DOWN(s_roi.width, 2);
    s_roi.height = ALIGN_DOWN(s_roi.height, 2);

    api_cv_roi_resize(&src_frame, s_roi, &m_align_image);

    IPUSDKSAMPLE::Predict();

	for (xmedia_cl_u32 i = 0; i < output.num; i++)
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
    float *feature = (float*)_output_tensor[0].data;
    sigmoid_all(feature, output_size[0]);
    color_score = 0.f;
    plate_color = Argmax(feature, output_size[0], color_score);

    return XMEDIA_SUCCESS;
}

int CLicenseColor::Process_Extend(const xmedia_video_frame_info& image, xmedia_u64 &image_viraddr,int& plate_color, float &color_score)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    // todo
    xmedia_ive_image_s src_ive_image = FRAME_TO_IVE_IMAGE(image, image_viraddr);
    xmedia_ive_image_s dst_ive_image = FRAME_TO_IVE_IMAGE(m_align_image, m_align_image_viraddr);
    int ret = ive_dma(src_ive_image, dst_ive_image);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "LicenseColor ive_dma failed!\n");
        return ret;
    }
    IPUSDKSAMPLE::Predict();
    for (xmedia_cl_u32 i = 0; i < output.num; i++)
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

    float *feature = (float*)_output_tensor[0].data;
    sigmoid_all(feature, output_size[0]);
    color_score = 0.f;
    plate_color = Argmax(feature, output_size[0], color_score);

    return XMEDIA_SUCCESS;

}
