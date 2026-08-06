#ifndef _ALG_PLATE_APP_H_
#define _ALG_PLATE_APP_H_
#include <string>
#include <memory>
#include <map>
#include <mutex>
#include <list>
#include <deque>
#include "vehicle_recognition.h"
#include "ipu_common/ipu_sdk_common.h"
#include "general_detect/bz_yolov5.h"
#include "general_track/BzTracker.h"
#include "general_track/BzGpuAI.h"
#include "vehicle_reco/vehicle_type.h"

struct VehicleInfo {
    bzgpu::BaseObjInfo objInfo;
    std::map<xmedia_s32, std::list<xmedia_float>> vehicleTypeMap;   // <车型类型，分数列表>
    std::map<xmedia_s32, std::list<xmedia_float>> vehicleColorMap;  // <车型颜色，分数列表>
    xmedia_s32 vehicleResultNum{0}; // 推理记录结果次数
    std::deque<cv_rect_t> vehicleHistory;  // 车牌历史轨迹
    bool bReported{false}; // 已触发上报
    uint64_t frameId{0}; 
};

struct ReportVehicle {
    xmedia_svp_vehicle_result data;
};

class AlgVehicleSDK {
public:
    AlgVehicleSDK();
    ~AlgVehicleSDK();

    xmedia_s32 Init(const xmedia_svp_vehicle_model *model);
    xmedia_s32 UpdateConfig(const xmedia_svp_vehicle_attr &algVehicleConfig);
    xmedia_s32 GetConfig(xmedia_svp_vehicle_attr &algVehicleConfig);
    xmedia_void Release();
    xmedia_s32 Inference(xmedia_video_frame_info& frameImage, xmedia_svp_vehicle_result_info *result);
private:
    bool CheckInTriggerPolygon(const cv_rect_t &vehicleRect);
    xmedia_void VehicleTypeDetect(xmedia_video_frame_info& frameImage, VehicleInfo &vehicleInfo, const cv_rect_t &vehicleRect);
    bool RecordReportData(VehicleInfo &vehicleInfo, ReportVehicle &reportVehicle);
private:
    const xmedia_s32 m_minTrackCount{3}; // 目标最小跟踪次数，跟踪到才进入跟踪状态
    const xmedia_s32 m_trackRoiId{1}; // 跟踪区域ID
    const xmedia_float m_minScore{0.25}; // 推理结果分数最小值
    const uint32_t m_maxResultNum{100}; // 最大结果数量
    uint64_t m_nowFrameId{0};
    std::mutex m_mutex;
    bool m_init{false};
    xmedia_svp_vehicle_attr m_algVehicleConfig;
    std::vector<std::vector<PointF>> m_triggerPolygons;

    std::shared_ptr<CYoloV5> m_vehicleDetectModel{nullptr};
    std::shared_ptr<VehicleType> m_vehicleTypeModel{nullptr};
    std::shared_ptr<bzgpu::BzMulTracker> m_mulTracker{nullptr};
    std::map<xmedia_s32, VehicleInfo> m_vehicleObjectMap; // <跟踪ID, 车辆数据>
    const std::string m_vehicleModeType[6] = {
        "sedan", "minivan", "bulk lorry/fence truck", "small-sized truck",
        "tack car/tanker", "minibus"};
    const std::string m_vehicleModeColor[6] = {
        "white", "red", "yellow", "black", "blue", "green"
    };
    const xmedia_s32 m_typeMappingTable[6] = {
        0, 0, 2, 2, 2, 4
    };
    const xmedia_s32 m_colorMappingTable[6] = {
        0, 1, 2, 3, 4, 5
    };
};


#endif
