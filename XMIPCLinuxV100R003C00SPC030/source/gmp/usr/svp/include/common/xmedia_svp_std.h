#ifndef __XMEDIA_SVP_STD_H__
#define __XMEDIA_SVP_STD_H__

#include <sys/stat.h>
#include "mkp_npu.h"
#include "xmedia_svp.h"
#include "xmedia_mmz.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef xmedia_s32 (*xmedia_svp_mod_init)(xmedia_void *handle, const xmedia_svp_modules *model);
typedef xmedia_s32 (*xmedia_svp_mod_deinit)(xmedia_void *handle);
typedef xmedia_s32 (*xmedia_svp_mod_process)(xmedia_void *handle, const xmedia_svp_input_image *image,
                                                        xmedia_svp_detect_result_info *result);
typedef xmedia_s32 (*xmedia_svp_mod_setattr)(xmedia_void *handle, const xmedia_svp_detect_base_attr *attr);
typedef xmedia_s32 (*xmedia_svp_mod_getattr)(xmedia_void *handle, xmedia_svp_detect_base_attr *attr);

typedef struct {
    xmedia_void *param;
    xmedia_svp_alg_type type;
    xmedia_svp_mod_init init;
    xmedia_svp_mod_deinit deinit;
    xmedia_svp_mod_process process;
    xmedia_svp_mod_setattr set_attr;
    xmedia_svp_mod_getattr get_attr;
} xmedia_svp_base_module;


typedef xmedia_s32 (*xmedia_svp_complex_mod_init)(xmedia_void *handle, const xmedia_svp_fva_model *model);
typedef xmedia_s32 (*xmedia_svp_complex_mod_deinit)(xmedia_void *handle);
typedef xmedia_s32 (*xmedia_svp_complex_mod_process)(xmedia_void *handle, const xmedia_svp_complex_input *image,
                                                        xmedia_svp_fva_result_info *result);
typedef xmedia_s32 (*xmedia_svp_complex_mod_setattr)(xmedia_void *handle, const xmedia_svp_detect_base_attr *attr);
typedef xmedia_s32 (*xmedia_svp_complex_mod_getattr)(xmedia_void *handle, xmedia_svp_detect_base_attr *attr);

typedef struct {
    xmedia_void *param;
    xmedia_svp_alg_type type;
    xmedia_svp_complex_mod_init init;
    xmedia_svp_complex_mod_deinit deinit;
    xmedia_svp_complex_mod_process process;
    xmedia_svp_complex_mod_setattr set_attr;
    xmedia_svp_complex_mod_getattr get_attr;
} xmedia_svp_complex_module;

#define CHECK_SVP_COND_GOTO_ERROR(cond, label, ...)         \
    do {                                                    \
        if (cond) {                                         \
            SVP_TRACE(MODULE_DBG_ERR, __VA_ARGS__);         \
            goto label;                                     \
        }                                                   \
    } while(0);                                             \

#define CHECK_SVP_COND_RETURN_ERROR(cond, ...)              \
    do {                                                    \
        if (cond) {                                         \
            SVP_TRACE(MODULE_DBG_ERR, __VA_ARGS__);         \
            return XMEDIA_FAILURE;                          \
        }                                                   \
    } while(0);                                             \


#define CHECK_CALLOC_RETURN_ERROR(a)                        \
    if (NULL == a) {                                        \
        SVP_TRACE(MODULE_DBG_ERR, "out of memory\n");       \
        return XMEDIA_FAILURE;                              \
    }

#define CHECK_CALLOC_RETURN_NULL(a)                         \
    if (NULL == a) {                                        \
        SVP_TRACE(MODULE_DBG_ERR, "out of memory\n");       \
        return NULL;                                        \
    }

#define CHECK_CALLOC_RETURN_VOID(a)                         \
    if (NULL == a) {                                        \
        SVP_TRACE(MODULE_DBG_ERR, "out of memory\n");       \
        return;                                             \
    }

#define CHECK_CALLOC_GOTO_ERROR(a, label)                   \
    do {                                                    \
        if (a == NULL) {                                    \
            SVP_TRACE(MODULE_DBG_ERR, "out of memory\n");   \
            goto label;                                     \
        }                                                   \
    } while(0)

#define CFREE(a)  \
    if (a) {      \
        free(a);  \
        a = NULL; \
    }

#define STD_MAX(a, b) ((a) > (b) ? (a) : (b))
#define STD_MIN(a, b) ((a) > (b) ? (b) : (a))


static __inline__ xmedia_s32 check_file_exist(xmedia_char *filepath)
{
    struct stat file_stat;

    if (stat(filepath, &file_stat) != 0) {
        SVP_TRACE(MODULE_DBG_ERR, "error, model file path err or not exist\n");
            return XMEDIA_FAILURE;
    }
    return XMEDIA_SUCCESS;
}


static __inline__ xmedia_s32 svp_mmz_alloc_and_map(const xmedia_char *mmz_name, xmedia_char *buf_name,
                                                   xmedia_u64 *phy_addr, xmedia_void **virt_addr, xmedia_u32 size)
{
    *phy_addr = xmedia_mmz_alloc(mmz_name, buf_name, size);
    if (*phy_addr != XMEDIA_NULL) {
        *virt_addr = xmedia_mmz_map(*phy_addr, size, XMEDIA_FALSE);
        if (*virt_addr == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_mmz_map filed, size %d \n", size);
                xmedia_mmz_free(*phy_addr);
                return XMEDIA_FAILURE;
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_mmz_alloc filed, size %d \n", size);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

static __inline__ xmedia_s32 svp_mmz_alloc_and_map_cache(const xmedia_char *mmz_name, xmedia_char *buf_name,
                                                   xmedia_u64 *phy_addr, xmedia_void **virt_addr, xmedia_u32 size)
{
    *phy_addr = xmedia_mmz_alloc(mmz_name, buf_name, size);
    if (*phy_addr != XMEDIA_NULL) {
        *virt_addr = xmedia_mmz_map(*phy_addr, size, XMEDIA_TRUE);
        if (*virt_addr == XMEDIA_NULL) {
            SVP_TRACE(MODULE_DBG_ERR,"xmedia_mmz_map filed, size %d \n", size);
                xmedia_mmz_free(*phy_addr);
                return XMEDIA_FAILURE;
        }
    } else {
        SVP_TRACE(MODULE_DBG_ERR,"xmedia_mmz_alloc filed, size %d \n", size);
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;    
}

static __inline__ xmedia_void svp_mmz_unmap_and_free(xmedia_u64 phy_addr, xmedia_void *virt_addr)
{

    if (virt_addr != XMEDIA_NULL) {
        xmedia_mmz_unmap(virt_addr);
    }
    xmedia_mmz_free(phy_addr);
}

#ifdef __cplusplus
}
#endif

#endif
