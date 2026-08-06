#include "bz_yolov5.h"
// #include "../utils/bmp.h"
#include <sys/time.h>
#include <algorithm>
#include <fstream>
#include <cmath>
#include "../cvi_utils/cvi_media_sdk.h"

#define NOTRANSPOSED 0

struct Object
{
    cvRectF bbox;
    int class_label;
    float confidence;
};

template <typename T>
T clip(const T &n, const T &lower, const T &upper)
{
    return std::max(lower, std::min(n, upper));
}

template <class ForwardIterator>
inline size_t argmax(ForwardIterator first, ForwardIterator last)
{
    return std::distance(first, std::max_element(first, last));
}

inline double fast_exp(const double& y) {
    double d;
    //*(reinterpret_cast<int*>(&d)) = 0;
    //*(reinterpret_cast<int*>(&d) + 1) = static_cast<int>(1512775 * y + 1072632447);
    int tmp[2];
    tmp[0] = 0;
    tmp[1] = static_cast<int>(1512775 * y + 1072632447);
    memcpy(&d, tmp, sizeof(d));
    return d;
}

inline float fast_exp(const float& x)
{
    union {
        xmedia_u32 i;
        float f;
    } v{};
    v.i = (1 << 23) * (1.4426950409 * x + 126.93490512f);
    return v.f;
}

inline float sigmoid(const float& x)
{
    // return (1.0f / ((float)exp((double)(-x)) + 1.0f));
    return (1.0f / (fast_exp(-x) + 1.0f));
}

void qsort_descent_inplace(std::vector<Object> &objects, int left, int right)
{
    int i = left;
    int j = right;
    float p = objects[(left + right) / 2].confidence;

    while (i <= j)
    {
        while (objects[i].confidence > p)
            i++;
        while (objects[j].confidence < p)
            j--;

        if (i <= j)
        {
            std::swap(objects[i], objects[j]);
            i++;
            j--;
        }
    }

    // #pragma omp parallel sections
    {
        // #pragma omp section
        {
            if (left < j)
                qsort_descent_inplace(objects, left, j);
        }
        // #pragma omp section
        {
            if (right > i)
                qsort_descent_inplace(objects, i, right);
        }
    }
}

void qsort_descent_inplace(std::vector<Object> &objects)
{
    if (objects.empty())
        return;
    qsort_descent_inplace(objects, 0, objects.size() - 1);
}

void qsort_descent_inplace(std::vector<Object> &objects, std::vector<std::vector<PointF> > &landmarks, std::vector<float> &landmark_scores, int left, int right)
{
    int i = left;
    int j = right;

    float p = objects[(left + right) / 2].confidence;

    while (i <= j)
    {
        while (objects[i].confidence > p)
            i++;
        while (objects[j].confidence < p)
            j--;

        if (i <= j)
        {
            std::swap(objects[i], objects[j]);
            std::swap(landmarks[i], landmarks[j]);
            std::swap(landmark_scores[i], landmark_scores[j]);
            i++;
            j--;
        }
    }

    // #pragma omp parallel sections
    {
        // #pragma omp section
        {
            if (left < j)
                qsort_descent_inplace(objects, landmarks, landmark_scores, left, j);
        }
        // #pragma omp section
        {
            if (right > i)
                qsort_descent_inplace(objects, landmarks, landmark_scores, i, right);
        }
    }
}

void qsort_descent_inplace(std::vector<Object> &objects, std::vector<std::vector<PointF> > &landmarks, std::vector<float> &landmark_scores)
{
    if (objects.empty())
        return;

    qsort_descent_inplace(objects, landmarks, landmark_scores, 0, objects.size() - 1);
}

inline float intersection_area(const Object &a, const Object &b)
{
    float axmin = a.bbox.x;
    float axmax = a.bbox.x + a.bbox.width;
    float aymin = a.bbox.y;
    float aymax = a.bbox.y + a.bbox.height;
    float bxmin = b.bbox.x;
    float bxmax = b.bbox.x + b.bbox.width;
    float bymin = b.bbox.y;
    float bymax = b.bbox.y + b.bbox.height;

    if (axmin > bxmax || axmax < bxmin || aymin > bymax || aymax < bymin)
    {
        return 0.f; // no intersection
    }

    float inter_width = std::min(axmax, bxmax) - std::max(axmin, bxmin);
    float inter_height = std::min(aymax, bymax) - std::max(aymin, bymin);
    return inter_height * inter_width;
}

void yolo_nms(std::vector<Object> &objects, std::vector<size_t> &picked, float nms_confidence)
{
    picked.clear();
    const size_t n = objects.size();

    std::vector<float> area(n);
    for (size_t i = 0; i < n; ++i)
    {
        area[i] = objects[i].bbox.area();
    }

    for (size_t i = 0; i < n; ++i)
    {
        const Object &object_a = objects[i];
        int keep = 1;

        for (size_t j = 0; j < picked.size(); ++j)
        {
            const Object &object_b = objects[picked[j]];
            if (object_b.class_label != object_a.class_label) // 类别不一致没有必要做nms
                continue;
            float inter_area = intersection_area(object_a, object_b);
            float union_area = area[i] + area[picked[j]] - inter_area;

            if (inter_area / union_area > nms_confidence)
                keep = 0;
        }
        if (keep)
            picked.push_back(i);
    }

}
//no transpose

inline void parseYolov5Feature( int img_width,
                                int img_height,
                                int num_classes,
                                int feature_index,
                                float conf_threshold,
                                const std::vector<cvSizef> &anchors,
                                const Tensor feature,
                                std::vector<Object>& proposals)
{

    const int stride = static_cast<int>(std::pow(2, feature_index) * 8);
    const int num_grid = feature.height;

    int num_grid_x;
    int num_grid_y;
    if (img_width > img_height)
    {
        num_grid_x = img_width / stride;
        num_grid_y = num_grid / num_grid_x;
    }
    else
    {
        num_grid_y = img_height / stride;
        num_grid_x = num_grid / num_grid_y;
    }


    const int num_class = feature.width - 5;
    int anchor_nums = anchors.size();//3

    float *ptr = feature.data;

    int add_num = feature.width;//5+1
	// #pragma omp parallel for
    for( int a=0; a<anchor_nums; ++a){
		const float anchor_w = anchors[a].width;
        const float anchor_h = anchors[a].height;
        for(int h=0; h<num_grid_y; ++h){
            for(int w=0; w<num_grid_x; ++w){
                const float *cls_ptr =  ptr + 5;
                float score = sigmoid(ptr[4]);
                if(score>=conf_threshold){
                    int cid = argmax(cls_ptr, cls_ptr+num_class);
                    score *=  sigmoid(cls_ptr[cid]);
                    if(score>=conf_threshold){
                        float cx = (sigmoid(ptr[0]) * 2.f - 0.5f + static_cast<float>(w)) * stride;
                        float cy = (sigmoid(ptr[1]) * 2.f - 0.5f + static_cast<float>(h)) * stride;
                        float w_b = powf(sigmoid(ptr[2]) * 2.f, 2) * anchor_w;
                        float h_b = powf(sigmoid(ptr[3]) * 2.f, 2) * anchor_h;

                        Object obj;

                        obj.bbox.x = clip(cx - w_b * 0.5f, 0.f, static_cast<float>(img_width - 1));
                        obj.bbox.y = clip(cy - h_b * 0.5f, 0.f, static_cast<float>(img_height - 1));
                        obj.bbox.width = clip(cx + w_b * 0.5f, 0.f, static_cast<float>(img_width - 1)) - obj.bbox.x;
                        obj.bbox.height = clip(cy + h_b * 0.5f, 0.f, static_cast<float>(img_height - 1)) - obj.bbox.y;
                        obj.confidence = score;
                        obj.class_label = cid;

                        proposals.push_back(obj);
                    }
                }
                // add_num += (5 + num_class);
                // printf("add num :%d\n", add_num);
                ptr += add_num;
            }
        }
    }
}



inline void parseYolov5Feature( int img_width,
                                int img_height,
                                int num_classes,
                                int feature_index,
                                float conf_threshold,
                                const std::vector<cvSizef> &anchors,
                                const Tensor feature,
                                std::vector<Object>& proposals,
                                std::vector<float>& landmark_scores,
                                std::vector<std::vector<PointF>>& landmarks)
{
    const int stride = static_cast<int>(std::pow(2, feature_index) * 8);
    // printf("stride = %d\n",stride);
    const int num_grid = feature.height;

    int num_grid_x;
    int num_grid_y;
    if (img_width > img_height)
    {
        num_grid_x = img_width / stride;
        num_grid_y = num_grid / num_grid_x;
    }
    else
    {
        num_grid_y = img_height / stride;
        num_grid_x = num_grid / num_grid_y;
    }

    int anchor_nums = anchors.size();//3

    float *ptr = feature.data;

    int add_num = feature.width;//5+1
    // #pragma omp parallel for
    for( int a=0; a<anchor_nums; ++a){
        const float anchor_w = anchors[a].width;
        const float anchor_h = anchors[a].height;
        for( int h=0; h<num_grid_y; ++h){
            for( int w=0; w<num_grid_x; ++w){
                float score = sigmoid(ptr[4]);
                if(score>=conf_threshold){
                    float cx = (sigmoid(ptr[0]) * 2.f - 0.5f + static_cast<float>(w)) * stride;
                    float cy = (sigmoid(ptr[1]) * 2.f - 0.5f + static_cast<float>(h)) * stride;
                    float w_b = powf(sigmoid(ptr[2]) * 2.f, 2) * anchor_w;
                    float h_b = powf(sigmoid(ptr[3]) * 2.f, 2) * anchor_h;

                    Object obj;

                    obj.bbox.x = clip(cx - w_b * 0.5f, 0.f, static_cast<float>(img_width - 1));
                    obj.bbox.y = clip(cy - h_b * 0.5f, 0.f, static_cast<float>(img_height - 1));
                    obj.bbox.width = clip(cx + w_b * 0.5f, 0.f, static_cast<float>(img_width - 1)) - obj.bbox.x;
                    obj.bbox.height = clip(cy + h_b * 0.5f, 0.f, static_cast<float>(img_height - 1)) - obj.bbox.y;
                    obj.confidence = sigmoid(ptr[4]);
                    obj.class_label = 0;//cid;

                    proposals.push_back(obj);


                    std::vector<PointF> tmp_mark;

                    landmark_scores.push_back(score);

                    for (int l = 0; l < PLATE_KPS; l++)
                    {
                        float x =(ptr[2*l +5] ) * anchor_w + static_cast<float>(w)* stride;
                        float y =(ptr[2*l +6] ) * anchor_h + static_cast<float>(h)* stride;
                        tmp_mark.emplace_back(x, y);
                    }

                    landmarks.push_back(tmp_mark);
                }
                ptr += add_num;
            }
        }
    }
}

CYoloV5::CYoloV5()
{
	// m_input_w = 672;
    // m_input_h = 384;
}

CYoloV5::~CYoloV5()
{
    DeInit();
}

int CYoloV5::Init(const std::string model_path, const xmedia_svp_model_type model_type, const xmedia_svp_inputdata_format format,
    const int& ClassNum, std::vector<std::vector<cvSizef>>& anchors, V5_Type net_type, xmedia_char *buf_name)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    int ret = 0;
    //调用基类的初始化方法
    ret = IPUSDKSAMPLE::Init(model_path, model_type, format);
    if(0 != ret)
    {
        return ret;
    }

    //获取网络固定输入
    m_input_w = input.tensor[0].shape.dims[3];
    m_input_h = input.tensor[0].shape.dims[2];
    if (m_input_w == 1) {
      if (input.tensor[0].shape.pch[1] == 512 * 288) {
          m_input_w = 512;
          m_input_h = 288;
      }
      if (input.tensor[0].shape.pch[1] == 384 * 224) {
          m_input_w = 384;
          m_input_h = 224;
      }
    }

    ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &input_phy, (xmedia_void**)&input_vir,
                            m_input_h * m_input_w * 3 >> 1);

    if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "Yolov5 svp_mmz_alloc_and_map failed!\n");
            return XMEDIA_FAILURE;
    }
    ret = creat_video_frame_byaddr(input_vir, input_phy, m_input_w, m_input_h, XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420,
                           &m_resized_image, m_resized_image_viraddr);

    for (xmedia_cl_u32 i = 0; i < output.num; i++) {
      Tensor tmp;
      tmp.channel = output.tensor[i].shape.dims[1];
      tmp.height = output.tensor[i].shape.dims[2];
      tmp.width = output.tensor[i].shape.dims[3];
      output_size[i] = output.tensor[i].shape.dims[0] * output.tensor[i].shape.dims[1] * output.tensor[i].shape.pch[1];
      tmp.data = (float *)malloc(output_size[i] * sizeof(float));
      _output_tensor.push_back(tmp);
    }

    _u32ClassNum = ClassNum;//类别数
    _nms_threshold = 0.55;
    _conf_threshold = 0.50;

	if(0 != anchors.size())
    {
        _anchors.assign(anchors.begin(),anchors.end());
    }else{
        _anchors.assign(_default_anchors.begin(),_default_anchors.end());
    }
	return 0;
}

int CYoloV5::DeInit()
{
	std::lock_guard<std::mutex> lg(m_mutex);
	// vehicle detect is normal can't npu_unload_model
	/*
	if (abs(_anchors[0][0].width - 2.623046875) < 0.0001){
      if (npu_model.graph != NULL) {
          free(npu_model.output_size);
          free_inout_tensor_mem(&npu_model.output);
          free_inout_tensor_mem(&npu_model.input);
          xmedia_cl_graph_unload(npu_model.graph);
          npu_model.graph = NULL;
      }
  } else*/ {
	  IPUSDKSAMPLE::DeInit();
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

int CYoloV5::Process(xmedia_video_frame_info& image, std::vector<ObjectDetectionv5>& results)
{

	std::lock_guard<std::mutex> lg(m_mutex);
    //struct timeval tm_before,tm_after;
    src_w = image.frame.width;
    src_h = image.frame.height;

    api_cv_resize(&image, &m_resized_image);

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

    std::vector<Object> proposals;
    for (size_t i = 0; i < _output_tensor.size(); i++)
    {
        parseYolov5Feature(m_input_w,
                            m_input_h,
                            1,
                            int(i),
                            _conf_threshold,
                            _anchors[i],
                            _output_tensor[i],
                            proposals);
    }

    qsort_descent_inplace(proposals);
    std::vector<size_t> picked;
    yolo_nms(proposals, picked, _nms_threshold);
    std::vector<Object> objects(picked.size());

    cvRectF stand_box(0, 0, src_w, src_h);

    //计算保持宽高比之后的scale---------------------------------------------------
    float scalew = float(src_w) / m_input_w;
    float scaleh = float(src_h) / m_input_h;

    for(size_t i = 0; i < picked.size(); ++i)
    {
        
        objects[i] = proposals[picked[i]];
        cvRectF tmp_b;
        tmp_b.x = objects[i].bbox.x * scalew;
        tmp_b.y = objects[i].bbox.y * scaleh;
        tmp_b.width = objects[i].bbox.width * scalew;
        tmp_b.height = objects[i].bbox.height * scaleh;

        ObjectDetectionv5 object_detection;
        
        object_detection.box = GetRectIntersect(tmp_b, stand_box);
        
        object_detection.cls_id = objects[i].class_label;
        object_detection.confidence = objects[i].confidence;
        results.push_back(object_detection);
    }

	return 0;
}

int CYoloV5::ProcessLandmark(xmedia_video_frame_info& image, const cv_rect_t& roi, std::vector<ObjectLandmarkDetectionv5>& results)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    //struct timeval tm_before,tm_after;
    src_w = image.frame.width;
    src_h = image.frame.height;

    //printf("car rect roi = %d,%d,%d,%d\n", roi.x, roi.y, roi.width, roi.height);

    //求方形框
    PointF center(roi.x + roi.width / 2, roi.y + roi.height / 2);
    float size = ALIGN_UP(std::max(int(std::max(roi.width, roi.height) *1.10), std::min(m_input_w, m_input_h)), 2);
    cv_rect_t squal_roi(center.x - size / 2, center.y - size / 2, size, size);

	
    if(squal_roi.x < 0)
    {
        squal_roi.x = 0;
    }
    if(squal_roi.y < 0)
    {
        squal_roi.y = 0;
    }
    if(squal_roi.x + squal_roi.width > src_w)
    {
        squal_roi.x = src_w - squal_roi.width;
    }
    if(squal_roi.y + squal_roi.height > src_h)
    {
        squal_roi.y = src_h - squal_roi.height;
    }

    cv_rect_t imag_roi(0, 0, src_w, src_h);
    squal_roi = GetRectIntersect(imag_roi, squal_roi);
    squal_roi.x = ALIGN_DOWN(squal_roi.x, 2);
    squal_roi.y = ALIGN_DOWN(squal_roi.y, 2);
    squal_roi.width = ALIGN_DOWN(squal_roi.width, 2);
    squal_roi.height = ALIGN_DOWN(squal_roi.height, 2);

    api_cv_roi_resize(&image, squal_roi, &m_resized_image);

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

    std::vector<Object> proposals;
    std::vector<float> landmark_scores;
    std::vector<std::vector<PointF>> landmarks;

    for (size_t i = 0; i < _output_tensor.size(); i++)
    {
        parseYolov5Feature(m_input_w,
                            m_input_h,
                            1,
                            int(i),
                            _conf_threshold,
                            _anchors[i],
                            _output_tensor[i],
                            proposals, landmark_scores, landmarks);
    }
    qsort_descent_inplace(proposals, landmarks, landmark_scores);
    std::vector<size_t> picked;
    yolo_nms(proposals, picked, _nms_threshold);
    std::vector<Object> objects(picked.size());

    // gettimeofday(&tm_before,NULL);
    cvRectF stand_box(0, 0, src_w, src_h);

    float scale_x = float(squal_roi.width) / m_input_w;
    float scale_y = float(squal_roi.height) / m_input_h;

    for(size_t i = 0; i < picked.size(); ++i)
    {
        
        int pick_index = picked[i];
        objects[i] = proposals[pick_index];
        cvRectF tmp_b;
        tmp_b.x = objects[i].bbox.x * scale_x + squal_roi.x;
        tmp_b.y = objects[i].bbox.y * scale_y + squal_roi.y;
        tmp_b.width = objects[i].bbox.width * scale_x;
        tmp_b.height = objects[i].bbox.height * scale_y;

        ObjectLandmarkDetectionv5 object_detection;
        
        object_detection.box = GetRectIntersect(tmp_b, stand_box);
        object_detection.cls_id = objects[i].class_label;
        object_detection.confidence = objects[i].confidence;

        //ROI区域过滤
        float box_center_x = object_detection.box.x + object_detection.box.width/2.0;
        float box_center_y = object_detection.box.y + object_detection.box.height/2.0;
        if( (box_center_x < roi.x ) || ( box_center_x > roi.x + roi.width)
           || (box_center_y < roi.y ) || ( box_center_y > roi.y + roi.height) )
        {
            //不在ROI内
            continue;
        }

        for(int k=0; k<PLATE_KPS;k++)
        {
            object_detection.key_points[k].x = std::min(std::max(landmarks[pick_index][k].x * scale_x + squal_roi.x, 0.f), (float)src_w);
            object_detection.key_points[k].y = std::min(std::max(landmarks[pick_index][k].y * scale_y + squal_roi.y, 0.f), (float)src_h);
        }
        results.push_back(object_detection);
    }

	return 0;
}



int CYoloV5::ProcessLandmark2(xmedia_video_frame_info& src_frame, const cv_rect_t& roi, std::vector<ObjectLandmarkDetectionv5>& results)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    // struct timeval tm_before,tm_after;
    src_w = src_frame.frame.width;
    src_h = src_frame.frame.height;
    PointF center(roi.x + roi.width / 2, roi.y + roi.height / 2);
    float scale_r = std::min(m_input_w / float(roi.width), m_input_h / float(roi.height));
    float inside_w = m_input_w / scale_r;
    float inside_h = m_input_h / scale_r;
    cv_rect_t squal_roi(int(center.x - inside_w * 0.5), int(center.y - inside_h * 0.5),
                        int(center.x + inside_w * 0.5), int(center.y + inside_h * 0.5));
    cv_rect_t imag_roi(0, 0, src_w, src_h);
    squal_roi = GetRectIntersect(imag_roi, squal_roi);
    squal_roi.x = ALIGN_DOWN(squal_roi.x, 2);
    squal_roi.y = ALIGN_DOWN(squal_roi.y, 2);
    squal_roi.width = ALIGN_DOWN(squal_roi.width, 2);
    squal_roi.height = ALIGN_DOWN(squal_roi.height, 2);

    // gettimeofday(&tm_before,NULL);
	api_cv_roi_resize(&src_frame, squal_roi, &m_resized_image);
    // gettimeofday(&tm_after,NULL);
	// printf("=====api_cv_roi_resize time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);

    // gettimeofday(&tm_before,NULL);
    IPUSDKSAMPLE::Predict();
	// gettimeofday(&tm_after,NULL);
	// printf("=====plateDetectModel time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000000+(tm_after.tv_usec-tm_before.tv_usec));
	
    // gettimeofday(&tm_before,NULL);
    for (xmedia_u32 i = 0; i < output.num; i++)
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

    std::vector<Object> proposals;
    std::vector<float> landmark_scores;
    std::vector<std::vector<PointF>> landmarks;

    for (size_t i = 0; i < _output_tensor.size(); i++)
    {
        parseYolov5Feature(m_input_w,
                            m_input_h,
                            1,
                            int(i),
                            _conf_threshold,
                            _anchors[i],
                            _output_tensor[i],
                            proposals, landmark_scores, landmarks);
    }
    // gettimeofday(&tm_after,NULL);
	// printf("=====LK>>>>>parseFeature spend time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);

    // gettimeofday(&tm_before,NULL);
    qsort_descent_inplace(proposals, landmarks, landmark_scores);
    std::vector<size_t> picked;
    yolo_nms(proposals, picked, _nms_threshold);
    std::vector<Object> objects(picked.size());

    // gettimeofday(&tm_before,NULL);
    cvRectF stand_box(0, 0, src_w, src_h);

    float scale_x = float(squal_roi.width) / m_input_w;
    float scale_y = float(squal_roi.height) / m_input_h;

    for(size_t i = 0; i < picked.size(); ++i)
    {
        
        int pick_index = picked[i];
        objects[i] = proposals[pick_index];
        {
            cvRectF tmp_b;
            tmp_b.x = objects[i].bbox.x * scale_x + squal_roi.x;
            tmp_b.y = objects[i].bbox.y * scale_y + squal_roi.y;
            tmp_b.width = objects[i].bbox.width * scale_x;
            tmp_b.height = objects[i].bbox.height * scale_y;

            ObjectLandmarkDetectionv5 object_detection;
            
            object_detection.box = GetRectIntersect(tmp_b, stand_box);
            object_detection.cls_id = objects[i].class_label;
            object_detection.confidence = objects[i].confidence;

            //ROI区域过滤
            float box_center_x = object_detection.box.x + object_detection.box.width/2.0;
            float box_center_y = object_detection.box.y + object_detection.box.height/2.0;
            if( (box_center_x < roi.x ) || ( box_center_x > roi.x + roi.width)
               || (box_center_y < roi.y ) || ( box_center_y > roi.y + roi.height) )
            {
                //不在ROI内
                continue;
            }

            for(int k=0; k<PLATE_KPS;k++)
            {
                object_detection.key_points[k].x = std::min(std::max(landmarks[pick_index][k].x * scale_x + squal_roi.x, 0.f), (float)src_w);
                object_detection.key_points[k].y = std::min(std::max(landmarks[pick_index][k].y * scale_y + squal_roi.y, 0.f), (float)src_h);
            }
            results.push_back(object_detection);
        }
    }

	return 0;
}




int CYoloV5::ProcessLandmark3(xmedia_video_frame_info& src_frame, std::vector<ObjectLandmarkDetectionv5>& results)
{
    std::lock_guard<std::mutex> lg(m_mutex);
    //struct timeval tm_before,tm_after;
    src_w = src_frame.frame.width;
    src_h = src_frame.frame.height;
    
    cv_rect_t squal_roi(0, 0, src_w, src_h);
    // squal_roi.x = ALIGN_DOWN(squal_roi.x, 2);
    // squal_roi.y = ALIGN_DOWN(squal_roi.y, 2);
    // squal_roi.width = ALIGN_DOWN(squal_roi.width, 2);
    // squal_roi.height = ALIGN_DOWN(squal_roi.height, 2);

    //printf("x,y,w,h = %d,%d,%d,%d\n",squal_roi.x,squal_roi.y,squal_roi.width, squal_roi.height );

#if 1
    // gettimeofday(&tm_before,NULL);
	// api_cv_roi_resize(&src_frame, squal_roi, &m_resized_image);
    api_cv_resize(&src_frame, &m_resized_image);
    // gettimeofday(&tm_after,NULL);
	// printf("=====api_cv_roi_resize time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);
#endif
    // gettimeofday(&tm_before,NULL);
    IPUSDKSAMPLE::Predict();
	// gettimeofday(&tm_after,NULL);
	// printf("=====LMK Forward time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);
	
    // gettimeofday(&tm_before,NULL);
    //xmedia_char name[64];
    for (xmedia_u32 i = 0; i < output.num; i++)
    {
        unsigned char *i8_8b_out = (unsigned char *)output.tensor[i].addr; // type 1 ,unint8
        float *out_data = _output_tensor[i].data;
        float q_scale = output.tensor[i].quant.scale;
        int q_zp = output.tensor[i].quant.zp;
        for (int ix = 0; ix < output_size[i]; ix++)
        {
            out_data[ix] = q_scale * ((int)(i8_8b_out[ix]) - q_zp);
        }

#ifdef SVP_DEBUG_SAVE_FILE
        printf("out_put coming -------------\n");
        char name[32] = {0};
        sprintf(name, "output_data%d.bin", i);
        FILE *fp = fopen(name,"wb");
        if (!fp) {
            printf("cannot open %s\n", name);
        }
        fwrite((void*)output.tensor[i].addr, output_size[i], 1, fp);
        fclose(fp);
#endif
    }

    std::vector<Object> proposals;
    std::vector<float> landmark_scores;
    std::vector<std::vector<PointF>> landmarks;

    for (size_t i = 0; i < _output_tensor.size(); i++)
    {
        parseYolov5Feature(m_input_w,
                            m_input_h,
                            1,
                            int(i),
                            _conf_threshold,
                            _anchors[i],
                            _output_tensor[i],
                            proposals, landmark_scores, landmarks);
    }
    // gettimeofday(&tm_after,NULL);
	// printf("=====LK>>>>>parseFeature spend time %ld ms\n",(tm_after.tv_sec-tm_before.tv_sec)*1000+(tm_after.tv_usec-tm_before.tv_usec)/1000);

    // gettimeofday(&tm_before,NULL);
    qsort_descent_inplace(proposals, landmarks, landmark_scores);
    std::vector<size_t> picked;
    yolo_nms(proposals, picked, _nms_threshold);
    std::vector<Object> objects(picked.size());

    // gettimeofday(&tm_before,NULL);
    cvRectF stand_box(0, 0, src_w, src_h);

    float scale_x = float(squal_roi.width) / m_input_w;
    float scale_y = float(squal_roi.height) / m_input_h;

    for(size_t i = 0; i < picked.size(); ++i)
    {
        
        int pick_index = picked[i];
        objects[i] = proposals[pick_index];
        //特殊判断
        // printf("objects[i].class_label:%d\n",objects[i].class_label);
        // if(objects[i].class_label == 0)
        {
            cvRectF tmp_b;
            tmp_b.x = objects[i].bbox.x * scale_x + squal_roi.x;
            tmp_b.y = objects[i].bbox.y * scale_y + squal_roi.y;
            tmp_b.width = objects[i].bbox.width * scale_x;
            tmp_b.height = objects[i].bbox.height * scale_y;

            ObjectLandmarkDetectionv5 object_detection;
            
            object_detection.box = GetRectIntersect(tmp_b, stand_box);
            // printf("label:%d\n", objects[i].class_label);
            object_detection.cls_id = objects[i].class_label;
            object_detection.confidence = objects[i].confidence;

            //ROI区域过滤
            float box_center_x = object_detection.box.x + object_detection.box.width/2.0;
            float box_center_y = object_detection.box.y + object_detection.box.height/2.0;
            if( (box_center_x <= squal_roi.x ) || ( box_center_x >= squal_roi.x + squal_roi.width)
               || (box_center_y <= squal_roi.y ) || ( box_center_y >= squal_roi.y + squal_roi.height) )
            {
                //不在ROI内
                continue;
            }

            for(int k=0; k<PLATE_KPS;k++)
            {
                object_detection.key_points[k].x = std::min(std::max(landmarks[pick_index][k].x * scale_x + squal_roi.x, 0.f), (float)src_w);
                object_detection.key_points[k].y = std::min(std::max(landmarks[pick_index][k].y * scale_y + squal_roi.y, 0.f), (float)src_h);
            }
            results.push_back(object_detection);
        }
    }

	return 0;
}
