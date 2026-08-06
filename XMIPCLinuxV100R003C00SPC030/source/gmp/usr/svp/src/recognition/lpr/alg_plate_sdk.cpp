#include "alg_plate_sdk.h"
#include <cstring>
#include <algorithm>
#include "svp_core.h"
#include "svp_comm.h"


#define SVP_PEOPLE_INDEX 0
#define SVP_FACE_INDEX 1
#define MAX_FRAME_NUM 10

using namespace bzgpu;

AlgPlateSDK::AlgPlateSDK(/* args */)
{
}

AlgPlateSDK::~AlgPlateSDK()
{
    Release();
}

int AlgPlateSDK::Init(const xmedia_svp_lpr_model *model)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    std::string model_pc_detect;
    std::string model_plate;
    std::string model_license;
    std::string model_lis_color;
    if (model->model_num == 4) {
        model_pc_detect = model->model_info[0].file.pathname;
        model_plate = model->model_info[1].file.pathname;
        model_license = model->model_info[2].file.pathname;
        model_lis_color = model->model_info[3].file.pathname;
    } else {
        model_plate = model->model_info[0].file.pathname;
        model_license = model->model_info[1].file.pathname;
        model_lis_color = model->model_info[2].file.pathname;
    }
    
    // 车牌检测模型
    m_plateDetectModel = std::make_shared<CYoloV5>();
    int plate_ClassNum = 1;
    std::vector<std::vector<cvSizef>> plate_anchors = {
        {{4,5}, {8,10}, {13,16}},
        {{23,29}, {43,55}, {73,105}},
        {{146,217}, {231,300}, {335,433}}};
    xmedia_char *plate_buf_name = (xmedia_char*)"plate_Yolov5";
    int ret = m_plateDetectModel->Init(model_plate, model->model_type, model->format,
        plate_ClassNum, plate_anchors, V5S_LANDMARK, plate_buf_name);
    if (ret != XMEDIA_SUCCESS) {
        std::cout << "[AlgorithmApp Init] Create plate detection model failed." << std::endl;
        return -1;
    }
    
    if (model->model_num == 4) {
        // 人车检测模型
        m_vehicleDetectModel = std::make_shared<CYoloV5>();
        int pc_ClassNum = 2;
        /*
        std::vector<std::vector<cvSizef>> pc_anchors = {
            {{10,13}, {16,30}, {33,23}},
            {{30,61}, {62,45}, {59,119}},
            {{116,90}, {156,198}, {373,326}}};*/
        std::vector<std::vector<cvSizef>> pc_anchors = {
             {{2.623046875, 2.466796875}, {4.77734375, 4.1484375}, {8.71875, 6.953125}},
             {{15.296875, 11.328125}, {26.03125, 19.984375}, {53.125, 33.90625}},
             {{101.0625, 63.125}, {217.0, 125.6875}, {236.75, 212.0}}};
        xmedia_char *vehicle_buf_name = (xmedia_char*)"vehicle_Yolov5";
        int ret = m_vehicleDetectModel->Init(model_pc_detect, model->model_type, model->format,
            pc_ClassNum, pc_anchors, V5S_RELU, vehicle_buf_name);
        if (0 != ret) {
            std::cout << "[AlgorithmApp Init] Create human vehicle detection model failed." << std::endl;
            return -1;
        }
    }


    // 车牌识别模型
    m_licenseRecoModel = std::make_shared<CLicenseReco>();
    ret = m_licenseRecoModel->Init(model_license, model->model_type, model->format);
    if (0 != ret) {
        std::cout << "[AlgorithmApp Init] Create license recognition model failed." << std::endl;
        return -1;
    }

    // 车牌颜色模型
    m_licenseColorModel = std::make_shared<CLicenseColor>();
    ret = m_licenseColorModel->Init(model_lis_color, model->model_type, model->format);
    if (0 != ret) {
        std::cout << "[AlgorithmApp Init] Create license color model failed." << std::endl;
        return -1;
    }

    return 0;
}

int AlgPlateSDK::UpdateConfig(const xmedia_svp_lpr_attr &algLprConfig)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    
    m_algLprConfig = algLprConfig;
    m_vehicleObjectMap.clear();
    m_triggerPolygon.clear();
    if (m_algLprConfig.scene == XMEDIA_SVP_LPR_SCENE_GATE) {
        // 创建跟踪模块
        if (m_mulTracker == nullptr) {
            m_mulTracker = std::make_shared<BzMulTracker>();
        } else {
            m_mulTracker.reset(new BzMulTracker());
        }
        std::vector<float> roi(m_algLprConfig.detect_roi, m_algLprConfig.detect_roi + 8);
        m_mulTracker->init(m_minTrackCount, m_algLprConfig.sensor_img_h, m_algLprConfig.sensor_img_w, m_trackRoiId, roi);
        // 设置触发区域
        for (int i = 0; i < 8;) {
            m_triggerPolygon.emplace_back(m_algLprConfig.trigger_roi[i], m_algLprConfig.trigger_roi[i + 1]);
            i += 2;
        }
    } else {
        for (int i = 0; i < 8;) {
            m_detectPolygon.emplace_back(m_algLprConfig.detect_roi[i], m_algLprConfig.detect_roi[i + 1]);
            i += 2;
        }
    }
    m_reportedPlate.clear();
    m_init = true;
    return 0;
}
int AlgPlateSDK::GetConfig(xmedia_svp_lpr_attr &algLprConfig)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    if (!m_init) {
        return -1;
    }
    algLprConfig = m_algLprConfig;
    return 0;
}

void AlgPlateSDK::Release()
{
    m_init = false;
    m_vehicleDetectModel.reset();
    m_plateDetectModel.reset();
    m_licenseRecoModel.reset();
    m_licenseColorModel.reset();
    m_mulTracker.reset();
}

bool AlgPlateSDK::RecordReportData(VehiclePlateInfo &vehicleInfo, ReportVehiclePlate &reportVehicle)
{    
    size_t charNum = 0;
    std::string plate_char;
    float charScore = 0;
    for (auto it = vehicleInfo.plateCharMap.begin(); it != vehicleInfo.plateCharMap.end(); it++) {
        if (it->second.size() > charNum) {
            charNum = it->second.size();
            plate_char = it->first;

            it->second.sort();
            charScore = it->second.front();
        }
    }
    if (m_reportedPlate.count(plate_char) != 0) {
        return false;
    }
    memset(reportVehicle.data.plate_num, 0, sizeof(reportVehicle.data.plate_num));
    std::strcpy(reportVehicle.data.plate_num, plate_char.c_str());
    reportVehicle.data.plate_score = charScore;
    reportVehicle.plateChar = plate_char;

    int colorNum = 0;
    for (auto it = vehicleInfo.plateColorMap.begin(); it != vehicleInfo.plateColorMap.end(); it++) {
        if (it->second > colorNum) {
            colorNum = it->second;
            reportVehicle.data.plate_color = (xmedia_svp_lpr_color)it->first;
        }
    }

    cv_rect_t oldPlateRect = vehicleInfo.plateHistory.front();
    cv_rect_t plateRect = vehicleInfo.plateHistory.back();
    reportVehicle.data.plate_rect.left = plateRect.x;
    reportVehicle.data.plate_rect.top = plateRect.y;
    reportVehicle.data.plate_rect.right = plateRect.x + plateRect.width;
    reportVehicle.data.plate_rect.bottom = plateRect.y + plateRect.height;

    if (plateRect.y - oldPlateRect.y >= 0) {
        reportVehicle.data.plate_direction = XMEDIA_SVP_LPR_DIRECTION_DOWN;
    } else {
        reportVehicle.data.plate_direction = XMEDIA_SVP_LPR_DIRECTION_UP;
    }

    // TODO：需要判断车牌类型
    reportVehicle.data.plate_type = XMEDIA_SVP_LPR_TYPE_NORMAL;
    return true;
}

xmedia_s32 AlgPlateSDK::Inference(xmedia_video_frame_info& frameImage, xmedia_svp_lpr_result_info *result)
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
        printf("vehicle process error  ret : %d\n", ret);
        return ret;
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
            m_vehicleObjectMap[id] = VehiclePlateInfo();
        }
        m_vehicleObjectMap[id].objInfo = trackObj.base_info;
        m_vehicleObjectMap[id].frameId = m_nowFrameId;
    }

    std::vector<ReportVehiclePlate> reportedData;
    for (auto it = m_vehicleObjectMap.begin(); it != m_vehicleObjectMap.end(); it++) {
        // 车辆当前帧有最新车牌标志置false
        it->second.bNowFrameFindPlate = false;
        // 过滤不是当前帧的目标数据
        if (it->second.frameId != m_nowFrameId) {
            continue;
        }
        
        // 未上报车牌的车辆对象都进行车牌检测
        if (!it->second.bReported) {
            PlateDetect(frameImage, it->second);
        } else {
            continue;
        }

        // 检查当前车辆的车牌中心点是否在trigger_roi中,且宽度满足，则记录上报
        if (it->second.bNowFrameFindPlate) {
            cv_rect_t rect = it->second.plateHistory.back();
            // 车牌宽度满足
            if (rect.width > m_algLprConfig.min_width) {
                int centerX = rect.x + rect.width / 2;
                int centerY = rect.y + rect.height / 2;
                PointF p(centerX, centerY);
                // 在触发区域内
                if (InPolygon(p, m_triggerPolygon)) {
                    ReportVehiclePlate reportPlateInfo;
                    if (RecordReportData(it->second, reportPlateInfo)) {
                        reportedData.push_back(std::move(reportPlateInfo));
                    }
                    it->second.bReported = true;
                }
            }
            
        }
    }

    time_t current_timestamp;
    time(&current_timestamp);
    // 统计上报信息，根据上报数量筛选上报
    std::sort(reportedData.begin(), reportedData.end(), [](const ReportVehiclePlate& a, const ReportVehiclePlate& b) {
        int widthA = (a.data.plate_rect.right - a.data.plate_rect.left) / 2;
        int widthB = (b.data.plate_rect.right - b.data.plate_rect.left) / 2;
        return widthA > widthB;
    });

    //*lprResultLen = (reportedData.size() >(size_t)m_algLprConfig.max_num) ? m_algLprConfig.max_num : reportedData.size();
    result->lpr_num = (reportedData.size() >(size_t)m_algLprConfig.max_num) ? m_algLprConfig.max_num : reportedData.size();

    for (int i = 0; i < result->lpr_num; i++) {
        //lprResult[i] = reportedData[i].data;
        result->lpr_result[i] = reportedData[i].data;
        m_reportedPlate[reportedData[i].plateChar] = current_timestamp;
    }

    for (auto it = m_reportedPlate.begin(); it != m_reportedPlate.end();) {
        if (current_timestamp - it->second > m_algLprConfig.plate_save_time_s) {
            it = m_reportedPlate.erase(it);
        } else {
            it++;
        }
    }

    for (auto it = m_vehicleObjectMap.begin(); it != m_vehicleObjectMap.end();) {
        if (m_nowFrameId - it->second.frameId > MAX_FRAME_NUM) {
            it = m_vehicleObjectMap.erase(it);
        } else {
            it++;
         }
     }
    return 0;
}

void AlgPlateSDK::PlateDetect(xmedia_video_frame_info& frameImage, VehiclePlateInfo &vehicleInfo)
{
    // 车牌框检测
    cv_rect_t vehicleRect;
    vehicleRect.x = vehicleInfo.objInfo.x1;
    vehicleRect.y = vehicleInfo.objInfo.y1;
    vehicleRect.width = vehicleInfo.objInfo.x2 - vehicleInfo.objInfo.x1;
    vehicleRect.height = vehicleInfo.objInfo.y2 - vehicleInfo.objInfo.y1;
    std::vector<ObjectLandmarkDetectionv5> plateResults;
    m_plateDetectModel->ProcessLandmark2(frameImage, vehicleRect, plateResults);
    xmedia_svp_input_image input_image ;
    input_image.frame = &frameImage;

    xmedia_u64 luma_total = 0;
    //xmedia_u64 size_total = 0;
    xmedia_video_rect *rect;
    xmedia_video_rect *rect_t;
    xmedia_u64 *luma_single;
    xmedia_u64 *luma_single_cfg;
    //xmedia_u32 rect_num = 0;
    xmedia_u64 lpr_size_total = 0;
    xmedia_u32 lpr_num = 0;
    xmedia_s32 ret = XMEDIA_SUCCESS;


    rect = (xmedia_video_rect *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_video_rect));
    rect_t = rect;
    luma_single = (xmedia_u64 *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_u64));
    if(rect == NULL || luma_single == NULL){
        printf("malloc failed!\n");
    }
    luma_single_cfg = luma_single;

    for (auto &plateObj : plateResults) {
        // 车牌号检测
        std::string license;
        float licenseScore; 
        std::vector<cv_plate_char_t> chars;
        cv_rect_t plateRect;
        plateRect.x = plateObj.box.x;
        plateRect.y = plateObj.box.y;
        plateRect.width = plateObj.box.width;
        plateRect.height = plateObj.box.height;
        // cout << "x : " << plateRect.x << " y:" << plateRect.y << " width: " << plateRect.width << " height:" << plateRect.height << endl;
        m_licenseRecoModel->Process(frameImage, plateRect, plateObj.key_points, license, licenseScore, chars);

        //检测检测结果筛选,车牌有7-8位数
        if (chars.size() < 7 || chars.size() > 8) {
            continue;
        }

        if (chars.size() == 8 && !IsNewEnergyRule(chars)) {
            continue;
        }
        if (chars.size() == 7 && !IsNormalRule(chars)) {
            continue;
        }
        

        // 记录车牌字符及相应次数
        if (vehicleInfo.plateCharMap.count(license) == 0) {
            vehicleInfo.plateCharMap[license] = std::list<float>();
        }
        vehicleInfo.plateCharMap[license].push_back(licenseScore);
        // printf("**** VehiclePlateInfo.plate_charMap[%s] add licenseScore %f \n", license.c_str(), licenseScore);
        vehicleInfo.plateHistory.push_back(plateRect);
        vehicleInfo.bNowFrameFindPlate = true;
        
        // 检测车牌颜色
        int plateColor; 
        float colorScore;
        if (m_licenseRecoModel->m_align_image.frame.width == 128) {
            m_licenseColorModel->Process_Extend(m_licenseRecoModel->m_align_image,m_licenseRecoModel->m_align_image_viraddr, plateColor, colorScore);
        } else {
            m_licenseColorModel->Process(frameImage, plateRect, NULL, plateColor, colorScore);
        }
        // 记录车牌颜色及相应次数
        if (vehicleInfo.plateColorMap.count(plateColor) == 0) {
            vehicleInfo.plateColorMap[plateColor] = 0;
        }
        vehicleInfo.plateColorMap[plateColor] += 1;
        
        {   //Todo
            rect_t->x = plateRect.x & (~0x01);
            rect_t->y = plateRect.y & (~0x01);
            rect_t->width = (plateRect.width & 0x01) ? (plateRect.width + 1) : plateRect.width;
            rect_t->height = (plateRect.height & 0x01) ? (plateRect.height +1) : plateRect.height;
            lpr_size_total += rect_t->width * rect_t->height;
            lpr_num++;
            rect_t++;
        }

        // 不加会越界，但是可能会影响到车牌的数量
        if (lpr_num >= SVP_MAX_CAL_LUMA_RECT_NUM) {
            break;
        }
        //return;
    }
    
    {
        //memcpy(rect,rect_t,AI_MAX_CAL_LUMA_RECT_NUM * sizeof(RECT_S));
        //ret = ivp_cal_luma_by_vgs(frameImage, rect, lpr_num, luma_single);
        if  (lpr_num == 0) {
            free(luma_single);
            free(rect);
            return;
         }
        if(lpr_num > 0){


    {
#if 0
        static int temp = 0;
        char name[128];
        xmedia_void *input_data;

        input_data = (xmedia_void *)(uintptr_t)frameImage.stVFrame.u64VirAddr[0];

        if (input_data == NULL && frameImage.stVFrame.u32Stride[0] != 0) {
            input_data = (xmedia_void*)XMEDIA_API_SYS_Mmap(frameImage.stVFrame.u64PhyAddr[0],
                                                        (frameImage.stVFrame.u32Stride[0]) *
                                                        (frameImage.stVFrame.u32Height) * 3 / 2);
            if (input_data == XMEDIA_NULL) {
                printf("process input data mmap failed\n");
                return;
            }
        }

        sprintf(name, "big_frame_%d.yuv",temp);
        temp++;
        FILE *big_fp = fopen(name, "wb");
        fwrite(input_data, 1920 * 1080 * 3 / 2, 1, big_fp);
        fclose(big_fp);
#endif
    }

            ret = svp_cal_luma_by_vgs(NULL, &input_image, rect, lpr_num, luma_single);
            if (ret != XMEDIA_SUCCESS) {
                //SVP_TRACE(MODULE_DBG_NOTICE, "vgs cal luma fail, Error(%#x)\n", ret);
            }

            for  (xmedia_u32 m = 0; m < lpr_num; m++) {
                luma_total += *luma_single_cfg;
                luma_single_cfg++;
            }

            free(luma_single);
            free(rect);
            xmedia_isp_smart_info smart_info;

            for (int m = 0; m < XMEDIA_ISP_SMART_CLASS_MAX; m++) {
                smart_info.roi[m].enable = XMEDIA_FALSE;
                smart_info.roi[m].available = XMEDIA_FALSE;
                smart_info.roi[m].luma = 0;
            }
            if (lpr_size_total != 0) {
                smart_info.roi[0].available = XMEDIA_TRUE;
        
                smart_info.roi[0].luma = (int)luma_total  /  lpr_size_total + 0.5;
                //printf("luma_value:%d\n",smart_info.stROI[0].u8Luma);
                //smart_info.stROI[0].u8Luma = 5;
            }
            smart_info.roi[SVP_FACE_INDEX].enable = XMEDIA_FALSE;
            smart_info.roi[SVP_PEOPLE_INDEX].enable = XMEDIA_TRUE;
            //MPI_ISP_SetSmartInfo(0, &smart_info);
            xmedia_isp_set_smart_info(0, &smart_info);
        }
    }

}


int AlgPlateSDK::Inference_Road(xmedia_video_frame_info& frameImage, xmedia_svp_lpr_result_info *result)
{
    std::unique_lock<std::mutex> lck(m_mutex);
    if (!m_init) {
        return -1;
    }
    m_nowFrameId++;
    /*
    // 目标检测
    std::vector<ObjectDetectionv5> objectOut;
    int ret = m_vehicleDetectModel->Process(frameImage, objectOut);
    if (ret != XMEDIA_SUCCESS) {
        printf("Inference Road error ret : %d\n",ret);
        return ret;
    }
    // 遍历检测车牌
    for (size_t i = 0; i < objectOut.size(); i++) {
        // 车辆中心点在检测区域内
        float centerX = objectOut[i].box.x + objectOut[i].box.width / 2;
        float centerY = objectOut[i].box.y + objectOut[i].box.height / 2;
        PointF centerPoint(centerX, centerY);
        if (InPolygon(centerPoint, m_detectPolygon)) {
            cv_rect_t vehicleRect;
            vehicleRect.x = objectOut[i].box.x;
            vehicleRect.y = objectOut[i].box.y;
            vehicleRect.width = objectOut[i].box.width;
            vehicleRect.height = objectOut[i].box.height;
            PlateDetect_Road(frameImage, vehicleRect);
        }
    }
    */
    cv_rect_t imageRect;
    imageRect.x = 10;
    imageRect.y = 10;
    imageRect.width = frameImage.frame.width - 20;
    imageRect.height = frameImage.frame.height - 20;
    PlateDetect_Road(frameImage, imageRect);

    std::vector<ReportVehiclePlate> reportedData;
    for (auto it = m_plateObjectMap.begin(); it != m_plateObjectMap.end(); it++) {
        if (it->second.bReported) {
            continue;
        }
        // 检测车牌大小是否满足要求
        bool bPlateWidthOk = false;
        for (int i = 0; i < (int)it->second.plateHistory.size(); i++) {
            if (it->second.plateHistory[i].width >= m_algLprConfig.min_width) {
                bPlateWidthOk = true;
                break;
            }
        }
        if (!bPlateWidthOk) {
            continue;
        }

        // 上报要求：车牌匹配到的次数超过阈值；车牌得分超过阈值
        if (it->second.licenseData.back().second >= m_algLprConfig.report_threshold ||
            (int)it->second.licenseData.size() >= m_algLprConfig.min_matching_times) {
            ReportVehiclePlate reportPlateInfo;
            if (RecordReportData_Road(it->second, reportPlateInfo)) {
                reportedData.push_back(std::move(reportPlateInfo));
            }
            it->second.bReported = true;
        }
    }
    
    // 统计上报信息，根据上报数量筛选上报
    std::sort(reportedData.begin(), reportedData.end(), [](const ReportVehiclePlate& a, const ReportVehiclePlate& b) {
        int widthA = (a.data.plate_rect.right - a.data.plate_rect.left) / 2;
        int widthB = (b.data.plate_rect.right - b.data.plate_rect.left) / 2;
        return widthA > widthB;
    });

    result->lpr_num = (reportedData.size() >(size_t)m_algLprConfig.max_num) ? m_algLprConfig.max_num : reportedData.size();

    time_t current_timestamp;
    time(&current_timestamp);
    for (int i = 0; i < result->lpr_num; i++) {
        result->lpr_result[i] = reportedData[i].data;
    }

    for (auto it = m_plateObjectMap.begin(); it != m_plateObjectMap.end();) {
        if ((current_timestamp - it->second.lastTimestamp) > m_algLprConfig.plate_save_time_s) {
            it = m_plateObjectMap.erase(it);
        } else {
            it++;
        }
    }

    return 0;
}

bool AlgPlateSDK::RecordReportData_Road(VehiclePlateInfo &vehicleInfo, ReportVehiclePlate &reportVehicle)
{   
    std::sort(vehicleInfo.licenseData.begin(), vehicleInfo.licenseData.end(),
            [](const std::pair<std::string, float>& a, const std::pair<std::string, float>& b) {
                return a.second < b.second;
    });
    memset(reportVehicle.data.plate_num, 0, sizeof(reportVehicle.data.plate_num));
    std::strcpy(reportVehicle.data.plate_num, vehicleInfo.licenseData.back().first.c_str());
    reportVehicle.data.plate_score = vehicleInfo.licenseData.front().second;
    reportVehicle.plateChar = vehicleInfo.licenseData.back().first;

    int colorNum = 0;
    for (auto it = vehicleInfo.plateColorMap.begin(); it != vehicleInfo.plateColorMap.end(); it++) {
        if (it->second > colorNum) {
            colorNum = it->second;
            reportVehicle.data.plate_color = (xmedia_svp_lpr_color)it->first;
        }
    }

    cv_rect_t oldPlateRect = vehicleInfo.plateHistory.front();
    cv_rect_t plateRect = vehicleInfo.plateHistory.back();
    reportVehicle.data.plate_rect.left = plateRect.x;
    reportVehicle.data.plate_rect.top = plateRect.y;
    reportVehicle.data.plate_rect.right = plateRect.x + plateRect.width;
    reportVehicle.data.plate_rect.bottom = plateRect.y + plateRect.height;

    if (plateRect.y - oldPlateRect.y >= 0) {
        reportVehicle.data.plate_direction = XMEDIA_SVP_LPR_DIRECTION_DOWN;
    } else {
        reportVehicle.data.plate_direction = XMEDIA_SVP_LPR_DIRECTION_UP;
    }

    // TODO：需要判断车牌类型
    reportVehicle.data.plate_type = XMEDIA_SVP_LPR_TYPE_NORMAL;
    return true;
}

void AlgPlateSDK::PlateDetect_Road(xmedia_video_frame_info& frameImage, cv_rect_t &vehicleRect)
{
    xmedia_video_rect *rect;
    xmedia_video_rect *rect_t;
    xmedia_u64 *luma_single;
    xmedia_u64 *luma_single_cfg;
    //xmedia_u32 rect_num = 0;
    xmedia_u64 lpr_size_total = 0;
    xmedia_u32 lpr_num = 0;
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_svp_input_image input_image ;
    input_image.frame = &frameImage;


    rect = (xmedia_video_rect *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_video_rect));
    rect_t = rect;
    luma_single = (xmedia_u64 *)malloc(SVP_MAX_CAL_LUMA_RECT_NUM * sizeof(xmedia_u64));
    if(rect == NULL || luma_single == NULL){
        printf("malloc failed!\n");
    }
    luma_single_cfg = luma_single;


    xmedia_u64 luma_total = 0;

    std::vector<ObjectLandmarkDetectionv5> plateResults;
    //m_plateDetectModel->ProcessLandmark(frameImage, vehicleRect, plateResults);
    m_plateDetectModel->ProcessLandmark3(frameImage,  plateResults);
    std::sort(plateResults.begin(), plateResults.end(),
            [](const ObjectLandmarkDetectionv5& a, const ObjectLandmarkDetectionv5& b) {
                return a.box.width > b.box.width;
    });

    //for (auto &plateObj : plateResults) {
    for (int i = 0; i < (int)plateResults.size(); i++) {
        // 车牌框必须完全在检测区域内
        cv_rect_t plateRect;
        plateRect.x = plateResults[i].box.x;
        plateRect.y = plateResults[i].box.y;
        plateRect.width = plateResults[i].box.width;
        plateRect.height = plateResults[i].box.height;
        // cout << "x : " << plateRect.x << " y:" << plateRect.y << " width: " << plateRect.width << " height:" << plateRect.height << endl;
        if (!CheckInTriggerPolygon(plateRect)) {
            continue;
        }
        if (i >= m_algLprConfig.max_num) {
            continue;
        }
        // 车牌号检测
        std::string license;
        float licenseScore; 
        std::vector<cv_plate_char_t> chars;
        // 检测车牌颜色
        int plateColor; 
        float colorScore;
        //m_licenseRecoModel->Process_Extend(frameImage, license, licenseScore, plateColor, colorScore, chars);
        m_licenseRecoModel->Process(frameImage, plateRect, plateResults[i].key_points, license, licenseScore, chars);
        //检测检测结果筛选,车牌有7-8位数, 车牌得分必须满足阈值
        if (chars.size() < 7 || chars.size() > 8 || licenseScore < m_algLprConfig.matching_min_threshold) {
            continue;
        }
        if (chars.size() == 8 && !IsNewEnergyRule(chars)) {
            continue;
        }
        if (chars.size() == 7 && !IsNormalRule(chars)) {
            continue;
        }

        auto iter = GetPlateObject(license, chars, licenseScore);
        // 检测车牌颜色
        //int plateColor; 
        //float colorScore;
        if (m_licenseRecoModel->m_align_image.frame.width == 128) {
            m_licenseColorModel->Process_Extend(m_licenseRecoModel->m_align_image,m_licenseRecoModel->m_align_image_viraddr, plateColor, colorScore);
        } else {
            m_licenseColorModel->Process(frameImage, plateRect, NULL, plateColor, colorScore);
        }

        // 更新数据
        if (iter->second.plateColorMap.count(plateColor) == 0) {
            iter->second.plateColorMap[plateColor] = 0;
        }
        iter->second.plateColorMap[plateColor] += 1;
        iter->second.plateHistory.push_back(plateRect);
        time(&(iter->second.lastTimestamp));
        {   //Todo
            rect_t->x = plateRect.x & (~0x01);
            rect_t->y = plateRect.y & (~0x01);
            rect_t->width = (plateRect.width & 0x01) ? (plateRect.width + 1) : plateRect.width;
            rect_t->height = (plateRect.height & 0x01) ? (plateRect.height +1) : plateRect.height;
            lpr_size_total += rect_t->width * rect_t->height;
            //printf("rect_t->s32X:%d, plateRect.x:%d\n",rect_t->s32X,plateRect.x);
            //printf("rect_t->s32Y:%d, plateRect.y:%d\n",rect_t->s32Y,plateRect.y);
            //printf("rect_t->u32Width:%d, plateRect.width:%d\n",rect_t->u32Width,plateRect.width);
            //printf("rect_t->u32Height:%d, plateRect.height:%d\n",rect_t->u32Height,plateRect.height);
            lpr_num++;
            rect_t++;
        }

        // 不加会越界，但是可能会影响到车牌的数量
        if (lpr_num >= SVP_MAX_CAL_LUMA_RECT_NUM) {
            break;
        }
    }
        
    if  (lpr_num == 0) {
        free(luma_single);
        free(rect);
        return;
     }
    
    if(lpr_num > 0) {
        ret = svp_cal_luma_by_vgs(NULL, &input_image, rect, lpr_num, luma_single);
        if (ret != XMEDIA_SUCCESS) {
            //SVP_TRACE(MODULE_DBG_NOTICE, "vgs cal luma fail, Error(%#x)\n", ret);
        }

        for  (xmedia_u32 m = 0; m < lpr_num; m++) {
            luma_total += *luma_single_cfg;
            luma_single_cfg++;
        }

        free(luma_single);
        free(rect);
        xmedia_isp_smart_info smart_info;

        for (int m = 0; m < XMEDIA_ISP_SMART_CLASS_MAX; m++) {
            smart_info.roi[m].enable = XMEDIA_FALSE;
            smart_info.roi[m].available = XMEDIA_FALSE;
            smart_info.roi[m].luma = 0;
        }
        if (lpr_size_total != 0) {
            smart_info.roi[0].available = XMEDIA_TRUE;
    
            smart_info.roi[0].luma = (int)luma_total  /  lpr_size_total + 0.5;
            //printf("luma_value:%d\n",smart_info.stROI[0].u8Luma);
            //smart_info.stROI[0].u8Luma = 5;
        }
        smart_info.roi[SVP_FACE_INDEX].enable = XMEDIA_FALSE;
        smart_info.roi[SVP_PEOPLE_INDEX].enable = XMEDIA_TRUE;
        //MPI_ISP_SetSmartInfo(0, &smart_info);
        xmedia_isp_set_smart_info(0, &smart_info);
    }
    return;
}

std::map<std::string, VehiclePlateInfo>::iterator AlgPlateSDK::GetPlateObject(std::string &license, 
                                                            std::vector<cv_plate_char_t> &chars,
                                                            float licenseScore)
{
    for (auto it = m_plateObjectMap.begin(); it != m_plateObjectMap.end(); it++) {
        // 比较字符索引是否相等
        if (!ComparePlateChars(it->second.chars, chars)) {
            continue;
        }

        std::string oldLicense = it->second.licenseData.back().first;
        it->second.licenseData.emplace_back(license, licenseScore);
        return it;
    }
    // 未找到新添元素
    VehiclePlateInfo plateInfo;
    plateInfo.chars = chars;
    plateInfo.licenseData.emplace_back(license, licenseScore);
    auto result = m_plateObjectMap.insert(std::pair<std::string, VehiclePlateInfo>(license, plateInfo));
    if (!result.second) {
        printf("m_plateObjectMap add element falied!\n");
    }
    return result.first;
}

bool AlgPlateSDK::ComparePlateChars(const vector<cv_plate_char_t> &charsA, const vector<cv_plate_char_t> &charsB)
{
    if (charsA.size() != charsB.size()) {
        return false;
    }
    // 去掉第一个汉字比较，从第二个字符开始比较字符索引是否相等，所有索引相等则为同一车牌
    for (int i = 1; i < (int)charsA.size(); i++) {
        if (charsA[i].index != charsB[i].index) {
            return false;
        }
    }

    return true;
}

bool AlgPlateSDK::IsNewEnergyRule(const vector<cv_plate_char_t> &charsA)
{
    if (charsA.size() != 8) {
        return false;
    }
    // 判断是否为武警车牌WJ
    if (charsA[0].index == 31 && charsA[1].index == 19) {
        return true;
    }
    // 第一个字符必须为汉字
    if (charsA[0].index < 35) {
        return false;
    }
    // 第二个字符必须为字母
    if (charsA[1].index < 11 || charsA[1].index > 34) {
        return false;
    }

    // 索引和g_PlateCharacter中一样
    if (charsA[2].index >= 11 && charsA[2].index <= 34) {
        // 小型新能源车牌  第一位是英文字母，第二位可以为英文字母，其他位是阿拉伯数字 川A D12345
        if (charsA[4].index > 10 || charsA[5].index > 10 || charsA[6].index > 10 || charsA[7].index > 10) {
            return false;
        }
    } else if (charsA[7].index >= 11 && charsA[7].index <= 34) {
        // 大型新能源车牌  第六位是英文字母，其他位是阿拉伯数字 川A 12345D
        if (charsA[2].index > 10 || charsA[3].index > 10 || charsA[4].index > 10 ||
            charsA[5].index > 10 || charsA[6].index > 10) {
            return false;
        }
    } else {
        return false;
    }

    return true;
}

bool AlgPlateSDK::IsNormalRule(const vector<cv_plate_char_t> &charsA)
{
    if (charsA.size() != 7) {
        return false;
    }
    // 第一个字符必须为汉字
    if (charsA[0].index < 35 ) {
        return false;
    }
    // 第二个字符必须为字母
    if (charsA[1].index < 11 || charsA[1].index > 34) {
        return false;
    }
    return true;
}

bool AlgPlateSDK::CheckInTriggerPolygon(const cv_rect_t &vehicleRect)
{
    PointF p1(vehicleRect.x, vehicleRect.y);
    PointF p2(vehicleRect.x + vehicleRect.width, vehicleRect.y);
    PointF p3(vehicleRect.x + vehicleRect.width, vehicleRect.y + vehicleRect.height);
    PointF p4(vehicleRect.x, vehicleRect.y + vehicleRect.height);
    if (InPolygon(p1, m_detectPolygon) && InPolygon(p2, m_detectPolygon) &&
        InPolygon(p3, m_detectPolygon) && InPolygon(p4, m_detectPolygon)) {
        return true;
    } 
    return false;
}
