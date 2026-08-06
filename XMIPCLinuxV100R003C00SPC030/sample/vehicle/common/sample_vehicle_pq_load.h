#ifndef __SAMPLE_VEHICLE_PQ_LOAD_H__
#define __SAMPLE_VEHICLE_PQ_LOAD_H__

#define SAMPLE_VCL_MAGIC_DATA_LEN 16

typedef struct vi_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
} sample_vcl_bin_vi_info;

typedef struct vpss_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
} sample_vcl_bin_vpss_info;

typedef struct mcf_info {
    xmedia_s32 enable;
    xmedia_s32 pipe;
    xmedia_s32 ichn;
} sample_vcl_bin_mcf_info;

typedef struct module_info {
    sample_vcl_bin_vi_info vi;
    sample_vcl_bin_vpss_info vpss;
    sample_vcl_bin_mcf_info mcf;
} sample_vcl_bin_module_info;

static const xmedia_u8 sample_vcl_magic_isp[SAMPLE_VCL_MAGIC_DATA_LEN] = "ISP_BIN";
static const xmedia_u8 sample_vcl_magic_vpss[SAMPLE_VCL_MAGIC_DATA_LEN] = "VPSS_BIN";
static const xmedia_u8 sample_vcl_magic_mcf[SAMPLE_VCL_MAGIC_DATA_LEN] = "MCF_BIN";

xmedia_s32 sample_vcl_pq_bin_import(sample_vcl_bin_module_info *module, xmedia_char *file_name);

#endif // __SAMPLE_VEHICLE_PQ_LOAD_H__
