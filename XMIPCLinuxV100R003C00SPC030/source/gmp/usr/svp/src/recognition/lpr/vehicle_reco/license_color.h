#ifndef __LISENCE_COLOR_H__
#define __LISENCE_COLOR_H__
#include "../ipu_common/ipu_sdk_sample.h"
#include <vector>
#include "c_def.h"
#include <mutex>

using namespace std;

class CLicenseColor : public IPUSDKSAMPLE
{
public:
    CLicenseColor();
    virtual ~CLicenseColor();

    virtual int Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format);

    //点关键点输入，存在缩放和仿射变换
    virtual int Process(xmedia_video_frame_info& src_frame, cv_rect_t& k_box, cv_point_t* key_points, int& plate_color, float &color_score);
    
    //直接识别接口
    virtual int Process_Extend(const xmedia_video_frame_info& src_frame, xmedia_u64 &image_viraddr, int& plate_color, float &color_score);

    virtual int DeInit();

private:

    int src_w;
    int src_h;

    int m_input_w;
    int m_input_h;

    std::vector<Tensor> _output_tensor;

    xmedia_video_frame_info m_align_image;

    xmedia_u64 m_align_image_viraddr;

    std::mutex m_mutex;
};


#endif
