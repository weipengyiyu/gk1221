#include "svp_core.h"
#define INPUT_MODEL_NUM_RGB888  1
#define INPUT_MODEL_NUM_YUV420  2

#define ALIGN_BYTE 16
#define DEFAULT_INOUT_NUM 16
#define ALIGN_FUNC(A, ALIGN) \
    ((((A) % (ALIGN)) == 0) ? (A) : ((A) + (ALIGN) - ((A) % (ALIGN))))

// #define SVP_DEBUG_SAVE_FILE 1
static xmedia_s32 g_npu_context_init_flag = 0;
static pthread_mutex_t g_svp_mutex;
xmedia_cl_device_id* g_devices = NULL;
xmedia_u32 g_num_devices = 0;
static xmedia_cl_context g_context;
static xmedia_u32 max_worksize;
static xmedia_u32 model_num;
static xmedia_u64 u64phyaddr;
static xmedia_u64 *u64viraddr;

pthread_mutex_t* get_svp_mutex_hdl() {
    return &g_svp_mutex;
}

static unsigned int common_get_type_get_bytes(xmedia_cl_data_type dtype)
{
    switch (dtype) {
        case XMEDIA_CL_INT8:
        case XMEDIA_CL_UINT8:
            return 1;
        case XMEDIA_CL_INT16:
        case XMEDIA_CL_UINT16:
        case XMEDIA_CL_FP16:
            return 2;
        case XMEDIA_CL_INT32:
        case XMEDIA_CL_FP32:
            return 4;
        default:
            return 0;
    }
}

static xmedia_s32 malloc_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout, xmedia_u32 num)
{
    inout->tensor = (xmedia_cl_tensor *)malloc(sizeof(xmedia_cl_tensor) * num);
    if (inout->tensor == NULL) {
        SVP_TRACE(MODULE_DBG_NOTICE, " malloc_inout_tensor_mem err,malloc failed!\n");
        return XMEDIA_FAILURE;
    }

    inout->tensor_batch = (xmedia_cl_tensor_batch *)malloc(sizeof(xmedia_cl_tensor_batch) * num);
    if (inout->tensor_batch == NULL) {
        CFREE(inout->tensor);
        SVP_TRACE(MODULE_DBG_NOTICE, " malloc_inout_tensor_batch_mem err,malloc failed!\n");
        return XMEDIA_FAILURE;
    }

    inout->current_batch = (xmedia_cl_u32 *)malloc(sizeof(xmedia_cl_u32) * num);
    if (inout->current_batch == NULL) {
        CFREE(inout->tensor);
        CFREE(inout->tensor_batch);
        SVP_TRACE(MODULE_DBG_NOTICE, " malloc_inout_current_batch_mem err,malloc failed!\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static void free_inout_tensor_mem(xmedia_cl_tensor_info_inout *inout)
{
    if (inout != NULL) {
        CFREE(inout->tensor);
        CFREE(inout->tensor_batch);
        CFREE(inout->current_batch);
    }
}

xmedia_s32 npu_init_context()
{
    xmedia_s32 ret;
    xmedia_s32 err_code;
    xmedia_u32 num_devices = 0;

    if (g_npu_context_init_flag > 0) {
        SVP_TRACE(MODULE_DBG_ERR, "warning : context only need init once \n");
        g_npu_context_init_flag += 1;
        return XMEDIA_SUCCESS;
    } else {
        ret = xmedia_cl_init();
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_init err, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }
        ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, NULL, &num_devices);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_get_device_ids err, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }

        if (num_devices <= 0) {
            SVP_TRACE(MODULE_DBG_ERR,"get devices failed !\n");
            return XMEDIA_FAILURE;
        }
        SVP_TRACE(MODULE_DBG_ERR, "num devices : %d\n", num_devices);

        g_devices = (xmedia_cl_device_id*)calloc(num_devices, sizeof(xmedia_cl_device_id));
        if (g_devices == NULL) {
            SVP_TRACE(MODULE_DBG_ERR, "g_device calloc error \n");
            return XMEDIA_FAILURE;
        }

        ret = xmedia_cl_get_device_ids(XMEDIA_CL_DEVICE_ALL, g_devices, &num_devices);
        if (ret != XMEDIA_SUCCESS) {
            free(g_devices);
            g_devices = NULL;
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_get_device_id err, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }
        g_num_devices = num_devices;

        g_context = xmedia_cl_create_context(g_num_devices, g_devices, &err_code);
        if ((err_code != XMEDIA_SUCCESS) || (g_context == NULL)) {
            xmedia_cl_release_device_ids(g_devices, &g_num_devices);
            g_num_devices = 0;
            free(g_devices);
            g_devices = NULL;
            SVP_TRACE(MODULE_DBG_ERR,"create context failed !\n");
            return XMEDIA_FAILURE;
        }
        XMEDIA_SVP_INIT_LOCK(g_svp_mutex);
        g_npu_context_init_flag += 1;

        return XMEDIA_SUCCESS;
    }
}
/*
desc: release context and device

*/
xmedia_s32 npu_release_context()
{
    if (g_npu_context_init_flag == 1) {
        if (g_devices != NULL) {
            xmedia_cl_release_context(g_context);
            xmedia_cl_release_device_ids(g_devices, &g_num_devices);
            g_num_devices = 0;
            CFREE(g_devices);
            xmedia_cl_uninit();
            XMEDIA_SVP_DESTROY_LOCK(g_svp_mutex);
        } else {
            SVP_TRACE(MODULE_DBG_ERR, "devices is null\n");
            g_npu_context_init_flag -= 1;
            return XMEDIA_FAILURE;
        }
    }
    g_npu_context_init_flag -= 1;

    return XMEDIA_SUCCESS;
}
/*
@model_path : model file path
@xdm_npu_model: save model's graph ,input ,output information.
*/

xmedia_s32 npu_querysize_model_size(xmedia_svp_modules *model, xmedia_u32 *worksize)
{
    xmedia_s32 ret;
    xmedia_u32 weightsize = 0;

    if (model->load_mode == XMEDIA_SVP_MODEL_FILE) {
        ret = xmedia_cl_graph_querysize_from_file(model->pathname, worksize, &weightsize);
        if (XMEDIA_SUCCESS != ret) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_cl_graph_querysize_from_file [%s], errno %d\n",
                                     model->pathname, ret);
            return XMEDIA_FAILURE;
        }
    } else if (model->load_mode == XMEDIA_SVP_MODEL_MEM) {
        if (model->buf == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR,"mem type model input buffer is null !\n");
            return XMEDIA_FAILURE;
        }
        ret = xmedia_cl_graph_querysize_from_buff((xmedia_char *)model->buf, worksize, &weightsize);
        if (XMEDIA_SUCCESS != ret) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_cl_graph_querysize_from_buff, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }
    }
    return XMEDIA_SUCCESS;
}

xmedia_s32 npu_load_model(const xmedia_svp_modules *model, xmedia_npu_model* xmd_npu_model)
{
    xmedia_s32 ret, i;
    xmedia_u32 worksize = 0, weightsize = 0;
    xmedia_u32 size;

    if ((model == NULL) || (xmd_npu_model == NULL)) {
        SVP_TRACE(MODULE_DBG_ERR, "ERR: load model param is NULL !\n");
        return XMEDIA_FAILURE;
    }
    if (model->load_mode == XMEDIA_SVP_MODEL_FILE) {
        printf("[svp info]:load model pathname:%s \n", model->pathname);
        ret = xmedia_cl_graph_querysize_from_file(model->pathname, &worksize, &weightsize);
        if (XMEDIA_SUCCESS != ret) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_cl_graph_querysize_from_file [%s], errno %d\n",
                                     model->pathname, ret);
            return XMEDIA_FAILURE;
        }
    } else if (model->load_mode == XMEDIA_SVP_MODEL_MEM) {
        if (model->buf == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR,"mem type model input buffer is null !\n");
            return XMEDIA_FAILURE;
        }
        ret = xmedia_cl_graph_querysize_from_buff((xmedia_char *)model->buf, &worksize, &weightsize);
        if (XMEDIA_SUCCESS != ret) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_cl_graph_querysize_from_buff, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }
    }
    if (max_worksize == 0) {
        max_worksize = worksize + 1024000;
        ret = svp_mmz_alloc_and_map_cache(XMEDIA_NULL, "svp_model_work_mem", &u64phyaddr, (xmedia_void **)&u64viraddr, max_worksize);
        if (ret != XMEDIA_SUCCESS) {
            SVP_TRACE(MODULE_DBG_ERR,"svp_mmz_alloc_and_map_cache, errno %d\n", ret);
            return XMEDIA_FAILURE;
        }
    } else if (worksize > max_worksize) {
        SVP_TRACE(MODULE_DBG_ERR,"worksize mem not enough, max %d  cur %d\n", max_worksize, worksize);
        return XMEDIA_FAILURE;
    }
    ret = svp_mmz_alloc_and_map_cache(XMEDIA_NULL, "svp_weight_mem", &(xmd_npu_model->weight_u64phyaddr),
                                (xmedia_void **)(&(xmd_npu_model->weight_u64viraddr)), weightsize);
    if (XMEDIA_SUCCESS != ret) {
        svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
        SVP_TRACE(MODULE_DBG_ERR,"svp_mmz_alloc_and_map_cache size %d errno %d\n", ret, weightsize);
        return XMEDIA_FAILURE;
    }
    if (model->load_mode == XMEDIA_SVP_MODEL_FILE) {
        ret = xmedia_cl_graph_loadmodel_from_file_withmem(&g_context, model->pathname, u64viraddr,
                                                          worksize, xmd_npu_model->weight_u64viraddr, weightsize, &xmd_npu_model->graph);
        if ((ret != XMEDIA_SUCCESS) || (xmd_npu_model->graph == NULL)) {
            svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
            svp_mmz_unmap_and_free(xmd_npu_model->weight_u64phyaddr, (xmedia_void **)(&(xmd_npu_model->weight_u64viraddr)));
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_loadmodel file err, errno %d \n", ret);
            return XMEDIA_FAILURE;
        }
    } else if (model->load_mode == XMEDIA_SVP_MODEL_MEM) {
        ret = xmedia_cl_graph_loadmodel_from_buff_withmem(&g_context, (xmedia_char *)model->buf, u64viraddr,
                                                          worksize, xmd_npu_model->weight_u64viraddr, weightsize, &xmd_npu_model->graph);
        if (ret != XMEDIA_SUCCESS) {
            svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
            svp_mmz_unmap_and_free(xmd_npu_model->weight_u64phyaddr, (xmedia_void **)(&(xmd_npu_model->weight_u64viraddr)));
            SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_loadmodel mem err, errno %d \n", ret);
            return XMEDIA_FAILURE;
        }
    } else {
        svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
        svp_mmz_unmap_and_free(xmd_npu_model->weight_u64phyaddr, (xmedia_void **) (&(xmd_npu_model->weight_u64viraddr)));
        SVP_TRACE(MODULE_DBG_ERR, "model load type, load errno %d\n", model->load_mode);
        return XMEDIA_FAILURE;
    }

    xmd_npu_model->input.num = 0; // xmedia_cl_graph_get_input 第二个参数为0时，会在第三个参数中将其赋值
    ret = xmedia_cl_graph_get_input(xmd_npu_model->graph, xmd_npu_model->input.num, &xmd_npu_model->input);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_get_input err, errno %d\n", ret);
        goto LOAD_MODEL_ERR;
    }

    if (xmd_npu_model->input.num == INPUT_MODEL_NUM_RGB888) {
        if (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_RGB888) {
            SVP_TRACE(MODULE_DBG_ERR, "ERR: model input chnl:%d does not match format:%d \n",
                      xmd_npu_model->input.num,model->format);
            goto LOAD_MODEL_ERR;
        }
    } else if (xmd_npu_model->input.num == INPUT_MODEL_NUM_YUV420) {
        if (model->format != XMEDIA_SVP_INPUTDATA_FORMAT_YUV420SP) {
            SVP_TRACE(MODULE_DBG_ERR, "ERR: model input chnl:%d does not match format:%d \n",
                      xmd_npu_model->input.num, model->format);
            goto LOAD_MODEL_ERR;
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "ERR: model input abnormal:%d \n", xmd_npu_model->input.num);
        goto LOAD_MODEL_ERR;
    }
    ret = malloc_inout_tensor_mem(&xmd_npu_model->input, xmd_npu_model->input.num);
    if (ret != XMEDIA_SUCCESS) {
        free_inout_tensor_mem(&xmd_npu_model->input);
        goto LOAD_MODEL_ERR;
    }
    
    ret = xmedia_cl_graph_get_input(xmd_npu_model->graph, xmd_npu_model->input.num, &xmd_npu_model->input);
    if (ret != XMEDIA_SUCCESS) {
        free_inout_tensor_mem(&xmd_npu_model->input);
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_get_input err, errno %d\n", ret);
        goto LOAD_MODEL_ERR;
    }

    ret = svp_mmz_alloc_and_map_cache(XMEDIA_NULL, "svp_rgb_mem", &(xmd_npu_model->rgb_u64phyaddr),(xmedia_void **)(&(xmd_npu_model->rgb_u64viraddr)),
                                xmd_npu_model->input.tensor[0].shape.dims[3] * xmd_npu_model->input.tensor[0].shape.dims[2] *3);
    if (XMEDIA_SUCCESS != ret) {
        free_inout_tensor_mem(&xmd_npu_model->input);
        SVP_TRACE(MODULE_DBG_ERR,"svp_mmz_alloc_and_map_cache size %d errno\n", ret);
        goto LOAD_MODEL_ERR;
    }
    xmd_npu_model->output.num = 0;  // xmedia_cl_graph_get_output 第二个参数为0时，会在第三个参数中将其赋值

    ret = xmedia_cl_graph_get_output(xmd_npu_model->graph, xmd_npu_model->output.num, &xmd_npu_model->output);
    if (ret != XMEDIA_SUCCESS) {
        free_inout_tensor_mem(&xmd_npu_model->input);
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_get_output err, errno %d\n", ret);
        goto LOAD_MODEL_ERR;
    }
    xmd_npu_model->output_size  = (xmedia_cl_s32 *)malloc(sizeof(xmedia_cl_s32) * xmd_npu_model->output.num);
    if (xmd_npu_model->output_size == NULL) {
        free_inout_tensor_mem(&xmd_npu_model->input);
        goto LOAD_MODEL_ERR;
    }

    ret = malloc_inout_tensor_mem(&xmd_npu_model->output, xmd_npu_model->output.num);
    if (ret != XMEDIA_SUCCESS) {
        CFREE(xmd_npu_model->output_size);
        free_inout_tensor_mem(&xmd_npu_model->input);
        goto LOAD_MODEL_ERR;
    }

    ret = xmedia_cl_graph_get_output(xmd_npu_model->graph, xmd_npu_model->output.num, &xmd_npu_model->output);
    if (ret != XMEDIA_SUCCESS) {
        free_inout_tensor_mem(&xmd_npu_model->output);
        CFREE(xmd_npu_model->output_size);
        free_inout_tensor_mem(&xmd_npu_model->input);
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_get_output err, errno %d\n", ret);
        goto LOAD_MODEL_ERR;
    }
    xmedia_u32 outputsizesum = 0;
    for (i = 0; i < xmd_npu_model->output.num; i++) {
        size = common_get_type_get_bytes(xmd_npu_model->output.tensor[i].shape.type) *
                                         xmd_npu_model->output.tensor[i].shape.dims[0] *
                                         xmd_npu_model->output.tensor[i].shape.dims[1] *
                                         xmd_npu_model->output.tensor[i].shape.pch[1];
        if (size <= 0) {
            free_inout_tensor_mem(&xmd_npu_model->output);
            CFREE(xmd_npu_model->output_size);
            free_inout_tensor_mem(&xmd_npu_model->input);
            SVP_TRACE(MODULE_DBG_ERR,"model input size err !\n");
            ret = XMEDIA_FAILURE;
            goto LOAD_MODEL_ERR;

        }
        xmd_npu_model->output_size[i] = size;
        outputsizesum += size;
    }

    ret = svp_mmz_alloc_and_map_cache(XMEDIA_NULL, "npu_output", &(xmd_npu_model->output_u64phyaddr), (xmedia_void **)(&xmd_npu_model->output_u64viraddr), outputsizesum);
    if (XMEDIA_CL_SUCCESS != ret) {
        printf(" XMEDIA_API_SYS_MmzAlloc_Cached failed\n");
    }
    for (i = 0; i < xmd_npu_model->output.num; i++) {
        if (i > 0) {
            xmd_npu_model->output.tensor[i].addr = xmd_npu_model->output.tensor[i - 1].addr +
                                    ALIGN_FUNC(xmd_npu_model->output_size[i - 1], ALIGN_BYTE);
        } else {
            xmd_npu_model->output.tensor[i].addr = xmd_npu_model->output_u64viraddr;
        }
    }

    xmd_npu_model->user_count  = (xmedia_s32 *)malloc(sizeof(xmedia_s32));
    CHECK_CALLOC_GOTO_ERROR(xmd_npu_model->user_count, LOAD_MODEL_ERR1);
    memset(xmd_npu_model->user_count, 0, sizeof(xmedia_s32));

    model_num++;
    return XMEDIA_SUCCESS;

LOAD_MODEL_ERR1:
    free_inout_tensor_mem(&xmd_npu_model->output);
    CFREE(xmd_npu_model->output_size);
    free_inout_tensor_mem(&xmd_npu_model->input);

LOAD_MODEL_ERR:
    svp_mmz_unmap_and_free(xmd_npu_model->output_u64phyaddr, (xmedia_void **)(&(xmd_npu_model->output_u64viraddr)));
    svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
    svp_mmz_unmap_and_free(xmd_npu_model->weight_u64phyaddr, (xmedia_void **)(&(xmd_npu_model->weight_u64viraddr)));
    svp_mmz_unmap_and_free(xmd_npu_model->rgb_u64phyaddr, (xmedia_void **)(&(xmd_npu_model->rgb_u64viraddr)));
    xmedia_cl_graph_unload(xmd_npu_model->graph);
    xmd_npu_model->graph = NULL;

    return XMEDIA_FAILURE;
}

xmedia_s32 svp_ive_yuv2rgb(xmedia_npu_model* xmd_npu_model,xmedia_u64 img_src_phy,xmedia_u64 img_src_rgb_phy)
{
    xmedia_s32 ret;
    xmedia_s32 handle = -1;
    xmedia_bool b_finish = XMEDIA_FALSE;
    xmedia_ive_csc_ctrl_s csc_ctrl;
    xmedia_ive_src_image_s src_image = {0};
    xmedia_ive_dst_image_s dst_image = {0};
    
    // fill img
    csc_ctrl.en_mode = XMEDIA_IVE_CSC_MODE_PIC_BT601_YUV2RGB;
    src_image.au64phyaddr[0] = img_src_phy;
    src_image.au64phyaddr[1] = img_src_phy + xmd_npu_model->input.tensor[0].shape.dims[3] * xmd_npu_model->input.tensor[0].shape.dims[2];
    src_image.au64phyaddr[2] = dst_image.au64phyaddr[1] + xmd_npu_model->input.tensor[0].shape.dims[3] * xmd_npu_model->input.tensor[0].shape.dims[2];
    src_image.au64viraddr[0] = 0;
    src_image.au32stride[0] = xmd_npu_model->input.tensor[0].shape.dims[3];
    src_image.au32stride[1] = xmd_npu_model->input.tensor[0].shape.dims[3];
    src_image.au32stride[2] = xmd_npu_model->input.tensor[0].shape.dims[3];
    src_image.u32width = xmd_npu_model->input.tensor[0].shape.dims[3];
    src_image.u32height = xmd_npu_model->input.tensor[0].shape.dims[2];
    src_image.en_type = XMEDIA_IVE_IMAGE_TYPE_YUV420SP;

    dst_image.au64phyaddr[2] = img_src_rgb_phy;
    dst_image.au64phyaddr[1] = img_src_rgb_phy + xmd_npu_model->input.tensor[0].shape.dims[3] * xmd_npu_model->input.tensor[0].shape.dims[2];
    dst_image.au64phyaddr[0] = dst_image.au64phyaddr[1] + xmd_npu_model->input.tensor[0].shape.dims[3] * xmd_npu_model->input.tensor[0].shape.dims[2];
    dst_image.au64viraddr[0] = 0;
    dst_image.au32stride[0] = xmd_npu_model->input.tensor[0].shape.dims[3];
    dst_image.au32stride[1] = xmd_npu_model->input.tensor[0].shape.dims[3];
    dst_image.au32stride[2] = xmd_npu_model->input.tensor[0].shape.dims[3];
    dst_image.u32width = xmd_npu_model->input.tensor[0].shape.dims[3];
    dst_image.u32height = xmd_npu_model->input.tensor[0].shape.dims[2];
    dst_image.en_type = XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR;

    ret = xmedia_ive_csc(&handle, &src_image, &dst_image, &csc_ctrl, XMEDIA_FALSE);
    if (XMEDIA_SUCCESS != ret) {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_ive_csc failed %#x!\n", ret);
        return XMEDIA_FAILURE;
    }
    ret = xmedia_ive_query(handle, &b_finish, XMEDIA_TRUE);
    while (ERR_CODE_IVE_QUERY_TIMEOUT == ret) {
        usleep(100);
        ret = xmedia_ive_query(handle, &b_finish, XMEDIA_TRUE);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 svp_yuv_to_rgb(xmedia_npu_model* xmd_npu_model,xmedia_u64 img_src_phy,xmedia_u64 img_src_rgb_phy)
{
    xmedia_s32 handle = -1;

    xmedia_s32 ret;
    xmedia_tde_surface_info src = {0};
    xmedia_tde_surface_info dst = {0};

    ret = xmedia_tde_create_job(&handle);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_tde_create_job failed %#x!\n",ret);
        handle = -1;
        return XMEDIA_FAILURE;
    }

    src.surface.phys_addr[0] = img_src_phy;
    src.surface.phys_addr[1] = img_src_phy + xmd_npu_model->input.tensor[0].shape.dims[2] * xmd_npu_model->input.tensor[0].shape.dims[1];
    src.surface.stride[0] = xmd_npu_model->input.tensor[0].shape.dims[2];
    src.surface.stride[1] = xmd_npu_model->input.tensor[0].shape.dims[2];
    src.surface.width = xmd_npu_model->input.tensor[0].shape.dims[2];
    src.surface.height = xmd_npu_model->input.tensor[0].shape.dims[1];
    src.surface.pixel_format = XMEDIA_VIDEO_PIXEL_FMT_YVU_SEMIPLANAR_420;
    src.surface.alpha0 = 0;
    src.surface.alpha1 = 255;
    src.surface.is_alpha_ext_1555 = 0;
    src.surface.clut_reload = XMEDIA_FALSE;

    src.rect.x = 0;
    src.rect.y = 0;
    src.rect.width = xmd_npu_model->input.tensor[0].shape.dims[2];
    src.rect.height = xmd_npu_model->input.tensor[0].shape.dims[1];

    dst.surface.phys_addr[0] = img_src_rgb_phy;
    dst.surface.width = xmd_npu_model->input.tensor[0].shape.dims[2];
    dst.surface.height = xmd_npu_model->input.tensor[0].shape.dims[1];
    dst.surface.stride[0] = xmd_npu_model->input.tensor[0].shape.dims[2] * 3; // tde 驱动要求,XMEDIA_VIDEO_PIXEL_FMT_RGB_888 的stride至少是surface->width * 2
//    dst.surface.stride[1] = output->frame.width; // add for lcb,rgb 对此没有要求
    dst.surface.pixel_format = XMEDIA_VIDEO_PIXEL_FMT_RGB_888;
    dst.surface.is_alpha_ext_1555 = XMEDIA_FALSE; // 是否使能1555的Alpha扩展。当位图格式为ARGB1555时，该项有效
    dst.surface.alpha0 = 0;
    dst.surface.alpha1 = 255;
//    dst.surface.clut_phys_addr = ; // 颜色扩展或颜色矫正功能需要配置这个
    dst.surface.clut_reload = XMEDIA_FALSE; // 颜色表是否重载。

    dst.rect.x = 0;
    dst.rect.y = 0;
    dst.rect.width = xmd_npu_model->input.tensor[0].shape.dims[2];
    dst.rect.height = xmd_npu_model->input.tensor[0].shape.dims[1];

    ret = xmedia_tde_add_task_scale(handle, &src, &dst);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_tde_add_task_scale failed ret: %#x !\n", ret);
        xmedia_tde_cancel_job(handle);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_tde_submit_job(handle);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_tde_submit_job failed ,ret: %#x!\n", ret);
        xmedia_tde_cancel_job(handle);
        return XMEDIA_FAILURE;
    }

    ret = xmedia_tde_wait_job(handle, 2000);
    if (XMEDIA_SUCCESS != ret)
    {
        SVP_TRACE(MODULE_DBG_ERR,"tde overtime %#x!\n",ret);
        xmedia_tde_cancel_job(handle);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}
/*
@xmd_npu_model
@img_src:img data address,format:Y,UV;Y,UV;Y,UV.....
*/
xmedia_s32 npu_run_model(xmedia_npu_model* xmd_npu_model, xmedia_u64 img_src_phy)
{
    xmedia_s32 i, size;
    xmedia_s32 ret;

    if (img_src_phy == 0) {
         SVP_TRACE(MODULE_DBG_ERR,"input imgdata phy is zero !\n");
         return XMEDIA_FAILURE;
    }

#ifdef SVP_DEBUG_SAVE_FILE
    FILE *fp_000 = fopen("src_360p.bin", "wb");
    // fwrite(img_src, 640*360*3/2, 1, fp_000);
    fclose(fp_000);
    SVP_TRACE(MODULE_DBG_ERR, "---tensor[0].dims[0,1,2,3]:%d,%d,%d,%d \n",
                                    xmd_npu_model->input.tensor[0].shape.dims[0],
                                    xmd_npu_model->input.tensor[0].shape.dims[1],
                                    xmd_npu_model->input.tensor[0].shape.dims[2],
                                    xmd_npu_model->input.tensor[0].shape.dims[3]);
#endif


    svp_ive_yuv2rgb(xmd_npu_model, img_src_phy, xmd_npu_model->rgb_u64phyaddr);

#ifdef SVP_DEBUG_SAVE_FILE

    
    static int saved_once = 0;
    if (saved_once == 0) {
        
        saved_once = 1 ;
        FILE *fp_002 = fopen("rgb_360p.bin", "wb");
        fwrite(xmd_npu_model->rgb_u64viraddr, 800*360*3, 1, fp_002);
        fclose(fp_002);
     }

#endif

    if (xmd_npu_model->input.num == INPUT_MODEL_NUM_RGB888) {
        for (i = 0; i < xmd_npu_model->input.num; i++) {
            size = common_get_type_get_bytes(xmd_npu_model->input.tensor[i].shape.type) *
                                             xmd_npu_model->input.tensor[i].shape.dims[0] *
                                             xmd_npu_model->input.tensor[i].shape.dims[1] *
                                             xmd_npu_model->input.tensor[i].shape.pch[1];
#ifdef SVP_DEBUG_SAVE_FILE
        SVP_TRACE(MODULE_DBG_ERR, " tensor[0].dims[0,1,2,3]:%d,%d,%d,%d \n",
                                    xmd_npu_model->input.tensor[0].shape.dims[0],
                                    xmd_npu_model->input.tensor[0].shape.dims[1],
                                    xmd_npu_model->input.tensor[0].shape.dims[2],
                                    xmd_npu_model->input.tensor[0].shape.dims[3]);
        SVP_TRACE(MODULE_DBG_ERR, "tensor[0].pch[0]:%d,tensor[0].pch[1]:%d \n",
                                  xmd_npu_model->input.tensor[0].shape.pch[0],
                                  xmd_npu_model->input.tensor[0].shape.pch[1]);
            SVP_TRACE(MODULE_DBG_ERR, "input num %d\n", xmd_npu_model->input.num);
            SVP_TRACE(MODULE_DBG_ERR, "size:%d ,i:%d\n",size ,i);
            
            FILE *fp0 = fopen("inputdata_1.bin","rb");
            if (fp0 == NULL) {
                SVP_TRACE(MODULE_DBG_ERR, "open file fail! \n");
                return XMEDIA_FAILURE;
            }
            fread((void*)xmd_npu_model->rgb_u64viraddr, 1, size, fp0);
            
#endif
            if (size <= 0) {
                SVP_TRACE(MODULE_DBG_ERR,"model input size errr !\n");
                return XMEDIA_FAILURE;
            }
            xmd_npu_model->input.tensor[i].addr = xmd_npu_model->rgb_u64viraddr;
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR, "ERR: run model input abnormal:%d \n", xmd_npu_model->input.num);
        return XMEDIA_FAILURE;
    }
    ret = xmedia_cl_graph_set_inout(xmd_npu_model->graph, &xmd_npu_model->input, &xmd_npu_model->output);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_set_inout err, errno: %d\n", ret);
        return XMEDIA_FAILURE;
    }
    ret = xmedia_cl_graph_process(xmd_npu_model->graph);
    if (ret != XMEDIA_SUCCESS) {
        SVP_TRACE(MODULE_DBG_ERR, "xmedia_cl_graph_process err, errno: %d\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 npu_unload_model(xmedia_npu_model* xmd_npu_model)
{
    if (xmd_npu_model->graph != NULL) {
        svp_mmz_unmap_and_free(xmd_npu_model->output_u64phyaddr, xmd_npu_model->output_u64viraddr);
        svp_mmz_unmap_and_free(xmd_npu_model->weight_u64phyaddr, xmd_npu_model->weight_u64viraddr);
        svp_mmz_unmap_and_free(xmd_npu_model->rgb_u64phyaddr, xmd_npu_model->rgb_u64viraddr);
        CFREE(xmd_npu_model->output_size);
        CFREE(xmd_npu_model->user_count);
        free_inout_tensor_mem(&xmd_npu_model->output);
        free_inout_tensor_mem(&xmd_npu_model->input);
        xmedia_cl_graph_unload(xmd_npu_model->graph);
        xmd_npu_model->graph = NULL;
    }
    model_num--;
    if (model_num == 0 && u64viraddr != NULL) {
        max_worksize = 0;
        svp_mmz_unmap_and_free(u64phyaddr, u64viraddr);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 check_npu_init_flag() {
    return g_npu_context_init_flag;
}
