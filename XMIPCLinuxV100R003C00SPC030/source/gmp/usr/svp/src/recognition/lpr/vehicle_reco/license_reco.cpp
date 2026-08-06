#include "license_reco.h"
#include <cmath>
#include "../cvi_utils/cvi_media_sdk.h"
#include <sys/time.h>


#if 1
static std::string decode(std::vector<int> maxindex, vector<float> score, vector<cv_plate_char_t> &chars, int lengh)
{
#if 0
	//effv2
	std::vector<std::string> character = { "_","1","2","3","4","5","6","7","8","9","0","A","B","C","D"
		,"E","F","G","H","J","K","L","M","N","P","Q","R","S","T","U","V","W","X","Y","Z"
		,"桂","贵","冀","吉","京","琼","陕","苏","湘","渝","豫","藏","川","鄂","甘","赣","黑"
		,"沪","津","晋","鲁","蒙","闽","宁","青","挂","皖","新","粤","云","浙","辽","学","警","领","使" };
#else
	//crnn
	std::vector<std::string> character = { "#","1","2","3","4","5","6","7","8","9","0","A","B","C","D"
		,"E","F","G","H","J","K","L","M","N","P","Q","R","S","T","U","V","W","X","Y","Z"
		,"桂","贵","冀","吉","京","琼","陕","苏","湘","渝","豫","藏","川","鄂","甘","赣","黑"
		,"沪","津","晋","鲁","蒙","闽","宁","青","挂","皖","新","粤","云","浙","辽","学","警","领","使","澳","港"};
#endif
	std::string res = "";
	for (int i = 0; i < lengh; i++)
	{
		if (maxindex[i] != 0 && !(i > 0 && maxindex[i - 1] == maxindex[i]))
		{
			cv_plate_char_t char_temp;
			char_temp.index = maxindex[i];
			char_temp.char_score = score[i];
			chars.push_back(char_temp);
			res += character[maxindex[i]];
		}
	}
	return res;
}
#endif


//73  14

/*
static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout)
{
    if (inout != NULL) {
        if (inout->tensor != NULL) {
            free(inout->tensor);
            inout->tensor = NULL;
        }
    }
}
*/
CLicenseReco::CLicenseReco()
{

}

CLicenseReco::~CLicenseReco()
{
    // free_ive_image(m_roi_image);
    DeInit();
}

int CLicenseReco::Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format)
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

        // for (int i = 0; i < input_num; i++) {
        //     printf("input n:%d, c:%d,h:%d,w:%d\n", input.tensor[i].shape.dims[0], input.tensor[i].shape.dims[1], input.tensor[i].shape.dims[2],input.tensor[i].shape.dims[3]);
        //     printf("input p0:%d, p1:%d,p2:%d,p3:%d\n", input.tensor[i].shape.pch[0], input.tensor[i].shape.pch[1], input.tensor[i].shape.pch[2],input.tensor[i].shape.pch[3]);
        // }
        //获取网络固定输入
        m_input_w = input.tensor[0].shape.dims[3];
        m_input_h = input.tensor[0].shape.dims[2];
        if ((xmedia_u32)(m_input_w * m_input_h) != input.tensor[0].shape.pch[1]) {
          if (input.tensor[0].shape.pch[1] == 192* 48) {
            m_input_w = 192; 
            m_input_h = 48;
          } else {
            m_input_w = 128;
            m_input_h = 36;
          }
        }
        xmedia_char *buf_name = (xmedia_char *)"CLicenseReco_buf";
        ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &input_phy, (xmedia_void**)&input_vir,
                                m_input_h * m_input_w * 3 >> 1);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "CLicenseReco_buf svp_mmz_alloc_and_map failed!\n");
            return XMEDIA_FAILURE;
        }
        ret = creat_video_frame_byaddr(input_vir, input_phy, m_input_w, m_input_h, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                                   &m_align_image, m_align_image_viraddr);

        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "CLicenseReco creat_video_frame_byaddr failed!\n");
            return XMEDIA_FAILURE;
        }

        for (xmedia_cl_u32 i = 0; i < output.num; i++) {
            Tensor tmp;
            tmp.channel = output.tensor[i].shape.dims[1];
            tmp.height = output.tensor[i].shape.dims[2];
            tmp.width = output.tensor[i].shape.dims[3];
            output_size[i] = output.tensor[i].shape.dims[0] * output.tensor[i].shape.dims[1] * output.tensor[i].shape.pch[1];
            tmp.data = (float *)malloc(output_size[i] * sizeof(float));
            _output_tensor.push_back(tmp);
        }
    }


    if(m_input_w == 128) {
        m_dstPointE[0] << 10.6, 2.925;
        m_dstPointE[1] << 117.4, 2.925;
        m_dstPointE[2] << 117.4, 33.075;
        m_dstPointE[3] << 10.6, 33.075;
    } else {
        m_dstPointE[0] << 15.9, 3.9;
        m_dstPointE[1] << 176.1, 3.9;
        m_dstPointE[2] << 176.1, 44.1;
        m_dstPointE[3] << 15.9, 44.1;
    }
    return 0;
}

int CLicenseReco::DeInit()
{
    std::lock_guard<std::mutex> lg(m_mutex);
    IPUSDKSAMPLE::DeInit();/*
  if (npu_model.graph != NULL) {
      free(npu_model.output_size);
      free_inout_tensor_mem(&npu_model.output);
      free_inout_tensor_mem(&npu_model.input);
      xmedia_cl_graph_unload(npu_model.graph);
      npu_model.graph = NULL;
  }*/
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

int CLicenseReco::Process(xmedia_video_frame_info& src_frame, cv_rect_t& k_box, cv_point_t* key_points, std::string& license, float &license_score, vector<cv_plate_char_t> &chars)
{

    std::lock_guard<std::mutex> lg(m_mutex);
    int flag =0;
    xmedia_u8* src_data = XMEDIA_NULL;
    Eigen::Vector2f srcPointE[4] = {{(int)key_points[0].x, (int)key_points[0].y}, 
                                    {(int)key_points[1].x, (int)key_points[1].y}, 
                                    {(int)key_points[2].x, (int)key_points[2].y}, 
                                    {(int)key_points[3].x, (int)key_points[3].y}}; // 源点
	// 计算透视变换矩阵
    Eigen::MatrixXf perspectiveMatrix = calculatePerspectiveTransform(srcPointE, m_dstPointE);
    // todo
    /*
    xmedia_u8 *srcData = (xmedia_u8*)src_frame.frame.u64VirAddr[0];
    if (src_frame.stVFrame.u64VirAddr[0] == 0 && src_frame.stVFrame.u32Stride[0] != 0)
    {
        srcData = (xmedia_u8*)XMEDIA_API_SYS_Mmap(src_frame.stVFrame.u64PhyAddr[0],src_frame.stVFrame.u32Stride[0] * src_frame.stVFrame.u32Height * 3 /2) ;
        flag = 1; 
    }
    xmedia_u8 *dstData = (xmedia_u8 *)m_align_image.stVFrame.u64VirAddr[0];
    WarpPerspectiveYUV420(srcData, dstData, perspectiveMatrix,
                          src_frame.stVFrame.u32Width, src_frame.stVFrame.u32Height, src_frame.stVFrame.u32Stride[0], 
                          m_align_image.stVFrame.u32Width, m_align_image.stVFrame.u32Height, m_align_image.stVFrame.u32Stride[0]);
    */
    if (src_frame.frame.stride.y_stride != 0) {
        src_data = (xmedia_u8 *)xmedia_mmz_map(src_frame.frame.addr.y_phy_addr,src_frame.frame.stride.y_stride * src_frame.frame.height * 3/2, XMEDIA_FALSE);
        flag = 1;
    }
    xmedia_u8 *dstData = (xmedia_u8*)m_align_image_viraddr;
    WarpPerspectiveYUV420(src_data, dstData, perspectiveMatrix,
                          src_frame.frame.width, src_frame.frame.height, src_frame.frame.stride.y_stride, 
                          m_align_image.frame.width, m_align_image.frame.height, m_align_image.frame.stride.y_stride);
#if 0
    static int num = 0;
    char name[30];
    std::cout<<"LicenseReco num : "<<num<<std::endl;
    sprintf(name, "warp/warp_192_48_%d.yuv",num++);
    FILE* fp = fopen(name,"w+");
    fwrite(dstData,1, 192 * 48 * 3 / 2,fp);
    fclose(fp);
#endif
    IPUSDKSAMPLE::Predict();
    for (size_t i = 0; i < output.num; i++)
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
    int T = 0;
    if (m_input_w == 128) {
        T = 14;
    } else {
        T = 21;
    }

    const int str_num = 73;
    std::vector<int> resindex;
    vector<float> score;
    for (int ii = 0; ii < T; ii++)
    {
        int index = 0;
        float maxvalue = feature[ii];
        for (int jj = 1; jj < str_num; jj++)
        {
            float f32_tmp = feature[ii + T * jj];
            if (f32_tmp > maxvalue)
            {
                index = jj;
                maxvalue = f32_tmp;
            }
        }
        resindex.push_back(index);

        //计算分数------------------------------------------------
        float sum = 0.f;
        for (int k = 0; k < str_num; ++k)
        {
            int tmp_index = ii + T * k;
            feature[tmp_index] = exp(feature[tmp_index] - maxvalue);    // prevent data overflow
            sum += feature[tmp_index];
        }
        if (sum!= 0.f)
        {
            for (int k = 0; k < str_num; ++k)
            {
                feature[ii + T * k] /= sum;
            }
        }
        score.push_back(feature[ii + T * index]);
        // printf("%s :  %s raw=%d with the maxvalue=%f at index=%d \n", __FUNCTION__, "OUT,   maxvalue= ", ii, feature[ii + T * index], index);
    }

    //printf("size:%d\n", resindex.size());
    //std::cout << "license plate score = " << min_score << ", " << decode(resindex, T) << "\n";
    //license = decode(resindex, T);

    license = decode(resindex, score, chars, T);
    //license = decode(resindex, T);


    // cv::Mat caffeMat(str_num, T, CV_32FC1, feature);
    // softmax(feature, caffeMat.rows, caffeMat.cols);
    
    float outscore = 0;
    for (size_t s = 0; s < score.size(); s++)
    {
        outscore += score[s];
    }
    license_score = outscore / score.size();

    if(flag == 1) {
        xmedia_mmz_unmap(src_data);
    }

    return 0;
}



int CLicenseReco::Process_Extend(xmedia_video_frame_info& image,  std::string& license, float &license_score, int &license_color,float &license_color_source, vector<cv_plate_char_t> &chars)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    //struct timeval tm_before,tm_after;

	cv_rect_t s_roi(0, 0, image.frame.width, image.frame.height);

    //printf("00---x,y,w,h = %d,%d,%d,%d\n",squal_roi.x,squal_roi.y,squal_roi.width, squal_roi.height );

	api_cv_roi_resize(&image, s_roi, &m_align_image);

    
    // gettimeofday(&tm_before, NULL);
    IPUSDKSAMPLE::Predict();
	// gettimeofday(&tm_after,NULL);
	// printf("=====EXT LR_Forward time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);

	//gettimeofday(&tm_before, NULL);
	for (size_t i = 0; i < output_num; i++)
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

    //effv2

    const int T = 14;

    const int str_num = 73;
    std::vector<int> resindex;
    vector<float> score;
    for (int ii = 0; ii < T; ii++)
    {
        int index = 0;
        float maxvalue = feature[ii];
        for (int jj = 1; jj < str_num; jj++)
        {
            float f32_tmp = feature[ii + T * jj];
            if (f32_tmp > maxvalue)
            {
                index = jj;
                maxvalue = f32_tmp;
            }
        }
        resindex.push_back(index);

        //计算分数------------------------------------------------
        float sum = 0.f;
        for (int k = 0; k < str_num; ++k)
        {
            int tmp_index = ii + T * k;
            feature[tmp_index] = exp(feature[tmp_index] - maxvalue);    // prevent data overflow
            sum += feature[tmp_index];
        }
        if (sum!= 0.f)
        {
            for (int k = 0; k < str_num; ++k)
            {
                feature[ii + T * k] /= sum;
            }
        }
        score.push_back(feature[ii + T * index]);
        // printf("%s :  %s raw=%d with the maxvalue=%f at index=%d \n", __FUNCTION__, "OUT,   maxvalue= ", ii, feature[ii + T * index], index);
    }

    //printf("size:%d\n", resindex.size());
    //std::cout << "license plate score = " << min_score << ", " << decode(resindex, T) << "\n";
    //license = decode(resindex, T);

    license = decode(resindex, score, chars, T);
    //license = decode(resindex, T);

    // cv::Mat caffeMat(str_num, T, CV_32FC1, feature);
    // softmax(feature, caffeMat.rows, caffeMat.cols);

    float outscore = 1.0;
    for (size_t s = 0; s < score.size(); s++)
    {
        outscore *= score[s];
    }
    license_score = outscore;
    // printf("license:%s, license_score:%f\n", license.c_str(), outscore);

    license_color = 0; 
    license_color_source = 0.99f; 
    // gettimeofday(&tm_after, NULL);
    // printf("=====>>>>>decode : %d ms\n",(tm_after.tv_sec - tm_before.tv_sec)*1000+(tm_after.tv_usec - tm_before.tv_usec)/1000);


    return 0;

}
