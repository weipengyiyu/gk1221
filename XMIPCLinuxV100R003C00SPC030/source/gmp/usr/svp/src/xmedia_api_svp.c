#include "xmedia_svp.h"
#include "xmedia_npu_common.h"
#include "xmedia_npu.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include "face_detect.h"
#include "person_detect.h"
#include "car_detect.h"
#include "pet_detect.h"
#include "xmedia_svp_std.h"
#include "svp_core.h"
#include "face_recognition.h"
#include "face_attribute.h"
#include "head_detect.h"
#include "electric_bicycle_detect.h"
#include "person_keypoint_detect.h"
#include "non_motorized_vehicle_detect.h"
#include "fireworks_detect.h"
#include "pack_detect.h"
#include "opensource_yolov5_detect.h"
#include "lpr_recognition.h"
#include "vehicle_recognition.h"
#include "passenger_flow_statistics_detect.h"
#include "off_duty_detect.h"
#include "boundary_detect.h"
#include "gesture_recognition.h"
#include "video_attribute_nn.h"
#include "svp_proc.h"
#include "yolov8.h"
#include "svp_deepsort.h"

// 此处每次发布版本要手动更新
static const xmedia_char *XMEDIA_SVP_VERSION_INFO = "0.0.0.241213_alpha";
xmedia_svp_base_module *g_svp_module[XMEDIA_SVP_MAX_GROUP_NUM];
xmedia_svp_fr_module *g_fr_module[XMEDIA_SVP_MAX_FR_GROUP_NUM];
xmedia_svp_gesture_module *g_gesture_module[XMEDIA_SVP_MAX_GESTURE_GROUP_NUM];
xmedia_svp_complex_module *g_complex_module[XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM];
static xmedia_void* g_lpr_module[XMEDIA_SVP_MAX_LPR_GROUP_NUM];
static xmedia_void* g_vehicle_module[XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM];
xmedia_svp_lpr_attr g_lpr_proc_info[XMEDIA_SVP_MAX_LPR_GROUP_NUM];
xmedia_svp_vehicle_attr g_vehicle_proc_info[XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM];
static xmedia_svp_deepsort_context *g_deepsort_context[XMEDIA_SVP_MAX_GROUP_NUM];

#ifdef DEBUG_PROC_INFO
xmedia_svp_dbg_info g_svp_dbg_info = {0};
xmedia_svp_dbg_info g_svp_dbg_fr_info = {0};
xmedia_svp_dbg_info g_svp_dbg_fva_info = {0};
xmedia_svp_dbg_info g_svp_dbg_lpr_info = {0};
xmedia_svp_dbg_info g_svp_dbg_vehicle_info = {0};
xmedia_svp_dbg_info g_svp_dbg_gesture_info = {0};
#endif

static xmedia_s32 module_create(xmedia_svp_alg_type type, xmedia_svp_base_module *mod)
{
    switch (type) {
        case XMEDIA_SVP_ALG_TYPE_PERSON:
        case XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON:
            return detect_person_create(mod);
        case XMEDIA_SVP_ALG_TYPE_FACE:
            return detect_face_create(mod);
        case XMEDIA_SVP_ALG_TYPE_CAR:
        case XMEDIA_SVP_ALG_TYPE_BOUNDARY_CAR:
            return detect_car_create(mod);
        case XMEDIA_SVP_ALG_TYPE_PET:
            return detect_pet_create(mod);
        case XMEDIA_SVP_ALG_TYPE_HEAD:
        case XMEDIA_SVP_ALG_TYPE_OFF_DUTY:
        case XMEDIA_SVP_ALG_TYPE_PFS:
            return detect_head_create(mod);
        case XMEDIA_SVP_ALG_TYPE_ELECTRIC_BICYCLE:
            return detect_electric_bicycle_create(mod);
        case XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE:
            return detect_non_motorized_vehicle_create(mod);
        case XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT:
            return detect_person_keypoint_create(mod);
        case XMEDIA_SVP_ALG_TYPE_FIREWORKS:
            return detect_fireworks_create(mod);
        case XMEDIA_SVP_ALG_TYPE_PACK:
            return detect_pack_create(mod);
        case XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE:
            return detect_opensource_yolov5_create(mod);
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get type[%u] not support\n", type);
            return XMEDIA_FAILURE;
    }
}

static xmedia_s32 module_destroy(xmedia_svp_alg_type type, xmedia_svp_base_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "ptr is null\n");
        return XMEDIA_FAILURE;
    }

    switch (type) {
        case XMEDIA_SVP_ALG_TYPE_PERSON:
        case XMEDIA_SVP_ALG_TYPE_BOUNDARY_PERSON:
            return detect_person_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_FACE:
            return detect_face_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_CAR:
        case XMEDIA_SVP_ALG_TYPE_BOUNDARY_CAR:
            return detect_car_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_PET:
            return detect_pet_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_HEAD:
        case XMEDIA_SVP_ALG_TYPE_OFF_DUTY:
        case XMEDIA_SVP_ALG_TYPE_PFS:
            return detect_head_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_ELECTRIC_BICYCLE:
            return detect_electric_bicycle_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_NON_MOTORIZED_VEHICLE:
            return detect_non_motorized_vehicle_create(mod);
        case XMEDIA_SVP_ALG_TYPE_PERSON_KEYPOINT:
            return detect_person_keypoint_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_FIREWORKS:
            return detect_fireworks_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_PACK:
            return detect_pack_destroy(mod);
        case XMEDIA_SVP_ALG_TYPE_OPEN_SOURCE:
            return detect_opensource_yolov5_destroy(mod);
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get type[%u] not support\n", type);
            return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}


static xmedia_s32 fva_module_create(xmedia_svp_alg_type type, xmedia_svp_complex_module *mod)
{
    switch (type) {
        case XMEDIA_SVP_ALG_TYPE_FACE_ATTRIBUTE:
            return video_attribute_face_create(mod);
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get type[%u] not support\n", type);
            return XMEDIA_FAILURE;
    }
}

static xmedia_s32 fva_module_destroy(xmedia_svp_alg_type type, xmedia_svp_complex_module *mod)
{
    if (mod == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "ptr is null\n");
        return XMEDIA_FAILURE;
    }

    switch (type) {
        case XMEDIA_SVP_ALG_TYPE_FACE_ATTRIBUTE:
            return video_attribute_face_destroy(mod);
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get type[%u] not support\n", type);
            return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static inline xmedia_s32 svp_module_init(xmedia_svp_base_module *mod, const xmedia_svp_modules *model) {
    if ((model->format != XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP) &&
        (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_RGB888)) {
        SVP_TRACE(MODULE_DBG_ERR, "input data format [%u] not support\n", model->format);
        return XMEDIA_FAILURE;
    }
    if (mod && mod->init && mod->param && model) {
        return mod->init(mod->param, model);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_module_deinit(xmedia_svp_base_module *mod) {
    if (mod && mod->deinit && mod->param) {
        return mod->deinit(mod->param);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_fva_module_init(xmedia_svp_complex_module *mod, const xmedia_svp_fva_model *model) {
    if ((model->format != XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP) &&
        (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_RGB888)) {
        SVP_TRACE(MODULE_DBG_ERR, "input data format [%u] not support\n", model->format);
        return XMEDIA_FAILURE;
    }
    if (mod && mod->init && mod->param && model) {
        return mod->init(mod->param, model);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_complex_module_deinit(xmedia_svp_complex_module *mod) {
    if (mod && mod->deinit && mod->param) {
        return mod->deinit(mod->param);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_complex_module_process(xmedia_svp_complex_module *mod, const xmedia_svp_complex_input *img,
                                           xmedia_svp_fva_result_info *process_ret) {
    if (mod && mod->process && mod->param && img && process_ret) {
        return mod->process(mod->param, img, process_ret);
    } else {
        return XMEDIA_FAILURE;
    }
}


static inline xmedia_s32 svp_module_process(xmedia_svp_base_module *mod, const xmedia_svp_input_image *img,
                                           xmedia_svp_detect_result_info *process_ret) {
    if (mod && mod->process && mod->param && img && process_ret) {
        return mod->process(mod->param, img, process_ret);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_module_set_cfg(xmedia_svp_base_module *mod, const xmedia_svp_detect_base_attr *cfg) {
    if (mod && mod->set_attr && mod->param && cfg) {
        return mod->set_attr(mod->param, cfg);
    } else {
        return XMEDIA_FAILURE;
    }
}

static inline xmedia_s32 svp_module_get_cfg(xmedia_svp_base_module *mod, xmedia_svp_detect_base_attr *cfg) {
    if (mod && mod->get_attr && mod->param && cfg) {
        return mod->get_attr(mod->param, cfg);
    } else {
        return XMEDIA_FAILURE;
     }
}

xmedia_s32 xmedia_svp_init()
{
    xmedia_s32 ret;

    ret = npu_init_context();
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp init failed \n");
        return XMEDIA_FAILURE;
    }

    if(check_npu_init_flag() > 1) {
        return XMEDIA_SUCCESS;
    }

#ifdef DEBUG_PROC_INFO
    ret = svp_init_proc();
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp init proc failed \n");
        return XMEDIA_FAILURE;
    }
#endif
    ret = xmedia_vgs_init();
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vgs init failed \n");
        return XMEDIA_FAILURE;
    }
    memset(g_svp_module, 0, sizeof(xmedia_svp_base_module*) * XMEDIA_SVP_MAX_GROUP_NUM);
    memset(g_fr_module, 0, sizeof(xmedia_svp_fr_module*) * XMEDIA_SVP_MAX_FR_GROUP_NUM);
    memset(g_complex_module, 0, sizeof(xmedia_svp_complex_module*) * XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM);

    return ret;
}

xmedia_s32 xmedia_svp_uninit()
{
    xmedia_s32 ret;
    xmedia_u32 index;

    ret = npu_release_context();
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "npu_release_context failed ! \n");
        return XMEDIA_FAILURE;
    }

    if (check_npu_init_flag() > 0) {
        return XMEDIA_SUCCESS;
    }

    for (index = 0; index < XMEDIA_SVP_MAX_GROUP_NUM; index++) {
        if (g_svp_module[index] != XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR, "there are models undestroy !\n");
            return XMEDIA_FAILURE;
        }
    }

    xmedia_vgs_exit();

#ifdef DEBUG_PROC_INFO
    svp_deinit_proc();
#endif

    return ret;
}

xmedia_s32 xmedia_svp_create(xmedia_s32 *handle, const xmedia_svp_model *model)
{
    xmedia_s32 ret;
    xmedia_u32 index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "svp not init !\n");
        return XMEDIA_FAILURE;
    }

    if ((handle ==  XMEDIA_NULL) || (model == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }
    if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
        check_file_exist(model->model_info.file.pathname) != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, " svp create failed !\n");
        return XMEDIA_FAILURE;
    }
    *handle = -1;

    pthread_mutex_lock(get_svp_mutex_hdl());
    for (index = 0; index < XMEDIA_SVP_MAX_GROUP_NUM; index++) {
        if (g_svp_module[index] == XMEDIA_NULL) {
            break;
        }
    }
    if (index >= XMEDIA_SVP_MAX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "index=%u, max num  support (16) \n", index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_svp_module[index] = (xmedia_svp_base_module *)calloc(1, sizeof(xmedia_svp_base_module));
    if (g_svp_module[index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "module calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    ret = module_create(model->alg_type, g_svp_module[index]);
    if (ret != XMEDIA_SUCCESS) {
        free(g_svp_module[index]);
        g_svp_module[index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "load failed, alg_type: %d \n", model->alg_type);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    g_svp_module[index]->type = model->alg_type;

    xmedia_svp_modules svp_module;
    svp_module.alg_type = model->alg_type;
    svp_module.format = model->format;
    svp_module.load_mode = model->model_type;
    svp_module.buf = model->model_info.mem.buf;
    svp_module.len = model->model_info.mem.len;
    svp_module.pathname = model->model_info.file.pathname;
    ret = svp_module_init(g_svp_module[index], &svp_module);
    if (ret != XMEDIA_SUCCESS) {
        module_destroy(g_svp_module[index]->type, g_svp_module[index]);
        free(g_svp_module[index]);
        g_svp_module[index] = XMEDIA_NULL;
        pthread_mutex_unlock(get_svp_mutex_hdl());
        SVP_TRACE(MODULE_DBG_ERR, "load failed, format: %d \n", model->format);
        return XMEDIA_FAILURE;
    }

     ((detect_param*)(g_svp_module[index]->param))->type = model->alg_type;
    *handle = index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_info.handle_num++;
    g_svp_dbg_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)detect_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_destroy(xmedia_s32 handle)
{
    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "svp not init !\n");
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "svp handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    if (svp_module_deinit(g_svp_module[handle]) != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, " handle:%d,module deinit failed !\n", handle);
    }
    module_destroy(g_svp_module[handle]->type, g_svp_module[handle]);

    free(g_svp_module[handle]);
    g_svp_module[handle] = XMEDIA_NULL;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_info.handle_num--;
    g_svp_dbg_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)detect_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fva_create(xmedia_s32 *handle, const xmedia_svp_fva_model *model)
{
    xmedia_s32 ret;
    xmedia_u32 index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "svp not init !\n");
        return XMEDIA_FAILURE;
    }
    if ((handle ==  XMEDIA_NULL) || (model == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }
    for (xmedia_u8 i = 0; i < model->model_num; i++) {
        if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
            check_file_exist(model->model_info[i].file.pathname) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "fva create failed !\n");
            return XMEDIA_FAILURE;
        }
    }
    *handle = -1;

    pthread_mutex_lock(get_svp_mutex_hdl());
    for (index = 0; index < XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM; index++) {
        if (g_complex_module[index] == XMEDIA_NULL) {
            break;
        }
    }
    if (index >= XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "index=%u, not support\n", index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_complex_module[index] = (xmedia_svp_complex_module *)calloc(1, sizeof(xmedia_svp_complex_module));
    if (g_complex_module[index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "module calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    ret = fva_module_create(model->alg_type, g_complex_module[index]);
    if (ret != XMEDIA_SUCCESS) {
        free(g_complex_module[index]);
        g_complex_module[index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "load failed, alg_type: %d \n", model->alg_type);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    g_complex_module[index]->type = model->alg_type;

    ret = svp_fva_module_init(g_complex_module[index], model);
    if (ret != XMEDIA_SUCCESS) {
        fva_module_destroy(g_complex_module[index]->type, g_complex_module[index]);
        free(g_complex_module[index]);
        g_complex_module[index] = XMEDIA_NULL;
        pthread_mutex_unlock(get_svp_mutex_hdl());
        SVP_TRACE(MODULE_DBG_ERR, "load failed, format: %d \n", model->format);
        return XMEDIA_FAILURE;
    }

    *handle = index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_fva_info.handle_num++;
    g_svp_dbg_fva_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)fva_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_fva_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fva_destroy(xmedia_s32 handle)
{
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_complex_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "svp handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    if (svp_complex_module_deinit(g_complex_module[handle]) != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, " handle:%d,module deinit failed !\n", handle);
    }
    fva_module_destroy(g_complex_module[handle]->type, g_complex_module[handle]);

    free(g_complex_module[handle]);
    g_complex_module[handle] = XMEDIA_NULL;

#ifdef DEBUG_PROC_INFO
    g_svp_dbg_fva_info.handle_num--;
    g_svp_dbg_fva_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)fva_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_fva_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fva_set_attr(xmedia_s32 handle, const xmedia_svp_fva_attr *attr)
{
    video_attribute_param *param;
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "set null attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr->fva_classify_cnt > 10 || attr->fva_classify_cnt < 0 || attr->fva_luma_thres < 0
       || attr->fva_luma_thres > 100 || attr->fva_timeout_reconfirm < 0 || attr->max_detect_num < 0) {
        SVP_TRACE(MODULE_DBG_ERR, "set param err! handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_complex_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "svp handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    param = g_complex_module[handle]->param;
    param->face_attr_cnt_thd = attr->fva_classify_cnt;
    param->luma_thres = attr->fva_luma_thres;
    param->tracker_age_in = attr->tracker_age_in;
    param->fva_timeout_reconfirm = attr->fva_timeout_reconfirm;
    param->person_detect_attr->attr.max_target_num = attr->max_detect_num;

#ifdef DEBUG_PROC_INFO
    (xmedia_void)fva_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_fva_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fva_get_attr(xmedia_s32 handle, xmedia_svp_fva_attr *attr)
{
    video_attribute_param *param;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_COMPLEX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_complex_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "svp handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    memset(attr, 0, sizeof(xmedia_svp_fva_attr));
    param = g_complex_module[handle]->param;
    attr->fva_classify_cnt = param->face_attr_cnt_thd;
    attr->fva_luma_thres = param->luma_thres;
    attr->tracker_age_in = param->tracker_age_in;
    attr->fva_timeout_reconfirm = param->fva_timeout_reconfirm;
    attr->max_detect_num = param->person_detect_attr->attr.max_target_num;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}


xmedia_s32 xmedia_svp_dup_handle(xmedia_s32 old_handle, xmedia_s32 *new_handle)
{
    xmedia_s32 ret;
    xmedia_u32 index;
    detect_param *param;
    detect_param *param_old;
    xmedia_svp_modules *model;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "svp not init !\n");
        return XMEDIA_FAILURE;
    }

    if ((old_handle < 0) || (old_handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "old_handle is invalid \n");
        return XMEDIA_FAILURE;
    }

    if (new_handle == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "new_handle is null\n");
        return XMEDIA_FAILURE;
    }
    *new_handle = -1;

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[old_handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "g_svp_module[old_handle] is NULL \n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    for (index = 0; index < XMEDIA_SVP_MAX_GROUP_NUM; index++) {
        if (g_svp_module[index] == XMEDIA_NULL) {
            break;
        }
    }
    if (index >= XMEDIA_SVP_MAX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "index=%u, not support\n", index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_svp_module[index] = (xmedia_svp_base_module *)calloc(1, sizeof(xmedia_svp_base_module));
    if (g_svp_module[index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "module calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    param_old = (detect_param *)g_svp_module[old_handle]->param;
    model = &param_old->model_attr;

    // copy old handle, 注意指针
    ret = module_create(model->alg_type, g_svp_module[index]);
    if (ret != XMEDIA_SUCCESS) {
        free(g_svp_module[index]);
        g_svp_module[index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "load failed, alg_type: %d \n", model->alg_type);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    g_svp_module[index]->type = model->alg_type;

    param = (detect_param *)g_svp_module[index]->param;
    param->dup_flag = XMEDIA_TRUE; // 这里置位，确保new_handle不会再加载模型，而是选择复用old_handel的model
    param->model = param_old->model;

    memcpy(&param->attr, &param_old->attr, sizeof(xmedia_svp_detect_base_attr));
    param->thres_desig = param_old->thres_desig;
    memcpy(&param->low_bitrate_enable, &param_old->low_bitrate_enable, sizeof(param_old->low_bitrate_enable));
    memcpy(&param->smart_ae_enable, &param_old->smart_ae_enable, sizeof(param_old->smart_ae_enable));

    param->tracklet.enable = param_old->tracklet.enable;
    param->tracklet.high_score_thres = param_old->tracklet.high_score_thres;
    param->tracklet.activated_tracker_thres = param_old->tracklet.activated_tracker_thres;
    param->tracklet.tracked_tracker_thres = param_old->tracklet.tracked_tracker_thres;
    param->tracklet.unactivated_tracker_thres = param_old->tracklet.unactivated_tracker_thres;
    param->tracklet.track_age_thres = param_old->tracklet.track_age_thres;
    param->tracklet.num = param_old->tracklet.num;

    param->movement_result.svp_movement_enable = param_old->movement_result.svp_movement_enable;
    param->movement_result.to_motion_thres = param_old->movement_result.to_motion_thres;
    param->movement_result.to_stillness_thres = param_old->movement_result.to_stillness_thres;
    param->movement_result.movement_fps_thres = param_old->movement_result.movement_fps_thres;
    param->movement_result.num = param_old->movement_result.num;

    memcpy(&param->box_area_limit, &param_old->box_area_limit, sizeof(svp_box_area_limit));
    memcpy(&param->box_edge_limit, &param_old->box_edge_limit, sizeof(svp_box_edge_limit));

    ret = svp_module_init(g_svp_module[index], model);
    if (ret != XMEDIA_SUCCESS) {
        module_destroy(g_svp_module[index]->type, g_svp_module[index]);
        free(g_svp_module[index]);
        g_svp_module[index] = XMEDIA_NULL;
        pthread_mutex_unlock(get_svp_mutex_hdl());
        SVP_TRACE(MODULE_DBG_ERR, "load failed, format: %d \n", model->format);
        return XMEDIA_FAILURE;
    }

    *new_handle = index;

#ifdef DEBUG_PROC_INFO
    g_svp_dbg_info.handle_num++;
    g_svp_dbg_info.handle_flag[*new_handle] = XMEDIA_TRUE;
    (xmedia_void)detect_proc_update_info(XMEDIA_TRUE, *new_handle, &g_svp_dbg_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_base_attr(xmedia_s32 handle, const xmedia_svp_detect_base_attr *attr)
{
    xmedia_s32 ret;

    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr->detect_threshold <= 0 || attr->detect_threshold > 1 ||
        attr->classifier_threshold <= 0 || attr->classifier_threshold > 1 ||
        attr->iou_threshold <= 0 || attr->iou_threshold > 1 ||
        attr->max_target_num <= 0 || attr->max_target_num > XMEDIA_SVP_MAX_TARGET_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, set base attr param err!\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "set attr error, handle:%d invalid module:%p \n",
                                   handle, g_svp_module[handle]);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    ret = svp_module_set_cfg(g_svp_module[handle], attr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp set attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
#ifdef DEBUG_PROC_INFO
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_base_attr(xmedia_s32 handle, xmedia_svp_detect_base_attr *attr)
{
    xmedia_s32 ret;

    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = svp_module_get_cfg(g_svp_module[handle], attr);
    if (ret != XMEDIA_SUCCESS ) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error. handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_venc_low_bitrate(xmedia_s32 handle, xmedia_s32 venc_chn, xmedia_bool enable)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if ((venc_chn < 0) || (venc_chn >= XMEDIA_SVP_MAX_VENC_CHN_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "venc_chn=%d, invalid param!\n", venc_chn);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];

    ((detect_param *)(svp_module->param))->low_bitrate_enable[venc_chn] = enable;
#ifdef DEBUG_PROC_INFO
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_venc_low_bitrate(xmedia_s32 handle, xmedia_s32 venc_chn, xmedia_bool *enable)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if ((venc_chn < 0) || (venc_chn >= XMEDIA_SVP_MAX_VENC_CHN_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "venc_chn=%d, invalid param!\n", venc_chn);
        return XMEDIA_FAILURE;
    }
    if (enable == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];

    *enable = ((detect_param *)(svp_module->param))->low_bitrate_enable[venc_chn];
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_smart_ae(xmedia_s32 handle, xmedia_s32 vi_pipe, xmedia_bool enable)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if ((vi_pipe < 0) || (vi_pipe >= XMEDIA_SVP_MAX_VI_PIPE_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "vi_pipe=%d, invalid param!\n", vi_pipe);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->smart_ae_enable[vi_pipe] = enable;
#ifdef DEBUG_PROC_INFO
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_smart_ae(xmedia_s32 handle, xmedia_s32 vi_pipe, xmedia_bool *enable)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if ((vi_pipe < 0) || (vi_pipe >= XMEDIA_SVP_MAX_VI_PIPE_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "vi_pipe=%d, invalid param!\n", vi_pipe);
        return XMEDIA_FAILURE;
    }
    if (enable == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];

    *enable = ((detect_param *)(svp_module->param))->smart_ae_enable[vi_pipe];
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fva_process(xmedia_s32 handle, const xmedia_svp_complex_input input_img,
                                        xmedia_svp_fva_result_info *result)
{
    xmedia_s32 ret;

#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if ((input_img.frame[0] == XMEDIA_NULL) || (input_img.frame[1] == XMEDIA_NULL) ||(result == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, input_img=%p, result=%p\n", handle, input_img.frame[0], result);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_complex_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "complex process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(result, 0x00, sizeof(xmedia_svp_fva_result_info));
#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_complex_module_process(g_complex_module[handle], &input_img, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp complex process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_fva_info.cur_time = cur_time;
    xmedia_u64 u64TimeUseMs = (end.tv_sec - begin.tv_sec) * 1000 \
                      + (end.tv_usec - begin.tv_usec) / 1000;
    ((video_attribute_param*)(g_complex_module[handle]->param))->person_detect_attr->cost_time = u64TimeUseMs;
    (xmedia_void)fva_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_fva_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img,
                                        xmedia_svp_detect_result_info *result)
{
    xmedia_s32 ret;
#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if ((input_img == XMEDIA_NULL) || (result == XMEDIA_NULL) || (input_img->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, input_img=%p, result=%p\n", handle, input_img, result);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(result, 0x00, sizeof(xmedia_svp_detect_result_info));
#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_module_process(g_svp_module[handle], input_img, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_info.cur_time = cur_time;
    xmedia_u64 u64TimeUseMs = (end.tv_sec - begin.tv_sec) * 1000 \
                      + (end.tv_usec - begin.tv_usec) / 1000;
    ((detect_param*)(g_svp_module[handle]->param))->cost_time = u64TimeUseMs;
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_detect_keypoint_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img,
                                        xmedia_svp_detect_result_info *result, xmedia_svp_detect_keypoint_result_info *keypoints)
{
    xmedia_s32 ret;
#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if ((input_img == XMEDIA_NULL) || (result == XMEDIA_NULL) ||
        (keypoints == XMEDIA_NULL) || (input_img->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, input_img=%p, result=%p\n", handle, input_img, result);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(result, 0x00, sizeof(xmedia_svp_detect_result_info));
    memset(keypoints, 0x0, sizeof(xmedia_svp_detect_keypoint_result_info));
#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = detect_keypoint_process(g_svp_module[handle]->param, input_img, result, keypoints);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_info.cur_time = cur_time;
    xmedia_u64 u64TimeUseMs = (end.tv_sec - begin.tv_sec) * 1000 \
                      + (end.tv_usec - begin.tv_usec) / 1000;
    ((detect_param*)(g_svp_module[handle]->param))->cost_time = u64TimeUseMs;
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_area_limit(xmedia_s32 handle, const xmedia_svp_area_limit_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    if ((attr->min_area >= MAX_BOX_LIMIT_AREA) || (attr->max_area <= 0) || (attr->max_area <= attr->min_area) ||
        (attr->max_area > MAX_BOX_LIMIT_AREA) || (attr->min_area < 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "limit area error, handle=%d, max_area=%.2f, min_area=%.2f\n", handle, attr->max_area,
                    attr->min_area);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->box_area_limit.enable = attr->enable;
    if (attr->enable) {
        ((detect_param *)(svp_module->param))->box_area_limit.min_area = attr->min_area;
        ((detect_param *)(svp_module->param))->box_area_limit.max_area = attr->max_area;
    }

#ifdef DEBUG_PROC_INFO
 //   svp_write_proc();
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_area_limit(xmedia_s32 handle, xmedia_svp_area_limit_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    attr->enable = ((detect_param *)(svp_module->param))->box_area_limit.enable;
    attr->min_area = ((detect_param *)(svp_module->param))->box_area_limit.min_area;
    attr->max_area = ((detect_param *)(svp_module->param))->box_area_limit.max_area;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_edge_limit(xmedia_s32 handle, const xmedia_svp_edge_limit_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    if (attr->enable == XMEDIA_FALSE) {
        return XMEDIA_SUCCESS;
    }

    if ((attr->w_edge > INPUT_DEFAULT_WIDE / 2) || (attr->h_edge > INPUT_DEFAULT_HIGH / 2)
        || (attr->w_edge < 0) || (attr->h_edge < 0)) {
        SVP_TRACE(MODULE_DBG_ERR, "limit edge error, handle=%d, w_edge=%f, h_edge=%f \n", handle, attr->w_edge,
                    attr->h_edge);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->box_edge_limit.enable = attr->enable;
    if (attr->enable) {
        ((detect_param *)(svp_module->param))->box_edge_limit.w_edge = attr->w_edge;
        ((detect_param *)(svp_module->param))->box_edge_limit.h_edge = attr->h_edge;
    }

#ifdef DEBUG_PROC_INFO
//    svp_write_proc();
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_edge_limit(xmedia_s32 handle, xmedia_svp_edge_limit_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    attr->enable = ((detect_param *)(svp_module->param))->box_edge_limit.enable;
    attr->w_edge = ((detect_param *)(svp_module->param))->box_edge_limit.w_edge;
    attr->h_edge = ((detect_param *)(svp_module->param))->box_edge_limit.h_edge;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_bytetracker(xmedia_s32 handle, const xmedia_svp_bytetracker_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->tracklet.enable = attr->enable;
    if (attr->enable == XMEDIA_FALSE) {
#ifdef DEBUG_PROC_INFO
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_SUCCESS;
    }
    if ((attr->high_score_thres <= 0) || (attr->high_score_thres >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->tracklet.high_score_thres = attr->high_score_thres;
    }
    if ((attr->activated_tracker_thres <= 0) || (attr->activated_tracker_thres >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->tracklet.activated_tracker_thres = attr->activated_tracker_thres;
    }
    if ((attr->tracked_tracker_thres <= 0) || (attr->tracked_tracker_thres >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->tracklet.tracked_tracker_thres = attr->tracked_tracker_thres;
    }
    if ((attr->unactivated_tracker_thres <= 0) || (attr->unactivated_tracker_thres >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->tracklet.unactivated_tracker_thres = attr->unactivated_tracker_thres;
    }
    if (attr->track_age_thres < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->tracklet.track_age_thres = attr->track_age_thres;
    }
#ifdef DEBUG_PROC_INFO
    (xmedia_void)detect_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_bytetracker(xmedia_s32 handle, xmedia_svp_bytetracker_attr *attr)
{
    xmedia_svp_base_module *svp_module;
    detect_param* param;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    param = (detect_param*)svp_module->param;
    attr->enable = param->tracklet.enable;
    attr->high_score_thres = param->tracklet.high_score_thres;
    attr->activated_tracker_thres = param->tracklet.activated_tracker_thres;
    attr->tracked_tracker_thres = param->tracklet.tracked_tracker_thres;
    attr->unactivated_tracker_thres = param->tracklet.unactivated_tracker_thres;
    attr->track_age_thres = param->tracklet.track_age_thres;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_motion_detect(xmedia_s32 handle, const xmedia_svp_motion_detect_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr->to_motion_thres <= 0 || attr->to_stillness_thres <= 0 || attr->motion_fps_thres <= 0
        || attr->to_motion_thres > 1 || attr->to_stillness_thres > 1 || attr->motion_fps_thres > 0xfffff) {
        SVP_TRACE(MODULE_DBG_ERR, "motion set param err \n");
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];

    if (((detect_param *)(svp_module->param))->tracklet.enable == XMEDIA_FALSE && attr->enable == XMEDIA_TRUE) {
        SVP_TRACE(MODULE_DBG_ERR, "can not set motion detect, beause tracker is unable\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ((detect_param *)(svp_module->param))->movement_result.svp_movement_enable = attr->enable;
    ((detect_param *)(svp_module->param))->movement_result.to_motion_thres = attr->to_motion_thres;
    ((detect_param *)(svp_module->param))->movement_result.to_stillness_thres = attr->to_stillness_thres;
    ((detect_param *)(svp_module->param))->movement_result.movement_fps_thres = attr->motion_fps_thres;

#ifdef DEBUG_PROC_INFO
 //   svp_write_proc();
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_motion_detect(xmedia_s32 handle, xmedia_svp_motion_detect_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr  == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    attr->enable = ((detect_param *)(svp_module->param))->movement_result.svp_movement_enable;
    attr->to_motion_thres = ((detect_param *)(svp_module->param))->movement_result.to_motion_thres;
    attr->to_stillness_thres = ((detect_param *)(svp_module->param))->movement_result.to_stillness_thres;
    attr->motion_fps_thres = ((detect_param *)(svp_module->param))->movement_result.movement_fps_thres;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_roi(xmedia_s32 handle, const xmedia_svp_roi_attr *attr)
{
    xmedia_svp_base_module *svp_module;
    xmedia_u32 i;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    if ((attr->region_num <= 0) || (attr->region_num > XMEDIA_SVP_MAX_ROI_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "region_num invalid, handle=%d\n", handle);
        return XMEDIA_FAILURE;
    }

    for (i = 0; i < attr->region_num; i++) {
        if ((attr->region_rect[i].x1 < 0) || (attr->region_rect[i].x2 < 0) ||(attr->region_rect[i].y1 < 0) ||
            (attr->region_rect[i].y2 < 0) || (attr->region_rect[i].x1 >= attr->region_rect[i].x2) ||
            (attr->region_rect[i].y1 >= attr->region_rect[i].y2)) {
            SVP_TRACE(MODULE_DBG_ERR, "region_rect invalid, handle=%d\n", handle);
            return XMEDIA_FAILURE;
        }
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->roi.enable = attr->enable;
    if (attr->enable == XMEDIA_FALSE) {
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_SUCCESS;
    }
    if ((attr->roi_thres <= 0) || (attr->roi_thres >= 1)) {
        ((detect_param *)(svp_module->param))->roi.roi_thres = SVP_ROI_THRESHOLD;
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        ((detect_param *)(svp_module->param))->roi.roi_thres = attr->roi_thres;
    }
    ((detect_param *)(svp_module->param))->roi.region_num = attr->region_num;
    memcpy(&((detect_param *)(svp_module->param))->roi.region_rect, &attr->region_rect, sizeof(attr->region_rect));
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_roi(xmedia_s32 handle, xmedia_svp_roi_attr *attr)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr  == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    svp_module = g_svp_module[handle];
    attr->enable = ((detect_param *)(svp_module->param))->roi.enable;
    attr->roi_thres = ((detect_param *)(svp_module->param))->roi.roi_thres;
    attr->region_num = ((detect_param *)(svp_module->param))->roi.region_num;
    memcpy(&attr->region_rect, &((detect_param *)(svp_module->param))->roi.region_rect, sizeof(attr->region_rect));
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_sensitive_mode(xmedia_s32 handle, xmedia_svp_sensitive_mode mode)
{
    detect_param *param;
    xmedia_s32 ret;
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    
    if (mode == XMEDIA_SVP_SENSETIVE_NONE) {
        return XMEDIA_SUCCESS;
    }
    
    if(mode != XMEDIA_SVP_SENSETIVE_HIGH && mode != XMEDIA_SVP_SENSETIVE_LOW){
        SVP_TRACE(MODULE_DBG_ERR, "mode=%d, not support\n", mode);
        return XMEDIA_FAILURE;
    }

    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d \n", handle);
   //     pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    xmedia_svp_detect_base_attr base_attr = {0};
    xmedia_svp_bytetracker_attr bytetracker_attr = {0};
    xmedia_svp_motion_detect_attr motion_attr = {0};

    if (mode == XMEDIA_SVP_SENSETIVE_HIGH) {
        base_attr.detect_threshold = 0.5f;
        base_attr.classifier_threshold = 0.9f;
        base_attr.iou_threshold = 0.5f;
        base_attr.max_target_num = 10;
        ret = xmedia_svp_set_base_attr(handle, &base_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "svp alg set error, use default.\n");
        }

        bytetracker_attr.enable = XMEDIA_FALSE;
        ret = xmedia_svp_set_bytetracker(handle, &bytetracker_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "set bytetracker failed!\n");
        }

        motion_attr.enable = XMEDIA_FALSE;
        ret = xmedia_svp_set_motion_detect(handle, &motion_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "set motion detect failed!\n");
        }
    }else if (mode == XMEDIA_SVP_SENSETIVE_LOW) {
        base_attr.detect_threshold = 0.65f;
        base_attr.classifier_threshold = 0.01;
        base_attr.iou_threshold = 0.5f;
        base_attr.max_target_num = 10;
        ret = xmedia_svp_set_base_attr(handle, &base_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "svp alg set error, use default.\n");
        }

        bytetracker_attr.enable = XMEDIA_TRUE;
        bytetracker_attr.high_score_thres = 0.75f;
        bytetracker_attr.activated_tracker_thres = 0.2f;
        bytetracker_attr.tracked_tracker_thres = 0.5f;
        bytetracker_attr.unactivated_tracker_thres = 0.3f;
        bytetracker_attr.track_age_thres = 3;
        ret = xmedia_svp_set_bytetracker(handle, &bytetracker_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "set bytetracker failed!\n");
        }

        motion_attr.enable = XMEDIA_TRUE;
        motion_attr.to_motion_thres = 0.5f;
        motion_attr.to_stillness_thres = 0.9f;
        motion_attr.motion_fps_thres = 7;
        ret = xmedia_svp_set_motion_detect(handle, &motion_attr);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "set motion detect failed!\n");
        }
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    param = (detect_param *)g_svp_module[handle]->param;
    svp_module = g_svp_module[handle];
    ((detect_param *)(svp_module->param))->mode = mode;

    if ((param->type == XMEDIA_SVP_ALG_TYPE_PERSON) || (param->type == XMEDIA_SVP_ALG_TYPE_FACE)) {
    /*
        ret = xmedia_svp_set_venc_low_bitrate(handle, 0, XMEDIA_TRUE);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "svp low bitrate set error, use default.\n");
        }
    */  
   //     svp_module = g_svp_module[handle];

        ((detect_param *)(svp_module->param))->low_bitrate_enable[0] = XMEDIA_TRUE;
        
        ((detect_param *)(svp_module->param))->smart_ae_enable[0] = XMEDIA_TRUE;
        /*
        ret = xmedia_svp_set_smart_ae(handle, 0, XMEDIA_TRUE);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_WARN, "svp smart ae set error, use default.\n");
        }
        */
    }

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_sensitive_mode(xmedia_s32 handle, xmedia_svp_sensitive_mode* mode)
{
    xmedia_svp_base_module *svp_module;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    if (mode  == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "mode null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_svp_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid , handle=%d\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    svp_module = g_svp_module[handle];
    *mode = ((detect_param *)(svp_module->param))->mode;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fr_create(xmedia_s32 *handle, const xmedia_svp_fr_model *model)
{
    xmedia_s32 ret;
    xmedia_u8 i;
    xmedia_u32 fr_index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "fr sdk not init !\n");
        return XMEDIA_FAILURE;
    }

    if ((handle ==  XMEDIA_NULL) || (model == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "fr get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }
    if(model->model_num != FR_MODELS_NUM) { // 人脸识别删除质量模型后暂定为3模型
        SVP_TRACE(MODULE_DBG_ERR, "fr model num err! \n");
        return XMEDIA_FAILURE;
    }
    for (i = 0; i < FR_MODELS_NUM; i++) {
        if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
            check_file_exist(model->model_info[i].file.pathname) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "fr create failed !\n");
            return XMEDIA_FAILURE;
        }
    }

    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (fr_index = 0; fr_index < XMEDIA_SVP_MAX_FR_GROUP_NUM; fr_index++) {
        if (g_fr_module[fr_index] == XMEDIA_NULL) {
            break;
        }
    }
    if (fr_index >= XMEDIA_SVP_MAX_FR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "fr_index=%u, not support\n", fr_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    g_fr_module[fr_index] = (xmedia_svp_fr_module *)calloc(1, sizeof(xmedia_svp_fr_module));
    if (g_fr_module[fr_index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "module calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = fr_module_init(g_fr_module[fr_index], model);
    if (ret != XMEDIA_SUCCESS) {
        free(g_fr_module[fr_index]);
        g_fr_module[fr_index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "fr module_init failed! handle :%d \n",fr_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    *handle = fr_index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_fr_info.handle_num++;
    g_svp_dbg_fr_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)fr_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_fr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fr_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret;

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_FR_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_fr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "svp sdk handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    ret = fr_module_uninit(g_fr_module[handle]);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "fr module_uninit failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    free(g_fr_module[handle]);
    g_fr_module[handle] = XMEDIA_NULL;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_fr_info.handle_num--;
    g_svp_dbg_fr_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)fr_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_fr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fr_set_attr(xmedia_s32 handle, const xmedia_svp_fr_attr *attr)
{
    detect_param* param;
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_FR_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null tracker_attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_fr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    param = g_fr_module[handle]->fr_detect_attr;

    if ((attr->luma_score >= FR_MIN_LUMA) &&
        (attr->luma_score <= FR_MAX_LUMA)) {
         g_fr_module[handle]->luma_thres = attr->luma_score;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "luma_score failed, use default value\n");
    }
    if ((attr->ive_sobel_score > FR_MIN_IVE_SOBLE) &&
        (attr->ive_sobel_score <= FR_MAX_IVE_SOBLE)) {
         g_fr_module[handle]->sobel_attr->sobel_thres = attr->ive_sobel_score;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "ive_sobel_score failed, use default value\n");
    }

    if (attr->fr_pose_attr.clockwise_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.clockwise_thres > FR_MAX_FACE_POSE ||
        attr->fr_pose_attr.anticlockwise_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.anticlockwise_thres > FR_MAX_FACE_POSE ||
        attr->fr_pose_attr.left_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.left_thres > FR_MAX_FACE_POSE ||
        attr->fr_pose_attr.right_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.right_thres > FR_MAX_FACE_POSE ||
        attr->fr_pose_attr.upward_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.upward_thres > FR_MAX_FACE_POSE ||
        attr->fr_pose_attr.downward_thres < FR_MIN_FACE_POSE || attr->fr_pose_attr.downward_thres > FR_MAX_FACE_POSE) {
        g_fr_module[handle]->pose_attr.clockwise_thres = FR_DEFAULT_FACE_POSE;
        g_fr_module[handle]->pose_attr.anticlockwise_thres = FR_DEFAULT_FACE_POSE;
        g_fr_module[handle]->pose_attr.left_thres = FR_DEFAULT_FACE_POSE;
        g_fr_module[handle]->pose_attr.right_thres = FR_DEFAULT_FACE_POSE;
        g_fr_module[handle]->pose_attr.upward_thres = FR_DEFAULT_FACE_POSE;
        g_fr_module[handle]->pose_attr.downward_thres = FR_DEFAULT_FACE_POSE;
        SVP_TRACE(MODULE_DBG_ERR, "fr pose attr failed, use default value\n");
    } else {
        g_fr_module[handle]->pose_attr = attr->fr_pose_attr;
    }
    g_fr_module[handle]->debug_enable = attr->fr_debug_enable;
    g_fr_module[handle]->face_attribute_type = attr->fr_attribute_type;


    if (attr->keypoint_score < 0 || attr->keypoint_score > 1) {
        g_fr_module[handle]->fr_keypoint_attr->keypoint_thres = FR_DEFAULT_KEYPOINT_THRES;
    } else {
        g_fr_module[handle]->fr_keypoint_attr->keypoint_thres = attr->keypoint_score;
    }
/*
    if (param->type != XMEDIA_SVP_ALG_TYPE_FACE) {
        SVP_TRACE(MODULE_DBG_ERR, "detect type not support, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    
    if ((attr->select_score >= XMEDIA_SVP_SELECT_MIN_SCORE) &&
        (attr->select_score <= XMEDIA_SVP_SELECT_MAX_SCORE)) {
        g_fr_module[handle]->fr_select_attr->select_score = attr->select_score;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set select_score failed, use default value\n");
    }
*/
    param->tracklet.enable = attr->tracker_attr.enable;
    if (attr->tracker_attr.enable == XMEDIA_FALSE) {
        SVP_TRACE(MODULE_DBG_INFO, "fr_tracker is closed\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_SUCCESS;
    }
    if ((attr->tracker_attr.high_score_thres >= 0) && (attr->tracker_attr.high_score_thres <= 1)) {
        param->tracklet.high_score_thres = attr->tracker_attr.high_score_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set high_score_thres failed, use default value\n");
    }

    if ((attr->tracker_attr.activated_tracker_thres >= 0) && (attr->tracker_attr.activated_tracker_thres <= 1)) {
        param->tracklet.activated_tracker_thres = attr->tracker_attr.activated_tracker_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set activated_tracker_thres failed, use default value\n");
    }

    if ((attr->tracker_attr.tracked_tracker_thres >= 0) && (attr->tracker_attr.tracked_tracker_thres <= 1)) {
        param->tracklet.tracked_tracker_thres = attr->tracker_attr.tracked_tracker_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set tracked_tracker_thres failed, use default value\n");
    }

    if ((attr->tracker_attr.unactivated_tracker_thres >= 0) && (attr->tracker_attr.unactivated_tracker_thres <= 1)) {
        param->tracklet.unactivated_tracker_thres = attr->tracker_attr.unactivated_tracker_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set unactivated_tracker_thres failed, use default value\n");
    }

    if (attr->tracker_attr.track_age_thres >= 1) {
        param->tracklet.track_age_thres = attr->tracker_attr.track_age_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set track_age_thres failed, use default value\n");
    }

#ifdef DEBUG_PROC_INFO
    (xmedia_void)fr_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_fr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;

}

xmedia_s32 xmedia_svp_fr_get_attr(xmedia_s32 handle, xmedia_svp_fr_attr *attr)
{
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "attr null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_FR_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_fr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(attr, 0x00, sizeof(xmedia_svp_fr_attr));

    if (g_fr_module[handle]->fr_detect_attr->tracklet.enable) {
        attr->tracker_attr.enable = XMEDIA_TRUE;
        attr->tracker_attr.high_score_thres = g_fr_module[handle]->fr_detect_attr->tracklet.high_score_thres;
        attr->tracker_attr.activated_tracker_thres =
            g_fr_module[handle]->fr_detect_attr->tracklet.activated_tracker_thres;

        attr->tracker_attr.tracked_tracker_thres =
            g_fr_module[handle]->fr_detect_attr->tracklet.tracked_tracker_thres;

        attr->tracker_attr.unactivated_tracker_thres =
            g_fr_module[handle]->fr_detect_attr->tracklet.unactivated_tracker_thres;

        attr->tracker_attr.track_age_thres = g_fr_module[handle]->fr_detect_attr->tracklet.track_age_thres;
    }
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_fr_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
                                        const xmedia_svp_input_image *input_img_big, xmedia_svp_fr_result_info *result)
{
    xmedia_s32 ret;
#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if ((input_img_small == XMEDIA_NULL) || (result == XMEDIA_NULL) || (input_img_big == XMEDIA_NULL) ||
        (input_img_small->frame == XMEDIA_NULL) || (input_img_big->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, small=%p, big=%p, result=%p\n",
                                  handle, input_img_small, input_img_big, result);
        return XMEDIA_FAILURE;
    }
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_FR_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_fr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    memset(result, 0, sizeof(xmedia_svp_fr_result_info));
#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_fr_process(g_fr_module[handle], input_img_small, input_img_big, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp process error. handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_fr_info.cur_time = cur_time;
    xmedia_u64 u64TimeUseMs = (end.tv_sec - begin.tv_sec) * 1000 \
                      + (end.tv_usec - begin.tv_usec) / 1000;
    g_fr_module[handle]->fr_detect_attr->cost_time = u64TimeUseMs;
    (xmedia_void)fr_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_fr_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_lpr_create(xmedia_s32 *handle, const xmedia_svp_lpr_model *model)
{
    xmedia_s32 ret;
    xmedia_u32 lpr_index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr sdk not init !\n");
        return XMEDIA_FAILURE;
    }

    if (handle ==  XMEDIA_NULL|| model == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }

    if (model->model_num != XMEDIA_SVP_LPR_ROAD_MODEL_NUM &&
        model->model_num != XMEDIA_SVP_LPR_GATE_MODEL_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model num is error !\n");
        return XMEDIA_FAILURE;
    }

    if (model->model_type != XMEDIA_SVP_MODEL_FILE && model->model_type != XMEDIA_SVP_MODEL_MEM) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model_type is error !\n");
        return XMEDIA_FAILURE;
    }

    if (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP &&
        model->format != XMEDIA_SVP_INPUTDATA_FORMAT_RGB888) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model format is error !\n");
        return XMEDIA_FAILURE;
    }

    for (xmedia_u8 i = 0; i < model->model_num; i++) {
        if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
            check_file_exist(model->model_info[i].file.pathname) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "lpr create failed !\n");
            return XMEDIA_FAILURE;
        }
    }
    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (lpr_index = 0; lpr_index < XMEDIA_SVP_MAX_LPR_GROUP_NUM; lpr_index++) {
        if (g_lpr_module[lpr_index] == XMEDIA_NULL) {
            break;
        }
    }
    if (lpr_index >= XMEDIA_SVP_MAX_LPR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr_index=%u, not support\n", lpr_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = lpr_module_init(&g_lpr_module[lpr_index], model);
    if (ret != XMEDIA_SUCCESS) {
        g_lpr_module[lpr_index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "lpr module_init failed! handle :%d \n",lpr_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    *handle = lpr_index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_lpr_info.handle_num++;
    g_svp_dbg_lpr_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)lpr_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_lpr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_lpr_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_LPR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_lpr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "aisdk handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = lpr_module_uninit(g_lpr_module[handle]);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr module_uninit failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_lpr_module[handle] = XMEDIA_NULL;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_lpr_info.handle_num--;
    g_svp_dbg_lpr_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)lpr_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_lpr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_lpr_set_attr(xmedia_s32 handle, const xmedia_svp_lpr_attr *lpr_attr)
{
    detect_param* param;
    (xmedia_void)param;
    xmedia_s32 ret;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_LPR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (lpr_attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null tracker_attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_lpr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    ret = lpr_module_set_attr(g_lpr_module[handle], lpr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr_module_set_attr failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    g_lpr_proc_info[handle] = *lpr_attr;
    (xmedia_void)lpr_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_lpr_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_lpr_get_attr(xmedia_s32 handle, xmedia_svp_lpr_attr *lpr_attr)
{
    xmedia_s32 ret;

    if (lpr_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr_attr null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_LPR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_lpr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(lpr_attr, 0x00, sizeof(xmedia_svp_lpr_attr));

    ret = lpr_module_get_attr(g_lpr_module[handle], lpr_attr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr_module_get_attr failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}


xmedia_s32 xmedia_svp_lpr_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
                             const xmedia_svp_input_image *input_img_big, xmedia_svp_lpr_result_info *result)
{
    xmedia_s32 ret;
#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if (input_img_small == XMEDIA_NULL || result == XMEDIA_NULL || input_img_big == XMEDIA_NULL ||
        input_img_small->frame == XMEDIA_NULL || input_img_big->frame == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, small=%p, big=%p, result=%p\n",
                                  handle, input_img_small, input_img_big, result);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_LPR_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_lpr_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    memset(result, 0, sizeof(xmedia_svp_lpr_result_info));

#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_lpr_process(g_lpr_module[handle], input_img_big->frame, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "ai process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_lpr_info.cur_time = cur_time;
    (xmedia_void)lpr_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_lpr_info);
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_vehicle_create(xmedia_s32 *handle, const xmedia_svp_vehicle_model *model)
{
    xmedia_s32 ret;
    xmedia_u32 vehicle_index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle sdk not init !\n");
        return XMEDIA_FAILURE;
    }

    if (handle ==  XMEDIA_NULL|| model == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }

    if (model->model_num != XMEDIA_SVP_VEHICLE_MODEL_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model num is error !\n");
        return XMEDIA_FAILURE;
    }

    if (model->model_type != XMEDIA_SVP_MODEL_FILE && model->model_type != XMEDIA_SVP_MODEL_MEM) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model_type is error !\n");
        return XMEDIA_FAILURE;
    }

    if (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP &&
        model->format != XMEDIA_SVP_INPUTDATA_FORMAT_RGB888) {
        SVP_TRACE(MODULE_DBG_ERR, "lpr model format is error !\n");
        return XMEDIA_FAILURE;
    }

    for (xmedia_u8 i = 0; i < model->model_num; i++) {
        if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
            check_file_exist(model->model_info[i].file.pathname) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "vehicle create failed !\n");
            return XMEDIA_FAILURE;
        }
    }
    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (vehicle_index = 0; vehicle_index < XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM; vehicle_index++) {
        if (g_vehicle_module[vehicle_index] == XMEDIA_NULL) {
            break;
        }
    }
    if (vehicle_index >= XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle_index=%u, not support\n", vehicle_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = vehicle_module_init(&g_vehicle_module[vehicle_index], model);
    if (ret != XMEDIA_SUCCESS) {
        g_vehicle_module[vehicle_index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "vehicle module_init failed! handle :%d \n",vehicle_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    *handle = vehicle_index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_vehicle_info.handle_num++;
    g_svp_dbg_vehicle_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)vehicle_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_vehicle_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_vehicle_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_vehicle_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "aisdk handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = vehicle_module_uninit(g_vehicle_module[handle]);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle module_uninit failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_vehicle_module[handle] = XMEDIA_NULL;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_vehicle_info.handle_num--;
    g_svp_dbg_vehicle_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)vehicle_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_vehicle_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_vehicle_set_attr(xmedia_s32 handle, const xmedia_svp_vehicle_attr *vehicle_attr)
{
    detect_param* param;
    (xmedia_void)param;
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (vehicle_attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null tracker_attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_vehicle_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = vehicle_module_set_attr(g_vehicle_module[handle], vehicle_attr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle_module_set_attr failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
#ifdef DEBUG_PROC_INFO
    g_vehicle_proc_info[handle] = *vehicle_attr;
    (xmedia_void)vehicle_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_vehicle_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_vehicle_get_attr(xmedia_s32 handle, xmedia_svp_vehicle_attr *vehicle_attr)
{
    xmedia_s32 ret;

    if (vehicle_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle_attr null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_vehicle_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(vehicle_attr, 0x00, sizeof(xmedia_svp_vehicle_attr));

    ret = vehicle_module_get_attr(g_vehicle_module[handle], vehicle_attr);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "vehicle_module_get_attr failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_vehicle_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_vehicle_result_info *result)
{
    xmedia_s32 ret;
#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if (input_img_small == XMEDIA_NULL || result == XMEDIA_NULL || input_img_big == XMEDIA_NULL ||
        input_img_small->frame == XMEDIA_NULL || input_img_big->frame == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, small=%p, big=%p, result=%p\n",
                                  handle, input_img_small, input_img_big, result);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_VEHICLE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_vehicle_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    memset(result, 0, sizeof(xmedia_svp_vehicle_result_info));

#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_vehicle_process(g_vehicle_module[handle], input_img_big->frame, result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "ai process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_vehicle_info.cur_time = cur_time;;
    (xmedia_void)vehicle_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_vehicle_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_gesture_create(xmedia_s32 *handle, const xmedia_svp_gesture_model *model)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 gesture_index;

    if (check_npu_init_flag() <= 0) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture sdk not init !\n");
        return XMEDIA_FAILURE;
    }

    if (handle ==  XMEDIA_NULL|| model == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }

    if (model->model_num != XMEDIA_SVP_GESTURE_MODEL_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture model num is error !\n");
        return XMEDIA_FAILURE;
    }

    if (model->model_type != XMEDIA_SVP_MODEL_FILE && model->model_type != XMEDIA_SVP_MODEL_MEM) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture model_type is error !\n");
        return XMEDIA_FAILURE;
    }

    for (xmedia_u8 i = 0; i < model->model_num; i++) {
        if (model->model_type == XMEDIA_SVP_MODEL_FILE &&
            check_file_exist(model->model_info[i].file.pathname) != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "gesture create failed !\n");
            return XMEDIA_FAILURE;
        }
    }
    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (gesture_index = 0; gesture_index < XMEDIA_SVP_MAX_GESTURE_GROUP_NUM; gesture_index++) {
        if (g_gesture_module[gesture_index] == XMEDIA_NULL) {
            break;
        }
    }
    if (gesture_index >= XMEDIA_SVP_MAX_GESTURE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture_index=%u, not support\n", gesture_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    g_gesture_module[gesture_index] = (xmedia_svp_gesture_module *)calloc(1, sizeof(xmedia_svp_gesture_module));
    if (g_gesture_module[gesture_index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "module calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = gesture_module_init(g_gesture_module[gesture_index], model);
    if (ret != XMEDIA_SUCCESS) {
        free(g_gesture_module[gesture_index]);
        g_gesture_module[gesture_index] = XMEDIA_NULL;
        SVP_TRACE(MODULE_DBG_ERR, "gesture module_init failed! handle :%d \n",gesture_index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    *handle = gesture_index;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_gesture_info.handle_num++;
    g_svp_dbg_gesture_info.handle_flag[*handle] = XMEDIA_TRUE;
    (xmedia_void)gesture_proc_update_info(XMEDIA_TRUE, *handle, &g_svp_dbg_gesture_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_gesture_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GESTURE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_gesture_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "aisdk handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = gesture_module_uninit(g_gesture_module[handle]);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture module_uninit failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    free(g_gesture_module[handle]);
    g_gesture_module[handle] = XMEDIA_NULL;
#ifdef DEBUG_PROC_INFO
    g_svp_dbg_gesture_info.handle_num--;
    g_svp_dbg_gesture_info.handle_flag[handle] = XMEDIA_FALSE;
    (xmedia_void)gesture_proc_unupdate_info(XMEDIA_TRUE, handle, &g_svp_dbg_gesture_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_gesture_set_attr(xmedia_s32 handle, const xmedia_svp_gesture_attr *gesture_attr)
{
    detect_param* param;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GESTURE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (gesture_attr == NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null tracker_attr ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_gesture_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    param = g_gesture_module[handle]->gesture_detect_attr;

    g_gesture_module[handle]->debug_enable = gesture_attr->gesture_debug_enable;
    param->tracklet.enable = gesture_attr->tracker_attr.enable;

    // 设置IOU/检测阈值，配置范围(0,1)
    if (gesture_attr->detect_attr.detect_threshold <= 1 && gesture_attr->detect_attr.detect_threshold >= 0) {
        param->attr.detect_threshold =  gesture_attr->detect_attr.detect_threshold;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "detect threshold abnormal:%2f,Use default!\n",
            gesture_attr->detect_attr.detect_threshold);
    }

    if (gesture_attr->detect_attr.iou_threshold <= 1 && gesture_attr->detect_attr.iou_threshold >= 0) {
        param->attr.iou_threshold = gesture_attr->detect_attr.iou_threshold;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "detect threshold abnormal:%2f,Use default!\n",
            gesture_attr->detect_attr.iou_threshold);
    }

    // 设置最大检测目标，配置范围[1,10]
    if (gesture_attr->detect_attr.max_target_num <= XMEDIA_SVP_MAX_TARGET_NUM &&
        gesture_attr->detect_attr.max_target_num >= 1) {
         param->attr.max_target_num = gesture_attr->detect_attr.max_target_num;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "max_target_num abnormal:%d,Use default!\n",
            gesture_attr->detect_attr.max_target_num);
    }
    if (gesture_attr->detect_attr.classifier_threshold >= 0 &&
        gesture_attr->detect_attr.classifier_threshold <= 1) {
        param->attr.classifier_threshold = gesture_attr->detect_attr.classifier_threshold;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "classifier_thres abnormal:%f,Use default!\n",
            gesture_attr->detect_attr.classifier_threshold);
    }

    if (gesture_attr->tracker_attr.enable == XMEDIA_FALSE) {
        SVP_TRACE(MODULE_DBG_INFO, "gesture_tracker is closed\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_SUCCESS;
    }

    if ((gesture_attr->tracker_attr.high_score_thres >= 0) && (gesture_attr->tracker_attr.high_score_thres <= 1)) {
        param->tracklet.high_score_thres = gesture_attr->tracker_attr.high_score_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set high_score_thres failed, use default value\n");
    }

    if ((gesture_attr->tracker_attr.activated_tracker_thres >= 0) &&
        (gesture_attr->tracker_attr.activated_tracker_thres <= 1)) {
        param->tracklet.activated_tracker_thres = gesture_attr->tracker_attr.activated_tracker_thres;
     } else {
        SVP_TRACE(MODULE_DBG_ERR, "set activated_tracker_thres failed, use default value\n");
    }

    if ((gesture_attr->tracker_attr.tracked_tracker_thres >= 0) &&
        (gesture_attr->tracker_attr.tracked_tracker_thres <= 1)) {
        param->tracklet.tracked_tracker_thres = gesture_attr->tracker_attr.tracked_tracker_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set tracked_tracker_thres failed, use default value\n");
    }

    if ((gesture_attr->tracker_attr.unactivated_tracker_thres >= 0) &&
        (gesture_attr->tracker_attr.unactivated_tracker_thres <= 1)) {
        param->tracklet.unactivated_tracker_thres = gesture_attr->tracker_attr.unactivated_tracker_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set unactivated_tracker_thres failed, use default value\n");
    }

    if (gesture_attr->tracker_attr.track_age_thres >= 1) {
        param->tracklet.track_age_thres = gesture_attr->tracker_attr.track_age_thres;
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "set track_age_thres failed, use default value\n");
    }
#ifdef DEBUG_PROC_INFO
    (xmedia_void)gesture_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_gesture_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_gesture_get_attr(xmedia_s32 handle, xmedia_svp_gesture_attr *gesture_attr)
{
    if (gesture_attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "gesture_attr null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GESTURE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_gesture_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get attr error, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    memset(gesture_attr, 0x00, sizeof(xmedia_svp_gesture_attr));

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_gesture_process(xmedia_s32 handle, const xmedia_svp_input_image *input_img_small,
    const xmedia_svp_input_image *input_img_big, xmedia_svp_gesture_result_info *result,
    xmedia_svp_detect_result_info *tracker_result)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

#ifdef DEBUG_PROC_INFO
    struct timeval begin;
    struct timeval end;
    xmedia_u64 cur_time;
#endif

    if (input_img_small == XMEDIA_NULL || result == XMEDIA_NULL || input_img_big == XMEDIA_NULL ||
        input_img_small->frame == XMEDIA_NULL || input_img_big->frame == XMEDIA_NULL || tracker_result == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, small=%p, big=%p, result=%p\n",
                                  handle, input_img_small, input_img_big, result);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GESTURE_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_gesture_module[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "process error. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    memset(result, 0, sizeof(xmedia_svp_gesture_result_info));
#ifdef DEBUG_PROC_INFO
    gettimeofday(&begin, XMEDIA_NULL);
#endif

    ret = svp_gesture_process(g_gesture_module[handle], input_img_small, input_img_big, result, tracker_result);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp_gesture_process error. handle :%d \n",handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

#ifdef DEBUG_PROC_INFO
    gettimeofday(&end, XMEDIA_NULL);
    cur_time = (end.tv_sec * 1000000LLU + end.tv_usec);
    g_svp_dbg_gesture_info.cur_time = cur_time;
    xmedia_u64 u64TimeUseMs = (end.tv_sec - begin.tv_sec) * 1000 \
                      + (end.tv_usec - begin.tv_usec) / 1000;
    g_gesture_module[handle]->gesture_detect_attr->cost_time = u64TimeUseMs;
    (xmedia_void)gesture_proc_update_info(XMEDIA_FALSE, handle, &g_svp_dbg_gesture_info);
#endif

    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_passenger_flow_statistics_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_pass_flow_stat_input_info *input_info, xmedia_svp_pass_flow_stat_output_info *output_info)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if ((svp_src_img == XMEDIA_NULL) || (input_info == XMEDIA_NULL) ||
        (output_info == XMEDIA_NULL) || (svp_src_img->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "the pointer cannot be NULL!\n");
        return XMEDIA_FAILURE;
    }

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    if (input_info->svp_cloud_flag == XMEDIA_FALSE){
        //非云化的处理函数
        ret = xmedia_process_frame_svp_pass_flow_stat(handle, svp_src_img, input_info, output_info);
    }else{
        //云化的处理函数
        ret = xmedia_process_frame_svp_pass_flow_stat_cloud(handle, svp_src_img, input_info, output_info);
    }
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "svp process error. handle :%d \n",handle);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_off_duty_detect_process(xmedia_s32 handle, xmedia_svp_input_image *svp_src_img,
    xmedia_svp_off_duty_input_info *input_info, xmedia_svp_off_duty_output_info *output_info)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if ((svp_src_img == XMEDIA_NULL)|| (input_info == XMEDIA_NULL) ||
        (output_info == XMEDIA_NULL) || (svp_src_img->frame == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "the pointer cannot be NULL!\n");
        return XMEDIA_FAILURE;
    }

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    //处理函数
    ret = xmedia_process_off_duty_detect(handle, svp_src_img, input_info, output_info);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "off_duty_detect process error. handle :%d \n",handle);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

// 周界检测面向客户的接口
xmedia_s32 xmedia_svp_boundary_detect_process(xmedia_svp_handle_info* handle_info,
    xmedia_svp_input_image *svp_src_img, xmedia_svp_boundary_input_info *input_info, xmedia_svp_boundary_output_info *output_info)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    if ((handle_info == XMEDIA_NULL) || (svp_src_img == XMEDIA_NULL) || (svp_src_img->frame == XMEDIA_NULL) ||
        (input_info == XMEDIA_NULL) || (output_info == XMEDIA_NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "the pointer cannot be NULL!\n");
        return XMEDIA_FAILURE;
    }

    // 合法性检查 判断要检测的目标类型
    ret = xmedia_check_boundary_information(handle_info, input_info, g_svp_module);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_check_boundary_information failed\n");
        return XMEDIA_FAILURE;
    }
    //处理函数
    ret = xmedia_process_frame_svp_boundary(handle_info, *svp_src_img, input_info,output_info);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_process_frame_svp_boundary failed\n");
        return XMEDIA_FAILURE;
    }

    //成功
    return XMEDIA_SUCCESS;
}


xmedia_s32 xmedia_svp_deepsort_create(xmedia_s32 *handle, xmedia_svp_modules *model)
{
    xmedia_s32 ret;
    xmedia_u32 index;

    if (handle ==  XMEDIA_NULL|| model == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get ptr is null,handle=%p \n", handle);
        return XMEDIA_FAILURE;
    }
    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (index = 0; index < XMEDIA_SVP_MAX_GROUP_NUM; index++) {
        if (g_deepsort_context[index] == XMEDIA_NULL) {
            break;
        }
    }
    if (index >= XMEDIA_SVP_MAX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "index=%u, full! \n", index);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_deepsort_context[index] = (xmedia_svp_deepsort_context *)calloc(1, sizeof(xmedia_svp_deepsort_context));
    if (g_deepsort_context[index] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort context calloc failed !\n");
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = deepsort_init(g_deepsort_context[index], model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort init failed %#x!\n", ret);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    *handle = index;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_deepsort_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret;

    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_deepsort_context[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "aisdk handle: %d can't find or model not unload \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = deepsort_deinit(g_deepsort_context[handle]);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort uninit failed %#x!\n", ret);
    }

    free(g_deepsort_context[handle]);
    g_deepsort_context[handle] = XMEDIA_NULL;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_deepsort_run(xmedia_s32 handle, xmedia_svp_detect_result_info *targets, const xmedia_svp_input_image *input_img)
{
    xmedia_s32 ret;

    if (input_img == XMEDIA_NULL || targets == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d, input_img=%p, targets =%p\n",
                  handle, input_img, targets);
        return XMEDIA_FAILURE;
    }
    if (handle < 0 || handle >= XMEDIA_SVP_MAX_GROUP_NUM) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, invalid! \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_deepsort_context[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_deepsort_run failed!. handle=%d, invalid!\n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    ret = deepsort_run(g_deepsort_context[handle], targets, input_img);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "deepsort run failed! handle :%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_set_deepsort(xmedia_s32 handle, const xmedia_svp_deepsort_attr *attr)
{

    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "get null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    if (g_deepsort_context[handle] == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "handle invalid, handle=%d \n", handle);
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_FAILURE;
    }

    g_deepsort_context[handle]->deepsort_attr.enable = attr->enable;
    if (attr->enable == XMEDIA_FALSE) {
        pthread_mutex_unlock(get_svp_mutex_hdl());
        return XMEDIA_SUCCESS;
    }
    if ((attr->max_feature_distance <= 0) || (attr->max_feature_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        g_deepsort_context[handle]->deepsort_attr.max_feature_distance = attr->max_feature_distance;
    }
    if ((attr->min_feature_distance <= 0) || (attr->min_feature_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        g_deepsort_context[handle]->deepsort_attr.min_feature_distance = attr->min_feature_distance;
    }
    if ((attr->max_iou_distance <= 0) || (attr->max_iou_distance >= 1)) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        g_deepsort_context[handle]->deepsort_attr.max_iou_distance = attr->max_iou_distance;
    }
    if (attr->iou2feature < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        g_deepsort_context[handle]->deepsort_attr.iou2feature = attr->iou2feature;
    }
    if (attr->max_age < 1) {
        SVP_TRACE(MODULE_DBG_ERR, "threshold abnormal,Use default!\n");
    } else {
        g_deepsort_context[handle]->deepsort_attr.max_age = attr->max_age;
    }

#ifdef DEBUG_PROC_INFO
    //svp_write_proc();
#endif
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_deepsort(xmedia_s32 handle, xmedia_svp_deepsort_attr *attr)
{
    if ((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM)) {
        SVP_TRACE(MODULE_DBG_ERR, "handle=%d, not support\n", handle);
        return XMEDIA_FAILURE;
    }
    if (attr == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "param null ptr, handle=%d \n", handle);
        return XMEDIA_FAILURE;
    }

    pthread_mutex_lock(get_svp_mutex_hdl());
    *attr = g_deepsort_context[handle]->deepsort_attr;
    pthread_mutex_unlock(get_svp_mutex_hdl());

    return XMEDIA_SUCCESS;
}

xmedia_s32 xmedia_svp_get_version(xmedia_char *version, const xmedia_s32 len)
{
    if (version == XMEDIA_NULL) {
        SVP_TRACE(MODULE_DBG_ERR, "version is null\n");
        return XMEDIA_FAILURE;
    }
    if (snprintf(version, len, "%s", XMEDIA_SVP_VERSION_INFO) < 0) {
        SVP_TRACE(MODULE_DBG_ERR, "get version error\n");
        return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}
