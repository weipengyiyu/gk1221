#include "alg_vehicle_sdk.h"
#include <cstring>
#include <algorithm>

using namespace bzgpu;

AlgVehicleSDK::AlgVehicleSDK(/* args */)
{
}

AlgVehicleSDK::~AlgVehicleSDK()
{
    Release();
}

xmedia_s32 AlgVehicleSDK::Init(const xmedia_svp_vehicle_model *model)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    //m_algVehicleConfig = algVehicleConfig;

    std::string model_pc_detect = model->model_info[0].file.pathname;
    std::string model_vehicle_type = model->model_info[1].file.pathname;
    // 人车检测模型
    m_vehicleDetectModel = std::make_shared<CYoloV5>();
    xmedia_s32 pc_ClassNum = 2;
    std::vector<std::vector<cvSizef>> pc_anchors2 = {
        {{(float)2.623046875, (float)2.466796875}, {(float)4.77734375, (float)4.1484375}, {(float)8.71875, (float)6.953125}},
        {{(float)15.296875, (float)11.328125}, {(float)26.03125, (float)19.984375}, {(float)53.125, (float)33.90625}},
        {{(float)101.0625, (float)63.125}, {(float)217.0, (float)125.6875}, {(float)236.75, (float)212.0}}};

    xmedia_char *vehicle_buf_name = (xmedia_char*)"vehicle_Yolov5";
    xmedia_s32 ret = m_vehicleDetectModel->Init(model_pc_detect, model->model_type, model->format,
        pc_ClassNum, pc_anchors2, V5S_RELU, vehicle_buf_name);
    if (XMEDIA_SUCCESS != ret) {
        std::cout << "[AlgorithmApp Init] Create vehicle detection model failed." << std::endl;
        return XMEDIA_FAILURE;
    }

    // 车型和颜色识别模型
    m_vehicleTypeModel = std::make_shared<VehicleType>();
    ret = m_vehicleTypeModel->Init(model_vehicle_type, model->model_type, model->format);
    if (XMEDIA_SUCCESS != ret) {
        std::cout << "[AlgorithmApp Init] Create vehicle type model failed." << std::endl;
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 AlgVehicleSDK::UpdateConfig(const xmedia_svp_vehicle_attr &algVehicleConfig)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    
    m_algVehicleConfig = algVehicleConfig;
    m_vehicleObjectMap.clear();
    m_triggerPolygons.clear();
    
    // 创建跟踪模块
    if (m_mulTracker == nullptr) {
        m_mulTracker = std::make_shared<BzMulTracker>();
    } else {
        m_mulTracker.reset(new BzMulTracker());
    }
    std::vector<xmedia_float> roi(m_algVehicleConfig.detect_roi, m_algVehicleConfig.detect_roi + (m_algVehicleConfig.detect_point_num * 2));
    m_mulTracker->init(m_minTrackCount, m_algVehicleConfig.sensor_img_h, m_algVehicleConfig.sensor_img_w, m_trackRoiId, roi);

    // 设置触发区域
    for (xmedia_s32 i = 0; i < m_algVehicleConfig.trigger_roi_num; i++) {
        std::vector<PointF> triggerPolygon;
        for (xmedia_s32 y = 0; y < m_algVehicleConfig.trigger_rois[i].point_num; y++) {
            triggerPolygon.emplace_back(m_algVehicleConfig.trigger_rois[i].roi[y * 2],
                                        m_algVehicleConfig.trigger_rois[i].roi[y * 2 + 1]);
        }
        m_triggerPolygons.push_back(std::move(triggerPolygon));
    }

    m_init = true;

    return XMEDIA_SUCCESS;
}

xmedia_void AlgVehicleSDK::Release()
{
    m_init = false;
    m_vehicleDetectModel.reset();
    m_vehicleTypeModel.reset();
    m_mulTracker.reset();
}

int AlgVehicleSDK::Inference(xmedia_video_frame_info& frameImage, xmedia_svp_vehicle_result_info *result)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    if (!m_init) {
        return -1;
    }
    m_nowFrameId++;
    // 目标检测
    std::vector<ObjectDetectionv5> objectOut;
    int ret = m_vehicleDetectModel->Process(frameImage, objectOut);
    if (ret != XMEDIA_SUCCESS) {
        std::cout<<"vehicle detect process error"<<std::endl;
        return XMEDIA_FAILURE;
    }
    // 目标跟踪
    FrameResult inputTrackerObj;
    FrameResult outputTrackerObj;
    for (auto &obj : objectOut) {
        ObjInfo objInfo;
        objInfo.base_info.x1 = obj.box.x;
        objInfo.base_info.y1 = obj.box.y;
        objInfo.base_info.x2 = obj.box.x + obj.box.width;
        objInfo.base_info.y2 = obj.box.y + obj.box.height;
        inputTrackerObj.obj_infos.push_back(std::move(objInfo));
    }
    m_mulTracker->run(inputTrackerObj, outputTrackerObj);
    // 跟新当前目标列表
    for (auto &trackObj : outputTrackerObj.obj_infos) {
        int id = trackObj.base_info.track_id;
        // 丢失状态清理m_vehicleObjectMap对应数据
        if (trackObj.base_info.track_status == 3 && m_vehicleObjectMap.count(id) != 0) {
            m_vehicleObjectMap.erase(id);
            continue;
        }
        if (m_vehicleObjectMap.count(id) == 0) {
            m_vehicleObjectMap[id] = VehicleInfo();
        }
        m_vehicleObjectMap[id].objInfo = trackObj.base_info;
        m_vehicleObjectMap[id].frameId = m_nowFrameId;
    }
    std::vector<ReportVehicle> reportedData;
    for (auto it = m_vehicleObjectMap.begin(); it != m_vehicleObjectMap.end(); it++) {
        // 过滤不是当前帧的目标数据
        if (it->second.frameId != m_nowFrameId) {
            continue;
        }
        // 记录历史轨迹
        cv_rect_t vehicle_rect;
        vehicle_rect.x = it->second.objInfo.x1;
        vehicle_rect.y = it->second.objInfo.y1;
        vehicle_rect.width = it->second.objInfo.x2 - it->second.objInfo.x1;
        vehicle_rect.height = it->second.objInfo.y2 - it->second.objInfo.y1;
        it->second.vehicleHistory.push_back(vehicle_rect);
        if (it->second.vehicleHistory.size() > m_maxResultNum) {
            it->second.vehicleHistory.pop_front();
        }
        
        // 未上报的车辆对象判断进行车型检测
        if (!it->second.bReported) {
            // 车辆宽高度满足要求，进行车型检测
            if (vehicle_rect.width >= m_algVehicleConfig.min_width && vehicle_rect.height >= m_algVehicleConfig.min_height) {
                VehicleTypeDetect(frameImage, it->second, vehicle_rect);
            }

            // 车辆有车型检测结果，且在上报区域内则上报
            if (it->second.vehicleResultNum > 0 && CheckInTriggerPolygon(vehicle_rect)) {
                ReportVehicle reportPlateInfo;
                if (RecordReportData(it->second, reportPlateInfo)) {
                    reportedData.push_back(std::move(reportPlateInfo));
                }
                it->second.bReported = true;  
            }
        } else {
            continue;
        }
    }

    // 统计上报信息，根据上报数量筛选上报
    std::sort(reportedData.begin(), reportedData.end(), [](const ReportVehicle& a, const ReportVehicle& b) {
        xmedia_s32 widthA = a.data.vehicle_rect.right - a.data.vehicle_rect.left;
        xmedia_s32 widthB = b.data.vehicle_rect.right - b.data.vehicle_rect.left;
        return widthA > widthB;
    });

    result->vehicle_num = ((int)reportedData.size() > m_algVehicleConfig.max_num) ? m_algVehicleConfig.max_num : reportedData.size();
    for (xmedia_s32 i = 0; i < result->vehicle_num; i++) {
        result->vehicle_result[i] = reportedData[i].data;
    }
 
    return XMEDIA_SUCCESS;
}

xmedia_void AlgVehicleSDK::VehicleTypeDetect(xmedia_video_frame_info& frameImage, VehicleInfo &vehicleInfo, const cv_rect_t &vehicle_rect)
{
    if ((uint32_t)vehicleInfo.vehicleResultNum > m_maxResultNum) {
        return;
    }
    VehicleTypeResult result;
    m_vehicleTypeModel->Process(frameImage, vehicle_rect, result);
    // 记录车型及相应次数，将模型结果转换成映射结果
    xmedia_s32 mappingType = m_typeMappingTable[result.typeValue];
    if (vehicleInfo.vehicleTypeMap.count(mappingType) == 0) {
        vehicleInfo.vehicleTypeMap[mappingType] = std::list<xmedia_float>();
    }
    vehicleInfo.vehicleTypeMap[mappingType].push_back(result.typeScore);
    // 记录车辆颜色及相应次数，将模型结果转换成映射结果
    xmedia_s32 mappingColor = m_colorMappingTable[result.colorValue];
    if (vehicleInfo.vehicleColorMap.count(mappingColor) == 0) {
        vehicleInfo.vehicleColorMap[mappingColor] = std::list<float>();
    }

    vehicleInfo.vehicleColorMap[mappingColor].push_back(result.colorScore);
    vehicleInfo.vehicleResultNum++;
}

bool AlgVehicleSDK::RecordReportData(VehicleInfo &vehicleInfo, ReportVehicle &reportVehicle)
{    
    xmedia_s32 vehicle_type = xmedia_svp_vehicle_type::XMEDIA_SVP_VEHICLE_TYPE_UNKNOWN;
    xmedia_float typeScore = 0.0;
    uint32_t typeNum = 0;
    for (auto it = vehicleInfo.vehicleTypeMap.begin(); it != vehicleInfo.vehicleTypeMap.end(); it++) {
        if (it->second.size() > typeNum) {
            typeNum = it->second.size();
            vehicle_type = it->first;
            it->second.sort();
            typeScore = it->second.front();
        }
    }

    reportVehicle.data.type_score = typeScore;
    // 车型分数太小类型置为未知
    if (typeScore < m_minScore) {
        reportVehicle.data.vehicle_type = xmedia_svp_vehicle_type::XMEDIA_SVP_VEHICLE_TYPE_UNKNOWN;
    } else {
        reportVehicle.data.vehicle_type = (xmedia_svp_vehicle_type)vehicle_type;
    }

    xmedia_s32 vehicleColor = xmedia_svp_vehicle_color::XMEDIA_SVP_VEHICLE_COLOR_UNKNOWN;
    xmedia_float colorScore = 0;
    xmedia_s32 colorNum = 0;
    for (auto it = vehicleInfo.vehicleColorMap.begin(); it != vehicleInfo.vehicleColorMap.end(); it++) {
        if ((xmedia_s32)it->second.size() > colorNum) {
            colorNum = it->second.size();
            vehicleColor = it->first;
            it->second.sort();
            colorScore = it->second.front();
        }
    }

    reportVehicle.data.color_score = colorScore;
    // 颜色分数太小类型置为未知
    if (colorScore < m_minScore) {
        reportVehicle.data.vehicle_color = xmedia_svp_vehicle_color::XMEDIA_SVP_VEHICLE_COLOR_UNKNOWN;
    } else {
        reportVehicle.data.vehicle_color = (xmedia_svp_vehicle_color)vehicleColor;
    }

    cv_rect_t oldRect = vehicleInfo.vehicleHistory.front();
    cv_rect_t nowRect = vehicleInfo.vehicleHistory.back();
    reportVehicle.data.vehicle_rect.left = nowRect.x;
    reportVehicle.data.vehicle_rect.top = nowRect.y;
    reportVehicle.data.vehicle_rect.right = nowRect.x + nowRect.width;
    reportVehicle.data.vehicle_rect.bottom = nowRect.y + nowRect.height;

    if (nowRect.y - oldRect.y >= 0) {
        reportVehicle.data.vehicle_direction = XMEDIA_SVP_VEHICLE_DIRECTION_DOWN;
    } else {
        reportVehicle.data.vehicle_direction = XMEDIA_SVP_VEHICLE_DIRECTION_UP;
    }

    return true;
}

bool AlgVehicleSDK::CheckInTriggerPolygon(const cv_rect_t &vehicle_rect)
{
    xmedia_float centerX = vehicle_rect.x + vehicle_rect.width / 2;
    xmedia_float centerY = vehicle_rect.y + vehicle_rect.height / 2;
    PointF p(centerX, centerY);

    for (auto &polygon : m_triggerPolygons) {
        if (InPolygon(p, polygon)) {
            return true;
        }
    }

    return false;
}
xmedia_s32 AlgVehicleSDK::GetConfig(xmedia_svp_vehicle_attr &algVehicleConfig)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    if (!m_init) {
        return XMEDIA_FAILURE;
    }
    algVehicleConfig = m_algVehicleConfig;
    return XMEDIA_SUCCESS;
}
