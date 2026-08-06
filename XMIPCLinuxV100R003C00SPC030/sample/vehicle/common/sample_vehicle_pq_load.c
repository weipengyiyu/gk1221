/*
 * Copyright (c) XMEDIA. All rights reserved.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>

#include "xmedia_sys.h"
#include "xmedia_isp.h"
#include "xmedia_vi.h"
#include "xmedia_vpss.h"
#include "xmedia_mcf.h"
#include <limits.h>
#include <time.h>
#include "sample_vehicle_pq_load.h"

/**************************** vpss bin data content **************************
 *
 *  sample_vcl_magic_vpss : 16byte
 *  pipe       : sizeof(xmedia_s32)
 *  vpss_data  : sizeof(xmedia_isp_stnr_attr) +
 *               sizeof(xmedia_isp_sharpen_attr)
 *
 *****************************************************************************/
static xmedia_u32 sample_vcl_get_vpss_data_len(xmedia_void)
{
    xmedia_u32 length = SAMPLE_VCL_MAGIC_DATA_LEN;

    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_isp_stnr_attr);
    length += sizeof(xmedia_isp_sharpen_attr);

    return length;
}

static xmedia_s32 sample_vcl_pq_bin_import_vpss_data(sample_vcl_bin_module_info *module, xmedia_u8 *buffer)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr vpss_stnr = { 0 };
    xmedia_isp_sharpen_attr vpss_sharpen = { 0 };

    pos += SAMPLE_VCL_MAGIC_DATA_LEN;
    pos += sizeof(xmedia_s32);

    memcpy(&vpss_stnr, pos, sizeof(xmedia_isp_stnr_attr));

    ret = xmedia_vpss_set_pipe_stnr_attr(module->vpss.pipe, &vpss_stnr);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_set_pipe_stnr_attr failed.\n");
        return ret;
    }

    pos += sizeof(xmedia_isp_stnr_attr);
    memcpy(&vpss_sharpen, pos, sizeof(xmedia_isp_sharpen_attr));

    ret = xmedia_vpss_set_pipe_sharpen_attr(module->vpss.pipe, &vpss_sharpen);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_set_pipe_sharpen_attr failed.\n");
        return ret;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_u32 sample_vcl_get_mcf_data_len(xmedia_void)
{
    xmedia_u32 length = SAMPLE_VCL_MAGIC_DATA_LEN;

    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_video_operation_mode);
    length += sizeof(xmedia_mcf_manual_cfg);
    length += sizeof(xmedia_mcf_auto_cfg);
    length += sizeof(xmedia_isp_stnr_attr);
    length += sizeof(xmedia_isp_sharpen_attr);

    return length;
}

static xmedia_s32 sample_vcl_pq_bin_import_mcf_data(sample_vcl_bin_module_info *module, xmedia_u8 *buffer)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr mcf_stnr = { 0 };
    xmedia_mcf_alg_attr mcf_alg = { 0 };
    xmedia_isp_sharpen_attr mcf_sharpen = { 0 };

    pos += SAMPLE_VCL_MAGIC_DATA_LEN;
    pos += sizeof(xmedia_s32);
    pos += sizeof(xmedia_s32);

    mcf_alg.auto_attr = (xmedia_mcf_auto_cfg *)malloc(sizeof(xmedia_mcf_auto_cfg));
    if (mcf_alg.auto_attr == XMEDIA_NULL) {
        printf("mcf alg malloc failed.\n");
        return XMEDIA_FAILURE;
    }

    memcpy(&mcf_alg.op_type, pos, sizeof(xmedia_video_operation_mode));
    pos += sizeof(xmedia_video_operation_mode);

    memcpy(&mcf_alg.manual_attr, pos, sizeof(xmedia_mcf_manual_cfg));
    pos += sizeof(xmedia_mcf_manual_cfg);

    memcpy(mcf_alg.auto_attr, pos, sizeof(xmedia_mcf_auto_cfg));
    pos += sizeof(xmedia_mcf_auto_cfg);

    ret = xmedia_mcf_set_pipe_alg_attr(module->mcf.pipe, &mcf_alg);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_set_pipe_alg_attr failed.\n");
        goto err;
    }

    memcpy(&mcf_stnr, pos, sizeof(xmedia_isp_stnr_attr));
    pos += sizeof(xmedia_isp_stnr_attr);

    ret = xmedia_mcf_set_ichn_stnr_attr(module->mcf.pipe, module->mcf.ichn, &mcf_stnr);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_set_ichn_stnr_attr failed.\n");
        goto err;
    }

    memcpy(&mcf_sharpen, pos, sizeof(xmedia_isp_sharpen_attr));

    ret = xmedia_mcf_set_ichn_sharpen_attr(module->mcf.pipe, module->mcf.ichn, &mcf_sharpen);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_set_ichn_sharpen_attr failed.\n");
        goto err;
    }

err:
    free(mcf_alg.auto_attr);
    return ret;
}

static xmedia_u32 sample_vcl_get_isp_import_len(xmedia_u8* buffer)
{
    xmedia_u32 len;
    xmedia_u8 *pos = buffer;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };

    pos += SAMPLE_VCL_MAGIC_DATA_LEN;
    pos += sizeof(xmedia_s32);

    memcpy(&isp_mod_info, pos, sizeof(isp_mod_info));
    pos += sizeof(isp_mod_info);

    for (xmedia_s32 index = 0; index < XMEDIA_ISP_MODULE_MAX_NUM; index++) {
        printf("isp[%d].length=%d\n", index, isp_mod_info[index].length);
        pos += isp_mod_info[index].length;
    }

    len = pos - buffer;

    return len;
}

static xmedia_s32 sample_vcl_pq_bin_import_isp_data(sample_vcl_bin_module_info *module, xmedia_u8* buffer)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u8 *pos = buffer;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };

    pos += SAMPLE_VCL_MAGIC_DATA_LEN;
    pos += sizeof(xmedia_s32);

    memcpy(&isp_mod_info, pos, sizeof(isp_mod_info));
    pos += sizeof(isp_mod_info);

    for (xmedia_s32 index = 0; index < XMEDIA_ISP_MODULE_MAX_NUM; index++) {
        isp_mod_info[index].addr = pos;
        pos += isp_mod_info[index].length;
    }

    ret = xmedia_isp_import(module->vi.pipe, isp_mod_info);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_isp_import failed.\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static xmedia_s32 sample_vcl_pq_bin_data_import(sample_vcl_bin_module_info *module, xmedia_u8 *buffer, xmedia_u32 total_len)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u32 len;
    xmedia_s32 result = -1;

    if (buffer == XMEDIA_NULL) {
        printf("buffer is a null pointer.\n");
        return XMEDIA_FAILURE;
    }

    xmedia_sys_get_tuning_connect(&result);
    if (result == 0 || result == -1) {
        printf("xmedia_sys_get_tuning_connect failed\n");
        return XMEDIA_FAILURE;
    }

    //isp data
    if (total_len > sizeof(sample_vcl_magic_isp) && memcmp(&sample_vcl_magic_isp, buffer, sizeof(sample_vcl_magic_isp)) == 0) {
        len = sample_vcl_get_isp_import_len(buffer);
        total_len -= len;
        printf("pq_bin isp data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->vi.enable == XMEDIA_TRUE) {
            ret = sample_vcl_pq_bin_import_isp_data(module, buffer);
            if (ret != XMEDIA_SUCCESS) {
                printf("pq_bin import isp data failed\n");
                return ret;
            }
            printf("pq_bin import isp data success\n");
        }

        buffer += len;
    } else if (module->vi.enable == XMEDIA_TRUE) {
        printf("pq_bin does not cantain data for isp, cannot enable vi\n");
        return XMEDIA_FAILURE;
    }

    //vpss data
    if (total_len > sizeof(sample_vcl_magic_vpss) && memcmp(&sample_vcl_magic_vpss, buffer, sizeof(sample_vcl_magic_vpss)) == 0) {
        len = sample_vcl_get_vpss_data_len();
        total_len -= len;
        printf("pq_bin vpss data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->vpss.enable == XMEDIA_TRUE) {
            ret = sample_vcl_pq_bin_import_vpss_data(module, buffer);
            if (ret != XMEDIA_SUCCESS) {
                printf("pq_bin import vpss data failed\n");
                return ret;
            }
            printf("pq_bin import vpss data success\n");
        }

        buffer += len;
    } else if (module->vpss.enable == XMEDIA_TRUE) {
        printf("pq_bin does not cantain data for vpss, cannot enable vpss\n");
        return XMEDIA_FAILURE;
    }

    //mcf data
    if (total_len > sizeof(sample_vcl_magic_mcf) && memcmp(&sample_vcl_magic_mcf, buffer, sizeof(sample_vcl_magic_mcf)) == 0) {
        len = sample_vcl_get_mcf_data_len();
        total_len -= len;
        printf("pq_bin mcf data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->mcf.enable == XMEDIA_TRUE) {
            ret = sample_vcl_pq_bin_import_mcf_data(module, buffer);
            if (ret != XMEDIA_SUCCESS) {
                printf("pq_bin import mcf data failed\n");
                return ret;
            }
            printf("pq_bin import mcf data success\n");
        }

    } else if (module->mcf.enable == XMEDIA_TRUE) {
        printf("pq_bin does not cantain data for mcf, cannot enable mcf\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 sample_vcl_pq_bin_import(sample_vcl_bin_module_info *module, xmedia_char *file_name)
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_u32 size;
    xmedia_u32 tmp_len;
    xmedia_u8 *buffer = XMEDIA_NULL;
    FILE *fd = XMEDIA_NULL;

    fd = fopen(file_name, "r");
    if (fd == XMEDIA_NULL) {
        printf("No such file %s.\n", file_name) ;
        return XMEDIA_FAILURE;
    }

    fseek(fd, 0, SEEK_END);
    size = ftell(fd);
    fseek(fd, 0, SEEK_SET);

    buffer = (xmedia_u8 *)malloc(size);
    if (buffer == XMEDIA_NULL) {
        printf("buffer malloc fail\n");
        fclose(fd);
        return XMEDIA_FAILURE;
    }

    tmp_len = fread(buffer, sizeof(xmedia_u8), size, fd);
    if (tmp_len == 0) {
        printf("read error\n");
        goto err;
    }

    ret = sample_vcl_pq_bin_data_import(module, buffer, size);
    if (ret != XMEDIA_SUCCESS) {
        printf("sample_vcl_pq_bin_data_import err(%#x)\n", ret);
    } else {
        printf("\nimport bin data success!\n");
    }

err:
    fclose(fd);
    free(buffer);
    buffer = XMEDIA_NULL;

    return ret;
}
