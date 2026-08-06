/*
 * @Author: weipeng weipeng@awarevision.cn
 * @Date: 2026-06-04 10:26:15
 * @LastEditors: weipeng weipeng@awarevision.cn
 * @LastEditTime: 2026-06-04 15:46:55
 * @FilePath: /wp/work/0604/gk1221/XMIPCLinuxV100R003C00SPC030/source/gmp/usr/svp/src/ai_isp/ai_isp_task.c
 * @Description: AI ISP 图像增强任务实现
 */
#include "ai_isp_task.h"
#include <stdlib.h>
#include <string.h>


xmedia_s32 ai_isp_init(xmedia_void *context, const xmedia_svp_task_cfg cfg) {
    SVP_TRACE(MODULE_DBG_ERR, "ai_isp_init----------------------------------------\n");
    xmedia_svp_ai_isp_context *ai_isp_context = (xmedia_svp_ai_isp_context*)context;
    if (!ai_isp_context) {
        SVP_TRACE(MODULE_DBG_ERR, "ai_isp_init: context is NULL\n");
        return XMEDIA_FAILURE;
    }

    // 直接调用底层 NPU 模型加载接口
    xmedia_s32 ret = npu_load_model(&cfg.modules[0], &ai_isp_context->npu_model);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "npu_load_model failed, ret=%d\n", ret);
        return XMEDIA_FAILURE;
    }

    // 增加引用计数（如果模型支持）
    if (ai_isp_context->npu_model.user_count) {
        *(ai_isp_context->npu_model.user_count) += 1;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ai_isp_uninit(xmedia_void *context) {
    SVP_TRACE(MODULE_DBG_ERR, "ai_isp_uninit----------------------------------------\n");
    xmedia_svp_ai_isp_context *ai_isp_context = (xmedia_svp_ai_isp_context*)context;
    if (!ai_isp_context) {
        return XMEDIA_SUCCESS;
    }

    // 减少引用计数，当计数为 1 时卸载模型
    if (ai_isp_context->npu_model.user_count) {
        if (*(ai_isp_context->npu_model.user_count) == 1) {
            npu_unload_model(&ai_isp_context->npu_model);
        } else {
            (*(ai_isp_context->npu_model.user_count))--;
        }
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 ai_isp_set_attr(xmedia_void *context, const xmedia_svp_ai_isp_attr *attr) {
    // 图像增强模型暂不需要设置属性，直接返回成功
    (void)context;
    (void)attr;
    SVP_TRACE(MODULE_DBG_ERR, "ai_isp_set_attr----------------------------------------\n");
    return XMEDIA_SUCCESS;
}

xmedia_s32 ai_isp_get_attr(xmedia_void *context, xmedia_svp_ai_isp_attr *attr) {
    // 图像增强模型暂不需要获取属性，直接返回成功
    (void)context;
    SVP_TRACE(MODULE_DBG_ERR, "ai_isp_get_attr----------------------------------------\n");
    if (attr) {
        attr->is_exist = XMEDIA_FALSE;
        attr->target_num = 0;
        memset(&attr->result, 0, sizeof(attr->result));
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 ai_isp_process(xmedia_void *context, const xmedia_svp_task_input *input,
                          xmedia_svp_ai_isp_attr *output) {
    xmedia_svp_ai_isp_context *ai_isp_context = (xmedia_svp_ai_isp_context*)context;
    SVP_TRACE(MODULE_DBG_ERR, "ai_isp_process----------------------------------------\n");
    if (!ai_isp_context || !input || !output) {
        SVP_TRACE(MODULE_DBG_ERR, "ai_isp_process: invalid param\n");
        return XMEDIA_FAILURE;
    }

    // 获取输入帧（第一个帧）
    xmedia_video_frame_info *frame = &input->frame[0];
    if (!frame) {
        SVP_TRACE(MODULE_DBG_ERR, "ai_isp_process: input frame is NULL\n");
        return XMEDIA_FAILURE;
    }

    // TODO: 根据实际模型要求，可能需要将 YUV 数据转换为模型需要的格式（如 RGB）
    // 并拷贝到 NPU 输入缓冲区。
    // 这里暂时只做占位，实际需要调用 npu_run_model 并处理输出。

    // 示例：调用 NPU 推理（需要根据模型输入输出具体实现）
    // xmedia_s32 ret = npu_run_model(&ai_isp_context->npu_model, input_buffer_phy_addr);
    // if (ret != XMEDIA_SUCCESS) {
    //     SVP_TRACE(MODULE_DBG_ERR, "npu_run_model failed\n");
    //     return XMEDIA_FAILURE;
    // }
    // 获取输出并写回 frame->addr 指向的内存。

    // 暂时标记处理成功（实际未做任何处理，帧不变）
    output->is_exist = XMEDIA_TRUE;
    output->target_num = 0;
    memset(&output->result, 0, sizeof(output->result));

    return XMEDIA_SUCCESS;
}
