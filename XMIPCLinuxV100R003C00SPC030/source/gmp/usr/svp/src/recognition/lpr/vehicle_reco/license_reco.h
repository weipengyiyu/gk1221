#ifndef __LISENCE_CLASS_H__
#define __LISENCE_CLASS_H__
#include "../ipu_common/ipu_sdk_sample.h"
#include <vector>
#include "c_def.h"
#include <mutex>
#include "../cvi_utils/warp_perspective.h"


using namespace std;

class CLicenseReco : public IPUSDKSAMPLE 
{
public:
    CLicenseReco();
    virtual ~CLicenseReco();

    virtual int Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format);

    //点关键点输入，存在缩放和仿射变换
    virtual int Process(xmedia_video_frame_info& src_frame, cv_rect_t& k_box, cv_point_t* key_points, std::string& license, float &license_score, vector<cv_plate_char_t> &chars);
    
    //直接识别接口
    virtual int Process_Extend(xmedia_video_frame_info& src_frame, std::string& license, float &license_score, int &license_color, float &license_color_source, vector<cv_plate_char_t> &chars);

    virtual int DeInit();

    xmedia_video_frame_info m_align_image;

    xmedia_u64 m_align_image_viraddr;
private:

    int src_w;
    int src_h;

    int m_input_w;
    int m_input_h;

    std::vector<Tensor> _output_tensor;

    Eigen::Vector2f m_dstPointE[4];

    std::mutex m_mutex;
};


#endif
