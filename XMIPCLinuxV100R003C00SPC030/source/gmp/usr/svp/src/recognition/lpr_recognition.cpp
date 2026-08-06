#include <string>
#include <cstdio>
#include "alg_plate_sdk.h"
#include "lpr_recognition.h"
#include "xmedia_debug.h"

xmedia_s32 lpr_module_init(void** alg_handle, const xmedia_svp_lpr_model *model)
{
    if (model == nullptr || alg_handle == nullptr) {
        printf("[lpr_module_init] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgPlateSDK* algPlateSDK = new(std::nothrow) AlgPlateSDK();
    if (algPlateSDK == nullptr) {
        printf("[lpr_module_init] new AlgPlateSDK failed.\n");
        return XMEDIA_FAILURE;
    }

    xmedia_s32 ret = algPlateSDK->Init(model);
    if (ret != XMEDIA_SUCCESS) {
        delete algPlateSDK;
        algPlateSDK = nullptr;
        return XMEDIA_FAILURE;
    }

    *alg_handle = (void**)algPlateSDK;
    return XMEDIA_SUCCESS;
}

xmedia_s32 lpr_module_uninit(void* alg_handle)
{
    if (alg_handle == nullptr) {
        printf("[lpr_module_uninit] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }

    AlgPlateSDK* algPlateSDK = (AlgPlateSDK*)alg_handle;
    algPlateSDK->Release();
    delete algPlateSDK;
    algPlateSDK = nullptr;
    return XMEDIA_SUCCESS;
}

xmedia_s32 lpr_module_set_attr(void* alg_handle, const xmedia_svp_lpr_attr *lpr_config)
{
    if (alg_handle == nullptr || lpr_config == nullptr) {
        printf("[lpr_modulle_set_attr] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgPlateSDK* algPlateSDK = (AlgPlateSDK*)alg_handle;
    algPlateSDK->UpdateConfig(*lpr_config);
    return XMEDIA_SUCCESS;
}

xmedia_s32 lpr_module_get_attr(void* alg_handle, xmedia_svp_lpr_attr *lpr_config)
{
    if (alg_handle == nullptr || lpr_config == nullptr) {
        printf("[lpr_modulle_get_attr] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    AlgPlateSDK* algPlateSDK = (AlgPlateSDK*)alg_handle;
    algPlateSDK->GetConfig(*lpr_config);
    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_lpr_process(void* alg_handle, void *frame_img, xmedia_svp_lpr_result_info *result)
{
    if (alg_handle == nullptr || frame_img == nullptr || result == nullptr) {
        printf("[svp_lpr_inference] Parameter is nullptr.\n");
        return XMEDIA_FAILURE;
    }
    xmedia_video_frame_info *frameImage = (xmedia_video_frame_info*)frame_img;
    AlgPlateSDK* algPlateSDK = (AlgPlateSDK*)alg_handle;
    if (algPlateSDK->m_algLprConfig.scene == XMEDIA_SVP_LPR_SCENE_GATE) {
        algPlateSDK->Inference(*frameImage, result);
    } else {
        algPlateSDK->Inference_Road(*frameImage, result);
    }
    return XMEDIA_SUCCESS;
}
