#ifndef __VEHICLE_TYPE_H__
#define __VEHICLE_TYPE_H__
#include "../ipu_common/ipu_sdk_sample.h"
#include <vector>
#include "c_def.h"
#include <mutex>
#include <string>

using namespace std;

struct VehicleTypeResult {
    int typeValue{0};
    float typeScore{0.0};
    int colorValue{0};
    float colorScore{0.0};
};

class VehicleType : public IPUSDKSAMPLE
{
public:
    VehicleType();
    virtual ~VehicleType();

    virtual int Init(const std::string& model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format);

    virtual int Process(xmedia_video_frame_info& src_frame, const cv_rect_t& k_box, VehicleTypeResult &result);

    virtual int Process(xmedia_video_frame_info& src_frame, xmedia_u64 &image_viraddr, VehicleTypeResult &result);
    
    virtual int DeInit();
private:
    int src_w;
    int src_h;

    int m_input_w;
    int m_input_h;

    xmedia_video_frame_info m_align_image;
    xmedia_u64 m_align_image_viraddr;
    std::vector<Tensor> _output_tensor;
    std::mutex m_mutex;
};
#endif
