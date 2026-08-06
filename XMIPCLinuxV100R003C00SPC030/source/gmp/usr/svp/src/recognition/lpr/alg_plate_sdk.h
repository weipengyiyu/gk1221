#ifndef _ALG_PLATE_APP_H_
#define _ALG_PLATE_APP_H_
#include <string>
#include <memory>
#include <map>
#include <mutex>
#include <list>
#include "svp_comm.h"
#include "xmedia_vgs.h"
#include "ipu_common/ipu_sdk_common.h"
#include "general_detect/bz_yolov5.h"
#include "vehicle_reco/license_reco.h"
#include "vehicle_reco/license_color.h"
#include "general_track/BzTracker.h"
#include "general_track/BzGpuAI.h"

struct VehiclePlateInfo {
    bzgpu::BaseObjInfo objInfo;
    std::map<int, int> plateColorMap;  // <颜色类型，检测次数>
    std::map<std::string, std::list<float>> plateCharMap;  // <车牌字符，分数列表>
    std::vector<cv_rect_t> plateHistory;  // 车牌历史轨迹
    bool bReported{false}; // 已触发上报
    bool bNowFrameFindPlate{false}; // 当前帧有车牌数据
    xmedia_u64 frameId{0}; 
    vector<cv_plate_char_t> chars; // 车牌字符索引
    time_t lastTimestamp; // 最后一次更新时间
    std::vector<std::pair<std::string, float>> licenseData; // <车牌号，得分>
};

struct ReportVehiclePlate {
    xmedia_svp_lpr_result data;
    std::string plateChar;
};

class AlgPlateSDK {
public:
    AlgPlateSDK();
    ~AlgPlateSDK();

    int Init(const xmedia_svp_lpr_model *model);
    int UpdateConfig(const xmedia_svp_lpr_attr &algLprConfig);
    int GetConfig(xmedia_svp_lpr_attr &algLprConfig);
    void Release();
    int Inference(xmedia_video_frame_info& frameImage, xmedia_svp_lpr_result_info *result);
    int Inference_Road(xmedia_video_frame_info& frameImage, xmedia_svp_lpr_result_info *result);
private:
    void PlateDetect(xmedia_video_frame_info& frameImage, VehiclePlateInfo &vehicleInfo);
    bool RecordReportData(VehiclePlateInfo &vehicleInfo, ReportVehiclePlate &reportVehicle);
    bool RecordReportData_Road(VehiclePlateInfo &vehicleInfo, ReportVehiclePlate &reportVehicle);
    void PlateDetect_Road(xmedia_video_frame_info& frameImage, cv_rect_t &vehicleRect);
    std::map<std::string, VehiclePlateInfo>::iterator GetPlateObject(std::string &license, std::vector<cv_plate_char_t> &chars, float licenseScore);
    bool ComparePlateChars(const vector<cv_plate_char_t> &charsA, const vector<cv_plate_char_t> &charsB);
    bool IsNewEnergyRule(const vector<cv_plate_char_t> &charsA);
    bool IsNormalRule(const vector<cv_plate_char_t> &charsA);
    bool CheckInTriggerPolygon(const cv_rect_t &vehicleRect);
private:
    const int m_minTrackCount{3}; // 目标最小跟踪次数，跟踪到才进入跟踪状态
    const int m_trackRoiId{1}; // 跟踪区域ID
    xmedia_u64 m_nowFrameId{0};
    std::mutex m_mutex;
    bool m_init{false};
    std::vector<PointF> m_triggerPolygon;
    std::vector<PointF> m_detectPolygon;

    std::shared_ptr<IPUSDKCOMMON> m_commHandle{nullptr};
    std::shared_ptr<CYoloV5> m_vehicleDetectModel{nullptr};
    std::shared_ptr<CYoloV5> m_plateDetectModel{nullptr};
    std::shared_ptr<CLicenseReco> m_licenseRecoModel{nullptr};
    std::shared_ptr<CLicenseColor> m_licenseColorModel{nullptr};
    std::shared_ptr<bzgpu::BzMulTracker> m_mulTracker{nullptr};
    std::map<int, VehiclePlateInfo> m_vehicleObjectMap; // <跟踪ID, 车辆数据>

    const int m_plateSaveTime{20}; // 上报车牌保存时间（秒）
    std::map<std::string, time_t> m_reportedPlate; // 已经上报了的车牌
    std::map<std::string, VehiclePlateInfo> m_plateObjectMap; // <车牌号, 车牌数据>
public:
    xmedia_svp_lpr_attr m_algLprConfig;
};

#endif
