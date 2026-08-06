#ifndef __YOLOV5_DETECTS_H__
#define __YOLOV5_DETECTS_H__

#include "../ipu_common/ipu_sdk_sample.h"
#include <vector>
#include "c_def.h"
#include <mutex>

typedef struct ObjectDetectionv5_S
{
    int cls_id;
    float confidence;
    cvRectF box;
}ObjectDetectionv5;

typedef struct ObjectLandmarkDetectionv5_S
{
    int cls_id;
    float confidence;
    cvRectF box;
    float kps_score;
    cv_point_t key_points[PLATE_KPS];
}ObjectLandmarkDetectionv5;

enum V5_Type
{
    V5M,
	V5S,
	V5N,
    V5S_RELU,
    V5S_LANDMARK
};


class CYoloV5 : public IPUSDKSAMPLE {
public:
    CYoloV5();
    virtual ~CYoloV5();

    virtual int Init(const std::string model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format,
        const int& ClassNum, std::vector<std::vector<cvSizef>>& anchors, V5_Type net_type, xmedia_char *buf_name);

    virtual int Process(xmedia_video_frame_info& src_frame, std::vector<ObjectDetectionv5>& results);

    virtual int ProcessLandmark(xmedia_video_frame_info& src_frame, const cv_rect_t& roi, std::vector<ObjectLandmarkDetectionv5>& results);
    virtual int ProcessLandmark2(xmedia_video_frame_info& src_frame, const cv_rect_t& roi, std::vector<ObjectLandmarkDetectionv5>& results);

    virtual int ProcessLandmark3(xmedia_video_frame_info& src_frame, std::vector<ObjectLandmarkDetectionv5>& results);
    virtual int DeInit();
    
private:
    int src_w;
    int src_h;

    int m_input_w;
    int m_input_h;

    std::vector<Tensor> _output_tensor;

    int _u32ClassNum;
    int _u32EachGridBbox;
    float _nms_threshold;
    float _conf_threshold;

    std::vector<std::vector<cvSizef>> _default_anchors = {
       {{4, 5}, {8, 10}, {13, 16}},
       {{23,29}, {43, 55}, {73, 105}},
       {{146, 217}, {231, 300}, {335, 433}}};

    std::vector<std::vector<cvSizef>> _anchors;

    xmedia_video_frame_info m_resized_image;

    xmedia_u64 m_resized_image_viraddr;

    std::mutex m_mutex;
};


#endif
