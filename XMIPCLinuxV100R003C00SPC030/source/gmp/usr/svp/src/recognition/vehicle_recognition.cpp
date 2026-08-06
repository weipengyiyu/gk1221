#include "vehicle_recognition.h"
#include <string>
#include <cstdio>
#include "alg_vehicle_sdk.h"

xmedia_s32 vehicle_module_init(xmedia_void** alg_handle, const xmedia_svp_vehicle_model *model)
{
    if (model == nullptr || alg_handle == nullptr) {
        printf("[vehicle_module_init] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgVehicleSDK* algVehicleSDK = new(std::nothrow) AlgVehicleSDK();
    if (algVehicleSDK == nullptr) {
        printf("[vehicle_module_init] new AlgVehicleSDK failed.\n");
        return XMEDIA_FAILURE;
    }

    xmedia_s32 ret = algVehicleSDK->Init(model);
    if (ret != XMEDIA_SUCCESS) {
        delete algVehicleSDK;
        algVehicleSDK = nullptr;
        return XMEDIA_FAILURE;
    }

    *alg_handle = (xmedia_void**)algVehicleSDK;
    return XMEDIA_SUCCESS;
}

xmedia_s32 vehicle_module_uninit(xmedia_void* alg_handle)
{
    if (alg_handle == nullptr) {
        printf("[vehicle_module_uninit] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }

    AlgVehicleSDK* algVehicleSDK = (AlgVehicleSDK*)alg_handle;
    algVehicleSDK->Release();
    delete algVehicleSDK;
    algVehicleSDK = nullptr;
    return XMEDIA_SUCCESS;
}

xmedia_s32 vehicle_module_set_attr(xmedia_void* alg_handle, const xmedia_svp_vehicle_attr *vehicle_config)
{
    if (alg_handle == nullptr || vehicle_config == nullptr) {
        printf("[vehicle_modulle_set_attr] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgVehicleSDK* algVehicleSDK = (AlgVehicleSDK*)alg_handle;
    algVehicleSDK->UpdateConfig(*vehicle_config);
    return XMEDIA_SUCCESS;
}

xmedia_s32 vehicle_module_get_attr(xmedia_void* alg_handle, xmedia_svp_vehicle_attr *vehicle_config)
{
    if (alg_handle == nullptr || vehicle_config == nullptr) {
        printf("[vehicle_modulle_set_attr] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgVehicleSDK* algVehicleSDK = (AlgVehicleSDK*)alg_handle;
    algVehicleSDK->GetConfig(*vehicle_config);
    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_vehicle_process(xmedia_void* alg_handle, xmedia_void *frame_img, xmedia_svp_vehicle_result_info *result)
{
    if (alg_handle == nullptr || frame_img == nullptr || result == nullptr) {
        printf("[svp_vehicle_inference] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    xmedia_video_frame_info *frameImage = (xmedia_video_frame_info*)frame_img;
    AlgVehicleSDK* algVehicleSDK = (AlgVehicleSDK*)alg_handle;
    algVehicleSDK->Inference(*frameImage, result);
    return XMEDIA_SUCCESS;
}
