#include "xmedia_svp.h"
#include "xmedia_npu_common.h"
#include "xmedia_npu.h"
#include "svp_core.h"
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "uav_hover.h"
#include "dms_detect.h"
#include "aov_detect.h"
#include "adas_task.h"
#include "ai_isp_task.h"
//#include "adas_task_enet.h"
#include "rcnn_detect.h"
#include "rcnn_detect_720p.h"

typedef struct {
    xmedia_void *context;
    xmedia_svp_task_type task_type;
    xmedia_bool used;
} xmedia_svp_task_handle;

static xmedia_svp_task_handle g_task_handle[XMEDIA_SVP_MAX_GROUP_NUM] = {0};

xmedia_s32 xmedia_svp_task_create(xmedia_s32 *handle, const xmedia_svp_task_cfg cfg)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 index;
    CHECK_SVP_COND_RETURN_ERROR((handle == XMEDIA_NULL) || (cfg.modules == XMEDIA_NULL),
        "get ptr is null,handle=%p modules=%p\n", handle, cfg.modules);
    CHECK_SVP_COND_RETURN_ERROR(check_npu_init_flag() <= 0,"svp not init !\n");
    *handle = -1;
    pthread_mutex_lock(get_svp_mutex_hdl());
    for (index = 0; index < XMEDIA_SVP_MAX_GROUP_NUM; index++) {
        if (g_task_handle[index].used == XMEDIA_FALSE) {
            break;
        }
    }
    CHECK_SVP_COND_GOTO_ERROR(index >= XMEDIA_SVP_MAX_GROUP_NUM, EXIT1,
        "index=%u, max num  support XMEDIA_SVP_MAX_GROUP_NUM \n", index);

    printf("---tyz xmedia_svp_task_create task_type[%u] index=%u\n", cfg.task_type, index);    
    switch (cfg.task_type) {
        case XMEDIA_SVP_TASK_TYPE_UAV:
            g_task_handle[index].context =
                (xmedia_svp_uav_context *)calloc(1, sizeof(xmedia_svp_uav_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = uav_hover_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_DMS:
            g_task_handle[index].context =
                (xmedia_svp_dms_context *)calloc(1, sizeof(xmedia_svp_dms_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = detect_dms_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_AOV:
            g_task_handle[index].context =
                (xmedia_svp_aov_context *)calloc(1, sizeof(xmedia_svp_aov_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = aov_detect_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_ADAS:
            g_task_handle[index].context =
                (xmedia_svp_adas_context *)calloc(1, sizeof(xmedia_svp_adas_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = adas_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_AI_ISP:
            g_task_handle[index].context =
                (xmedia_svp_ai_isp_context *)calloc(1, sizeof(xmedia_svp_ai_isp_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = ai_isp_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN:
            g_task_handle[index].context =
                (xmedia_svp_rcnn_context *)calloc(1, sizeof(xmedia_svp_rcnn_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = rcnn_detect_init(g_task_handle[index].context, cfg);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN_720P:
            g_task_handle[index].context =
                (xmedia_svp_rcnn_720p_context *)calloc(1, sizeof(xmedia_svp_rcnn_720p_context));
            CHECK_CALLOC_GOTO_ERROR(g_task_handle[index].context, EXIT1);
            ret = rcnn_detect_720p_init(g_task_handle[index].context, cfg);
            break;
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get task_type[%u] not support\n", cfg.task_type);
            goto EXIT1;
    }
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT0, "task_type[%u] init failed!!!\n", cfg.task_type);

    *handle = index;
    g_task_handle[index].used = XMEDIA_TRUE;
    g_task_handle[index].task_type = cfg.task_type;

    pthread_mutex_unlock(get_svp_mutex_hdl());
    return ret;

EXIT0:
    CFREE(g_task_handle[index].context);
EXIT1:
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return XMEDIA_FAILURE;
}

xmedia_s32 xmedia_svp_task_set_attr(xmedia_s32 handle, const xmedia_void *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    CHECK_SVP_COND_RETURN_ERROR((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM),
        "handle=%d, not support\n", handle);
    CHECK_SVP_COND_RETURN_ERROR(task_attr == XMEDIA_NULL, "set task_attr is null\n");

    pthread_mutex_lock(get_svp_mutex_hdl());
    CHECK_SVP_COND_GOTO_ERROR(g_task_handle[handle].used == XMEDIA_FALSE, EXIT,
        "g_task_handle[%d] is not used\n", handle);

    switch (g_task_handle[handle].task_type) {
        case XMEDIA_SVP_TASK_TYPE_UAV:
            xmedia_svp_uav_attr *uav_attr = (xmedia_svp_uav_attr *)task_attr;
            ret = uav_hover_set_attr(g_task_handle[handle].context, uav_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_DMS:
            xmedia_svp_dms_attr *dms_attr = (xmedia_svp_dms_attr *)task_attr;
            ret = detect_dms_set_attr(g_task_handle[handle].context, dms_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_AOV:
            xmedia_svp_aov_attr *aov_attr = (xmedia_svp_aov_attr *)task_attr;
            ret = aov_detect_set_attr(g_task_handle[handle].context, aov_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_ADAS:
            xmedia_svp_adas_attr *adas_attr = (xmedia_svp_adas_attr *)task_attr;
            ret = adas_set_attr(g_task_handle[handle].context, adas_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_AI_ISP:
            xmedia_svp_ai_isp_attr *ai_isp_attr = (xmedia_svp_ai_isp_attr *)task_attr;
            ret = ai_isp_set_attr(g_task_handle[handle].context, ai_isp_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN:
            xmedia_svp_rcnn_attr *rcnn_attr = (xmedia_svp_rcnn_attr *)task_attr;
            ret = rcnn_detect_set_attr(g_task_handle[handle].context, rcnn_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN_720P:
            xmedia_svp_rcnn_attr *rcnn_720p_attr = (xmedia_svp_rcnn_attr *)task_attr;
            ret = rcnn_detect_720p_set_attr(g_task_handle[handle].context, rcnn_720p_attr);
            break;
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get task_type[%u] not support\n", g_task_handle[handle].task_type);
            goto EXIT;
    }
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT,
        "task_type[%u] set_attr failed!!!\n", g_task_handle[handle].task_type);

    pthread_mutex_unlock(get_svp_mutex_hdl());
    return ret;

EXIT:
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return XMEDIA_FAILURE;
}

xmedia_s32 xmedia_svp_task_get_attr(xmedia_s32 handle, xmedia_void *task_attr)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    CHECK_SVP_COND_RETURN_ERROR((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM),
        "handle=%d, not support\n", handle);
    CHECK_SVP_COND_RETURN_ERROR(task_attr == XMEDIA_NULL, "get task_attr is null\n");

    pthread_mutex_lock(get_svp_mutex_hdl());
    CHECK_SVP_COND_GOTO_ERROR(g_task_handle[handle].used == XMEDIA_FALSE, EXIT,
        "g_task_handle[%d] is not used\n", handle);

    switch (g_task_handle[handle].task_type) {
        case XMEDIA_SVP_TASK_TYPE_UAV:
            xmedia_svp_uav_attr *uav_attr = (xmedia_svp_uav_attr *)task_attr;
            ret = uav_hover_get_attr(g_task_handle[handle].context, uav_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_DMS:
            xmedia_svp_dms_attr *dms_attr = (xmedia_svp_dms_attr *)task_attr;
            ret = detect_dms_get_attr(g_task_handle[handle].context, dms_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_AOV:
            xmedia_svp_aov_attr *aov_attr = (xmedia_svp_aov_attr *)task_attr;
            ret = aov_detect_get_attr(g_task_handle[handle].context, aov_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_ADAS:
            xmedia_svp_adas_attr *adas_attr = (xmedia_svp_adas_attr *)task_attr;
            ret = adas_get_attr(g_task_handle[handle].context, adas_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_AI_ISP:
            xmedia_svp_ai_isp_attr *ai_isp_attr = (xmedia_svp_ai_isp_attr *)task_attr;
            ret = ai_isp_get_attr(g_task_handle[handle].context, ai_isp_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN:
            xmedia_svp_rcnn_attr *rcnn_attr = (xmedia_svp_rcnn_attr *)task_attr;
            ret = rcnn_detect_get_attr(g_task_handle[handle].context, rcnn_attr);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN_720P:
            xmedia_svp_rcnn_attr *rcnn_720p_attr = (xmedia_svp_rcnn_attr *)task_attr;
            ret = rcnn_detect_720p_get_attr(g_task_handle[handle].context, rcnn_720p_attr);
            break;
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get task_type[%u] not support\n", g_task_handle[handle].task_type);
            goto EXIT;
    }
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT,
        "task_type[%u] get_attr failed!!!\n", g_task_handle[handle].task_type);

    pthread_mutex_unlock(get_svp_mutex_hdl());
    return ret;

EXIT:
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return XMEDIA_FAILURE;
}

xmedia_s32 xmedia_svp_task_process(xmedia_s32 handle, const xmedia_svp_task_input *input,
    xmedia_void *output)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    CHECK_SVP_COND_RETURN_ERROR((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM),
        "handle=%d, not support\n", handle);
    CHECK_SVP_COND_RETURN_ERROR((input == XMEDIA_NULL) || (input->frame == XMEDIA_NULL) || (output == XMEDIA_NULL),
        "param err! input=%p output=%p\n", input, output);

    for (xmedia_u8 i = 0; i < input->frame_num; i++) {
        CHECK_SVP_COND_RETURN_ERROR((input->frame + i) == XMEDIA_NULL, "input_frame[%d] error!", i);
    }
    
    
    pthread_mutex_lock(get_svp_mutex_hdl());
    CHECK_SVP_COND_GOTO_ERROR(g_task_handle[handle].used == XMEDIA_FALSE, EXIT,
        "g_task_handle[%d] is not used\n", handle);

 
    switch (g_task_handle[handle].task_type) {
        case XMEDIA_SVP_TASK_TYPE_UAV:
            xmedia_svp_uav_result *uav_result = (xmedia_svp_uav_result *)output;
            ret = uav_hover_process(g_task_handle[handle].context, input, uav_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_DMS:
            xmedia_svp_dms_result *dms_result = (xmedia_svp_dms_result *)output;
            ret = detect_dms_process(g_task_handle[handle].context, input, dms_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_AOV:
            xmedia_svp_aov_detect_output *aov_result = (xmedia_svp_aov_detect_output *)output;
            ret = aov_detect_process(g_task_handle[handle].context, input, aov_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_ADAS:
            xmedia_svp_adas_result *adas_result = (xmedia_svp_adas_result *)output;
            ret = adas_process(g_task_handle[handle].context, input, adas_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_AI_ISP:
            xmedia_svp_ai_isp_attr *ai_isp_result = (xmedia_svp_ai_isp_attr *)output;
            ret = ai_isp_process(g_task_handle[handle].context, input, ai_isp_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN:
            xmedia_svp_detect_result_info *rcnn_result = (xmedia_svp_detect_result_info *)output;
            ret = rcnn_detect_process(g_task_handle[handle].context, input, rcnn_result);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN_720P:
            xmedia_svp_detect_result_info *rcnn_720p_result = (xmedia_svp_detect_result_info *)output;
            ret = rcnn_detect_720p_process(g_task_handle[handle].context, input, rcnn_720p_result);
            break;
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get task_type[%u] not support\n", g_task_handle[handle].task_type);
            goto EXIT;
    }
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT,
        "task_type[%u] process failed!!!\n", g_task_handle[handle].task_type);

    pthread_mutex_unlock(get_svp_mutex_hdl());
    return ret;

EXIT:
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return XMEDIA_FAILURE;
}

xmedia_s32 xmedia_svp_task_destroy(xmedia_s32 handle)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;

    CHECK_SVP_COND_RETURN_ERROR((handle < 0) || (handle >= XMEDIA_SVP_MAX_GROUP_NUM),
        "handle=%d, not support\n", handle);

    pthread_mutex_lock(get_svp_mutex_hdl());
    CHECK_SVP_COND_GOTO_ERROR(g_task_handle[handle].used == XMEDIA_FALSE, EXIT,
        "g_task_handle[%d] is not used\n", handle);

    switch (g_task_handle[handle].task_type) {
        case XMEDIA_SVP_TASK_TYPE_UAV:
            ret = uav_hover_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_DMS:
            ret = detect_dms_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_AOV:
            ret = aov_detect_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_ADAS:
            ret = adas_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_AI_ISP:
            ret = ai_isp_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN:
            ret = rcnn_detect_uninit(g_task_handle[handle].context);
            break;
        case XMEDIA_SVP_TASK_TYPE_RCNN_720P:
            ret = rcnn_detect_720p_uninit(g_task_handle[handle].context);
            break;
        default:
            SVP_TRACE(MODULE_DBG_ERR, "get task_type[%u] not support\n", g_task_handle[handle].task_type);
            goto EXIT;
    }
    CHECK_SVP_COND_GOTO_ERROR(ret != XMEDIA_SUCCESS, EXIT,
        "task_type[%u] destroy failed!!!\n", g_task_handle[handle].task_type);

    CFREE(g_task_handle[handle].context);
    g_task_handle[handle].used = XMEDIA_FALSE;
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return ret;

EXIT:
    CFREE(g_task_handle[handle].context);
    g_task_handle[handle].used = XMEDIA_FALSE;
    pthread_mutex_unlock(get_svp_mutex_hdl());
    return XMEDIA_FAILURE;
}
