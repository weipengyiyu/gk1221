#ifndef __SVP_CORE_H__
#define __SVP_CORE_H__

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "xmedia_cl.h"
#include "xmedia_svp_std.h"
#include "xmedia_sys.h"
#include "xmedia_tde.h"
#include "xmedia_ive.h"
#include <pthread.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SVP_ALIGN_BYTE 16
#define SVP_ALIGN_UP(A, ALIGN) \
    ((((A) % (ALIGN)) == 0) ? (A) : ((A) + (ALIGN) - ((A) % (ALIGN))))

#define XMEDIA_SVP_INIT_LOCK(__LOCK__) pthread_mutex_init(&(__LOCK__), NULL)

#define XMEDIA_SVP_DESTROY_LOCK(__LOCK__) pthread_mutex_destroy(&(__LOCK__))

typedef struct _xmedia_npu_model {
    xmedia_cl_graph graph;
    xmedia_cl_device_id *devices;
    xmedia_cl_context context;
    xmedia_cl_s32 *output_size;
    xmedia_cl_tensor_info_inout output;       // 模型输出相关数据信息
    xmedia_cl_tensor_info_inout input;        // 模型输入相关数据信息
    xmedia_cl_u64 weight_u64phyaddr;
    xmedia_cl_u64 *weight_u64viraddr;
    xmedia_cl_u64 rgb_u64phyaddr;
    xmedia_cl_u64 *rgb_u64viraddr;
    xmedia_s32 *user_count;
    xmedia_cl_u64 output_u64phyaddr;
    xmedia_cl_u64 *output_u64viraddr;
} xmedia_npu_model;

xmedia_s32 npu_init_context();
xmedia_s32 npu_querysize_model_size(xmedia_svp_modules *model, xmedia_u32 *worksize);
xmedia_s32 npu_load_model(const xmedia_svp_modules *model, xmedia_npu_model *xmd_npu_model);
xmedia_s32 npu_run_model(xmedia_npu_model *xmd_npu_model, xmedia_u64 img_src_phy);
xmedia_s32 npu_unload_model(xmedia_npu_model *xmd_npu_model);
xmedia_s32 npu_release_context();
extern xmedia_s32 check_chip_otp();
xmedia_s32 check_npu_init_flag();
pthread_mutex_t* get_svp_mutex_hdl();

#ifdef __cplusplus
}
#endif

#endif
