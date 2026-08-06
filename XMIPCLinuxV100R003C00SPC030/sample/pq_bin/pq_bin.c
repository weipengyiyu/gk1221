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
#include "pq_bin.h"

xmedia_u32 g_isp_len = 0;

xmedia_s32 pq_bin_module_init(xmedia_void)
{
    xmedia_s32 ret;
    ret = xmedia_sys_init(NULL);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_sys_init err(%#x)!\n", ret);
    }

    ret = xmedia_vi_init();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vi_init err(%#x)!\n", ret);
    }

    ret = xmedia_vpss_init();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_init err(%#x)!\n", ret);
    }

    ret = xmedia_mcf_init();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_init err(%#x)!\n", ret);
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 pq_bin_module_exit(xmedia_void)
{
    xmedia_s32 ret;

    ret = xmedia_vi_exit();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vi_exit err(%#x)!\n", ret);
    }

    ret = xmedia_vpss_exit();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_exit err(%#x)!\n", ret);
    }

    ret = xmedia_mcf_exit();
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_exit err(%#x)!\n", ret);
    }

    xmedia_sys_exit();

    return XMEDIA_SUCCESS;
}

/**************************** vpss bin data content **************************
 *
 *  magic_vpss : 16byte
 *  pipe       : sizeof(xmedia_s32)
 *  vpss_data  : sizeof(xmedia_isp_stnr_attr) +
 *               sizeof(xmedia_isp_sharpen_attr)
 *
 *****************************************************************************/
xmedia_u32 get_vpss_data_len(xmedia_void)
{
    xmedia_u32 length = MAGIC_DATA_LEN;

    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_isp_stnr_attr);
    length += sizeof(xmedia_isp_sharpen_attr);

    return length;
}

xmedia_s32 pq_bin_export_vpss_data(bin_module_info *module, xmedia_u8 *buffer, xmedia_u32 vpss_data_len)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr vpss_stnr = { 0 };
    xmedia_isp_sharpen_attr vpss_sharpen = { 0 };

    if (buffer == XMEDIA_NULL) {
        return XMEDIA_FAILURE;
    }

    memcpy(pos, magic_vpss, MAGIC_DATA_LEN);
    pos += MAGIC_DATA_LEN;

    memcpy(pos, &module->vpss.pipe, sizeof(xmedia_s32));
    pos += sizeof(xmedia_s32);

    ret = xmedia_vpss_get_pipe_stnr_attr(module->vpss.pipe, &vpss_stnr);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_get_pipe_stnr_attr failed.\n");
        return ret;
    }

    memcpy(pos, &vpss_stnr, sizeof(xmedia_isp_stnr_attr));
    pos += sizeof(xmedia_isp_stnr_attr);

    ret = xmedia_vpss_get_pipe_sharpen_attr(module->vpss.pipe, &vpss_sharpen);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_vpss_get_pipe_sharpen_attr failed.\n");
        return ret;
    }

    memcpy(pos, &vpss_sharpen, sizeof(xmedia_isp_sharpen_attr));
    pos += sizeof(xmedia_isp_sharpen_attr);

    if (vpss_data_len != pos - buffer) {
        printf("The exported length does not match the expected length.\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 pq_bin_import_vpss_data(bin_module_info *module, xmedia_u8 *buffer)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr vpss_stnr = { 0 };
    xmedia_isp_sharpen_attr vpss_sharpen = { 0 };

    pos += MAGIC_DATA_LEN;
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

/**************************** mcf bin data content ***************************
 *
 * magic_mcf   : 16byte
 * pipe        : sizeof(xmedia_s32)
 * ichn        : sizeof(xmedia_s32)
 * mcf_data    : sizeof(xmedia_video_operation_mode) +
 *               sizeof(xmedia_mcf_manual_cfg) +
 *               sizeof(xmedia_mcf_auto_cfg) +
 *               sizeof(xmedia_isp_stnr_attr) +
 *               sizeof(xmedia_isp_sharpen_attr)
 *
 *****************************************************************************/

xmedia_u32 get_mcf_data_len(xmedia_void)
{
    xmedia_u32 length = MAGIC_DATA_LEN;

    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_s32);
    length += sizeof(xmedia_video_operation_mode);
    length += sizeof(xmedia_mcf_manual_cfg);
    length += sizeof(xmedia_mcf_auto_cfg);
    length += sizeof(xmedia_isp_stnr_attr);
    length += sizeof(xmedia_isp_sharpen_attr);

    return length;
}

xmedia_s32 pq_bin_export_mcf_data(bin_module_info *module, xmedia_u8 *buffer,
    xmedia_u32 mcf_data_len)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr mcf_stnr = { 0 };
    xmedia_mcf_alg_attr mcf_alg = { 0 };
    xmedia_isp_sharpen_attr mcf_sharpen = { 0 };

    if (buffer == XMEDIA_NULL) {
        return XMEDIA_FAILURE;
    }

    memcpy(pos, magic_mcf, MAGIC_DATA_LEN);
    pos += MAGIC_DATA_LEN;

    memcpy(pos, &module->mcf.pipe, sizeof(xmedia_s32));
    pos += sizeof(xmedia_s32);

    memcpy(pos, &module->mcf.ichn, sizeof(xmedia_s32));
    pos += sizeof(xmedia_s32);

    mcf_alg.auto_attr = (xmedia_mcf_auto_cfg *)malloc(sizeof(xmedia_mcf_auto_cfg));
    ret = xmedia_mcf_get_pipe_alg_attr(module->mcf.pipe, &mcf_alg);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_get_pipe_alg_attr failed:%d.\n", ret);
        goto err;
    }

    memcpy(pos, &mcf_alg.op_type, sizeof(xmedia_video_operation_mode));
    pos += sizeof(xmedia_video_operation_mode);
    memcpy(pos, &mcf_alg.manual_attr, sizeof(xmedia_mcf_manual_cfg));
    pos += sizeof(xmedia_mcf_manual_cfg);
    memcpy(pos, mcf_alg.auto_attr, sizeof(xmedia_mcf_auto_cfg));
    pos += sizeof(xmedia_mcf_auto_cfg);

    ret = xmedia_mcf_get_ichn_stnr_attr(module->mcf.pipe, module->mcf.ichn, &mcf_stnr);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_get_ichn_stnr_attr failed:%d.\n", ret);
        goto err;
    }

    memcpy(pos, &mcf_stnr, sizeof(xmedia_isp_stnr_attr));
    pos += sizeof(xmedia_isp_stnr_attr);

    ret = xmedia_mcf_get_ichn_sharpen_attr(module->mcf.pipe, module->mcf.ichn, &mcf_sharpen);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_mcf_get_ichn_sharpen_attr failed:%d.\n", ret);
        goto err;
    }

    memcpy(pos, &mcf_sharpen, sizeof(xmedia_isp_sharpen_attr));
    pos += sizeof(xmedia_isp_sharpen_attr);

    if (mcf_data_len != pos - buffer) {
        printf("The exported length does not match the expected length.\n");
        free(mcf_alg.auto_attr);
        return XMEDIA_FAILURE;
    }

err:
    free(mcf_alg.auto_attr);
    return ret;
}

xmedia_s32 pq_bin_import_mcf_data(bin_module_info *module, xmedia_u8 *buffer)
{
    xmedia_s32 ret;
    xmedia_u8 *pos = buffer;
    xmedia_isp_stnr_attr mcf_stnr = { 0 };
    xmedia_mcf_alg_attr mcf_alg = { 0 };
    xmedia_isp_sharpen_attr mcf_sharpen = { 0 };

    pos += MAGIC_DATA_LEN;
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

/**************************** isp bin data content ***************************
 *
 *  magic_isp : 16byte
 *  pipe      : sizeof(xmedia_s32)
 *  isp_data  : sizeof(xmedia_isp_module_info * 4) +
 *              xmedia_isp_module_info.length[i] * XMEDIA_ISP_MODULE_MAX_NUM
 *
 *****************************************************************************/
xmedia_u32 get_isp_export_len(xmedia_void)
{
    return g_isp_len;
}

xmedia_u32 pq_bin_isp_export(bin_module_info *module, xmedia_isp_module_info *isp_mod_info)
{
    xmedia_s32 ret;

    isp_mod_info[0].module = XMEDIA_ISP_MODULE_ID_ISP;
    isp_mod_info[1].module = XMEDIA_ISP_MODULE_ID_AWB;
    isp_mod_info[2].module = XMEDIA_ISP_MODULE_ID_AE;
    //isp_mod_info[3].module = XMEDIA_ISP_MODULE_ID_AF;

    ret = xmedia_isp_export(module->vi.pipe, isp_mod_info);
    if (ret != XMEDIA_SUCCESS) {
        printf("xmedia_isp_export err(%#x)\n", ret);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_u32 get_isp_data_len(bin_module_info *module)
{
    xmedia_s32 ret;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };

    g_isp_len = MAGIC_DATA_LEN;
    g_isp_len += sizeof(xmedia_s32);
    g_isp_len += sizeof(xmedia_isp_module_info) * XMEDIA_ISP_MODULE_MAX_NUM;

    ret = pq_bin_isp_export(module, isp_mod_info);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    for (xmedia_s32 i = 0; i < XMEDIA_ISP_MODULE_MAX_NUM; i++) {
        printf("isp[%d].length = %d\n", i, isp_mod_info[i].length);
        g_isp_len += isp_mod_info[i].length;
    }

    return g_isp_len;
}

xmedia_u32 get_isp_import_len(xmedia_u8* buffer)
{
    xmedia_u32 len;
    xmedia_u8 *pos = buffer;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };

    pos += MAGIC_DATA_LEN;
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

xmedia_s32 pq_bin_export_isp_data(bin_module_info *module, xmedia_u8 *buffer, xmedia_u32 isp_data_len)
{
    xmedia_u8 *pos = buffer;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };
    xmedia_s32 ret;

    if (buffer == XMEDIA_NULL) {
        printf("buffer is a null pointer.\n");
        return XMEDIA_FAILURE;
    }

    memcpy(pos, magic_isp, MAGIC_DATA_LEN);
    pos += MAGIC_DATA_LEN;

    memcpy(pos, &module->vi.pipe, sizeof(xmedia_s32));
    pos += sizeof(xmedia_s32);

    ret = pq_bin_isp_export(module, isp_mod_info);
    if (ret != XMEDIA_SUCCESS) {
        return XMEDIA_FAILURE;
    }

    memcpy(pos, &isp_mod_info, sizeof(isp_mod_info));
    pos += sizeof(isp_mod_info);

    for (xmedia_s32 index = 0; index < XMEDIA_ISP_MODULE_MAX_NUM; index++)    {
        memcpy(pos, isp_mod_info[index].addr, isp_mod_info[index].length);
        pos += isp_mod_info[index].length;
    }

    if (isp_data_len != (pos - buffer)) {
        printf("The exported length does not match the expected length.\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 pq_bin_import_isp_data(bin_module_info *module, xmedia_u8* buffer)
{
    xmedia_s32 ret = XMEDIA_SUCCESS;
    xmedia_u8 *pos = buffer;
    xmedia_isp_module_info isp_mod_info[XMEDIA_ISP_MODULE_MAX_NUM] = { 0 };

    pos += MAGIC_DATA_LEN;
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

xmedia_s32 pq_bin_data_export(bin_module_info *module, xmedia_u8 *buffer, xmedia_u32 total_len)
{
    xmedia_s32 ret;
    xmedia_u32 len;
    xmedia_s32 result = -1;
    xmedia_u8 *pos = buffer;

    xmedia_sys_get_tuning_connect(&result);
    if (result == 0 || result == -1) {
        printf("xmedia_sys_get_tuning_connect failed\n");
        return XMEDIA_FAILURE;
    }

    // Export ISP Data
    if (module->vi.enable == XMEDIA_TRUE) {
        len = get_isp_export_len();

        ret = pq_bin_export_isp_data(module, buffer, len);
        if (ret != XMEDIA_SUCCESS) {
            printf("pq_bin_export_isp_data failed\n");
            return ret;
        }

        buffer += len;
    }

    // Export VPSS Data
    if (module->vpss.enable == XMEDIA_TRUE) {
        len = get_vpss_data_len();

        ret = pq_bin_export_vpss_data(module, buffer, len);
        if (ret != XMEDIA_SUCCESS) {
            printf("pq_bin_export_vpss_data failed\n");
            return ret;
        }

        buffer += len;
    }

    // Export MCF Data
    if (module->mcf.enable == XMEDIA_TRUE) {
        len = get_mcf_data_len();

        ret = pq_bin_export_mcf_data(module, buffer, len);
        if (ret != XMEDIA_SUCCESS) {
            printf("pq_bin_export_mcf_data failed\n");
            return ret;
        }

        buffer += len;
    }

    if (total_len != buffer - pos) {
        printf("The exported length does not match the expected length.\n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 pq_bin_data_import(bin_module_info *module, xmedia_u8 *buffer, xmedia_u32 total_len)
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
    if (total_len > sizeof(magic_isp) && memcmp(&magic_isp, buffer, sizeof(magic_isp)) == 0) {
        len = get_isp_import_len(buffer);
        total_len -= len;
        printf("pq_bin isp data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->vi.enable == XMEDIA_TRUE) {
            ret = pq_bin_import_isp_data(module, buffer);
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
    if (total_len > sizeof(magic_vpss) && memcmp(&magic_vpss, buffer, sizeof(magic_vpss)) == 0) {
        len = get_vpss_data_len();
        total_len -= len;
        printf("pq_bin vpss data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->vpss.enable == XMEDIA_TRUE) {
            ret = pq_bin_import_vpss_data(module, buffer);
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
    if (total_len > sizeof(magic_mcf) && memcmp(&magic_mcf, buffer, sizeof(magic_mcf)) == 0) {
        len = get_mcf_data_len();
        total_len -= len;
        printf("pq_bin mcf data size: %d\n", len);

        if (total_len < 0) {
            printf("pq_bin data is incomplete!\n");
            return XMEDIA_FAILURE;
        }

        if (module->mcf.enable == XMEDIA_TRUE) {
            ret = pq_bin_import_mcf_data(module, buffer);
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

xmedia_u32 get_pq_bin_length(xmedia_u8 *para)
{
    xmedia_u32 offSet = 0;
    xmedia_u32 length = 0;
    xmedia_u32 tmp_len = 0;
    bin_module_info mod = { 0 };

    mod.vi.pipe = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.vpss.pipe = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.mcf.pipe = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.mcf.ichn = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.vi.enable = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.vpss.enable = *(xmedia_s32 *)(para + offSet);
    offSet += sizeof(xmedia_s32);

    mod.mcf.enable = *(xmedia_s32 *)(para + offSet);

    if (mod.vi.enable != XMEDIA_TRUE && mod.vpss.enable != XMEDIA_TRUE &&
        mod.mcf.enable != XMEDIA_TRUE) {
        printf("Please at least one module that you want to export.\n");
        return XMEDIA_FAILURE;
    }

    if (mod.vi.enable == XMEDIA_TRUE) {
        tmp_len = get_isp_data_len(&mod);
        printf("Export ISP  data total len: %u\n", tmp_len);
        length += tmp_len;
    }

    if (mod.vpss.enable == XMEDIA_TRUE) {
        tmp_len = get_vpss_data_len();
        printf("Export VPSS data total len: %u\n", tmp_len);
        length += tmp_len;
    }

    if (mod.mcf.enable == XMEDIA_TRUE) {
        tmp_len = get_mcf_data_len();
        printf("Export MCF  data total len: %u\n", tmp_len);
        length += tmp_len;
    }

    return length;
}

xmedia_s32 pq_bin_export(bin_module_info *module, xmedia_u8 *buffer,
    xmedia_u32 total_length, xmedia_char file_name[])
{
    xmedia_s32 ret;
    xmedia_u32 tmp_len;
    FILE *fd = XMEDIA_NULL;

    fd = fopen(file_name, "wb+");
    if (fd == XMEDIA_NULL) {
        printf("pq bin file open failed.\n");
        ret = -1;
        goto err;
    }

    ret = pq_bin_data_export(module, buffer, total_length);
    if (ret != 0) {
        printf("pq_bin_data_export err(%#x)!\n", ret);
    } else {
        tmp_len = fwrite(buffer, 1, total_length, fd);
        if (tmp_len != total_length) {
            printf("write pq bin file err!\n");
            ret = -1;
            goto err;
        }

        printf("\nexport bin data success!\n");
    }

err:
    if (fd != XMEDIA_NULL) {
        fclose(fd);
    }

    return ret;
}

xmedia_s32 pq_bin_import(bin_module_info *module, xmedia_char *file_name)
{
    xmedia_s32 ret = XMEDIA_FAILURE;
    xmedia_u32 size;
    xmedia_u32 tmp_len;
    xmedia_u8 *buffer = XMEDIA_NULL;
    FILE *fd = XMEDIA_NULL;

    fd = fopen(file_name, "r");
    if (fd == XMEDIA_NULL) {
        printf("No such file.\n");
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

    ret = pq_bin_data_import(module, buffer, size);
    if (ret != XMEDIA_SUCCESS) {
        printf("pq_bin_data_import err(%#x)\n", ret);
    } else {
        printf("\nimport bin data success!\n");
    }

err:
    fclose(fd);
    free(buffer);
    buffer = XMEDIA_NULL;

    return ret;
}

xmedia_void create_file_name(xmedia_char *name, bin_module_info mod)
{
    time_t now;
    struct tm *local;
    xmedia_s32 ret;
    xmedia_char date[80];

    time(&now);
    local = localtime(&now);
    strftime(date, sizeof(date), "%Y%m%d%H%M%S", local);

    ret = sprintf(name, "PQBin_");
    if (mod.vi.enable)
        ret += sprintf(name + ret, "isp_");

    if (mod.vpss.enable)
        ret += sprintf(name + ret, "vpss_");

    if (mod.mcf.enable)
        ret += sprintf(name + ret, "mcf_");

    sprintf(name + ret, "%s.bin", date);

    return;
}

xmedia_void pq_bin_usage(xmedia_char *args)
{
    printf("\n"
           "****************************************************************************************\n"
           "Usage: %s [enable0] [enable1] [enable2] [pipe0] [pipe1] [pipe2] [ichn] [file]\n"
           "enable0:  isp enable.\n"
           "enable1:  vpss enable.\n"
           "enable2:  mcf enable\n"
           "pipe0:    vi pipe.\n"
           "pipe1:    vpss pipe.\n"
           "pipe2:    mcf pipe.\n"
           "chn:      mcf ichn.\n"
           "file:     bin data file path.\n\n"
           "e.g:\n"
           "export: %s 1 1 1 0 0 0 0\n"
           "import: %s 1 1 1 0 0 0 0 PQBin_xxx_xxx_xxx_xxx.bin\n"
           "***************************************************************************************\n"
           "\n", args, args, args);
    return;
}

xmedia_s32 cmd_args_analysis(xmedia_s32 argc, xmedia_char **argv, xmedia_u8 cmd_args[],
    bin_module_info *module)
{
    xmedia_u32 offSet = 0;
    xmedia_u32 min_num = 8;
    xmedia_u32 max_num = 9;

    if (argc < min_num || argc > max_num) {
        pq_bin_usage(argv[0]);
        return XMEDIA_FAILURE;
    }

    module->vi.enable = atoi(argv[1]);
    module->vpss.enable = atoi(argv[2]);
    module->mcf.enable = atoi(argv[3]);

    module->vi.pipe = atoi(argv[4]);
    module->vpss.pipe = atoi(argv[5]);
    module->mcf.pipe = atoi(argv[6]);
    module->mcf.ichn = atoi(argv[7]);

    *(xmedia_s32 *)(cmd_args + offSet) = module->vi.pipe;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->vpss.pipe;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->mcf.pipe;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->mcf.ichn;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->vi.enable;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->vpss.enable;
    offSet += sizeof(xmedia_s32);

    *(xmedia_s32 *)(cmd_args + offSet) = module->mcf.enable;

    return XMEDIA_SUCCESS;
}

int main(int argc, char **argv)
{
    xmedia_s32 ret;
    xmedia_u32 total_length;
    xmedia_char file_name[200];
    xmedia_u8 *buffer;
    xmedia_u8 cmd_args[64];
    bin_ops import;
    bin_module_info module = { 0 };

    if (argv[8]) {
        import = PQ_BIN_IMPORT;
    } else {
        import = PQ_BIN_EXPORT;
    }

    ret = cmd_args_analysis(argc, argv, cmd_args, &module);
    if (ret != XMEDIA_SUCCESS) {
        return ret;
    }

    (xmedia_void)pq_bin_module_init();

    if (import == PQ_BIN_IMPORT) {
        ret = pq_bin_import(&module, argv[8]);
        if (ret != XMEDIA_SUCCESS) {
            goto err;
        }
    } else if(import == PQ_BIN_EXPORT) {
        total_length = get_pq_bin_length(cmd_args);
        if(total_length <= 0) {
            (xmedia_void)pq_bin_module_exit();
            printf("total length error, must be greater the 0.\n");
            return XMEDIA_FAILURE;
        }

        buffer = (xmedia_u8 *)malloc(total_length);
        if (buffer == XMEDIA_NULL) {
            (xmedia_void)pq_bin_module_exit();
            printf("malloc err!\n");
            return XMEDIA_FAILURE;
        }

        create_file_name(&file_name[0], module);
        memset(buffer, 0, total_length);

        ret = pq_bin_export(&module, buffer, total_length, file_name);
        if (ret != XMEDIA_SUCCESS) {
            goto err;
        }
    } else {
        printf("Unsupported operation.\n");
    }

err:
    (xmedia_void)pq_bin_module_exit();

    if(import == PQ_BIN_EXPORT) {
        free(buffer);
        buffer = XMEDIA_NULL;
    }

    return ret;
}
