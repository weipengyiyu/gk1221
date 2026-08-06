#ifndef BZ_GPU_AI_H_
#define BZ_GPU_AI_H_
#include <string>
#include <vector>
namespace bzgpu
{
    // 检测属性和分类属性枚举
    enum OBJ_CLASS
    {
        OBJ_NONE,
        OBJ_VEHICLE,
        OBJ_HAZARD_PLATE,
        OBJ_VEH_LICNSE = 20,
        OBJ_SUB_NOT_RECO = 25,
        OBJ_SUB_NORM_VEH,
        OBJ_SUB_HAZARD_VEH,
    };

    // 初始化参数，功能模式名称以及算法模型目录
    typedef struct InitParam
    {
        std::string mode_name;
        std::string model_path;
        float det_threshold = 0.3f;
        int gpu_id = 0;
        int min_track_count= 3; // 最小跟踪帧数
        int min_detect_width = 20; // 目标被检出最小像素宽度
        bool b_video_mode = true;
        std::vector<std::vector<float>> region_pointsets; // ROI区域参数, xyxy排列
    } InitParam;

    // 目标基础属性
    typedef struct BaseObjInfo
    {
        OBJ_CLASS det_class;
        OBJ_CLASS sub_class;
        float x1;
        float y1;
        float x2;
        float y2;
        float conf_score;
        float sub_cls_score;
        // track id，默认为-1
        int track_id = -1;
        int track_count;
        // 开始跟踪时间戳，默认为0
        time_t track_begin_time=0;
        // 结束跟踪时间戳， 默认为0
        time_t track_end_time=0;
        // 跟踪状态， 0 未知状态，1 进入跟踪 2 正在跟踪， 3 结束跟踪
        int track_status=0;
        // 目标归属roi区域的id。不在任何roi区域的目标该值为-1
        int roi_id=-1;
    } BaseObjInfo;

    // 完整目标属性
    typedef struct ObjInfo
    {
        BaseObjInfo base_info;
        std::vector<BaseObjInfo> attach_info;
    } ObjInfo;

    typedef struct FrameResult
    {
        std::vector<ObjInfo> obj_infos;
    } FrameResult;

} // namespace bzgpu
#endif