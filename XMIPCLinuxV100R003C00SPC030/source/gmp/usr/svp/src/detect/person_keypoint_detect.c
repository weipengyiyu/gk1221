#include "person_keypoint_detect.h"

static xmedia_s32 pd_init(xmedia_void *handle, const xmedia_svp_modules *model)
{
    xmedia_s32 ret;

    detect_param *param = (detect_param *)handle;
    // 17个人体关键点
    xmedia_s32 *keypoint_len = (xmedia_s32 *)calloc(1, sizeof(xmedia_s32));
    if (keypoint_len == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "keypoint_len calloc error !\n");
        return XMEDIA_FAILURE;
    }
    *keypoint_len = PEOPLE_KEYPOINT_LEN;
    param->private_data = (xmedia_void *)keypoint_len;

    ret = yolov8_init(param, model);
    if (ret != XMEDIA_SUCCESS) {
        free(keypoint_len);
        SVP_TRACE(MODULE_DBG_ERR, "yolov8 model failed !\n");
        return XMEDIA_FAILURE;
    }
    param->type = XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT;

    return ret;
}

static xmedia_s32 pd_deinit(xmedia_void *handle)
{
    detect_param *param = (detect_param *)handle;

    xmedia_s32 *keypoint_len = (xmedia_s32 *)(param->private_data);
    if (keypoint_len != XMEDIA_NULL) {
        free(keypoint_len);
    }

    if (*(param->model.user_count) == 1) {
        *(param->model.user_count) -= 1;
        return npu_unload_model(&param->model);
    }

    SVP_TRACE(MODULE_DBG_DEBUG, "detect_deinit, detect_modle_user_count: %d\n", *(param->model.user_count));
    *(param->model.user_count) -= 1;

    return XMEDIA_SUCCESS;
}

static xmedia_s32 pd_set_attr(xmedia_void *handle, const xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_set_attr((detect_param *)handle, ex_attr);
}

static xmedia_s32 pd_get_attr(xmedia_void *handle, xmedia_svp_detect_base_attr *ex_attr)
{
    return detect_get_attr((detect_param *)handle, ex_attr);
}

xmedia_s32 detect_person_keypoint_create(xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "person detect new ptr is null\n");
        return XMEDIA_FAILURE;
    }

    detect_param *param = (detect_param *)calloc(1, sizeof(detect_param));
    CHECK_CALLOC_RETURN_ERROR(param);
    mod->param = (xmedia_void *)param;
    mod->init = (xmedia_svp_mod_init)pd_init;
    mod->deinit = (xmedia_svp_mod_deinit)pd_deinit;
    //mod->process = (xmedia_svp_mod_process)pd_process;
    mod->process = NULL;
    mod->set_attr = (xmedia_svp_mod_setattr)pd_set_attr;
    mod->get_attr = (xmedia_svp_mod_getattr)pd_get_attr;

    return XMEDIA_SUCCESS;
}

xmedia_s32 detect_person_keypoint_destroy(xmedia_svp_base_module *mod)
{
    if (mod->param == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param ptr is null\n");
        return XMEDIA_FAILURE;
    }
    free(mod->param);

    return XMEDIA_SUCCESS;
}
