#ifndef IVE_TOOL_H
#define IVE_TOOL_H


#include "xmedia_ive_common.h"
#include "xmedia_ive.h"
#include "xmedia_svp_std.h"
#include "xmedia_svp_quantize.h"
#include "xmedia_sys.h"
#include <vector>
#include <string>
#include <unistd.h> 
#include "c_def.h"

using namespace std;

#define CALC_STRIDE(width, alignment)    ((width) + ((alignment) - (width) % (alignment)) % (alignment))

#ifndef ALIGN_UP
#define ALIGN_UP(value, align)    ((value+align-1) / align * align)
#endif

#ifndef ALIGN_DOWN
#define ALIGN_DOWN(value, align) (((value)/(align))*(align))
#endif

//注意:此处bgr全部是bgr planar 分离格式

//common 申请ive image
xmedia_ive_image_s make_ive_image(int width, int height, int stride, xmedia_u64 phy_addr, void* vir_addr, xmedia_ive_image_type_e image_type);

//申请ive image bgr格式
xmedia_ive_image_s malloc_ive_image_bgr(int width, int height, int stride);

//申请ive image yuv格式
xmedia_ive_image_s malloc_ive_image_yuv(int width, int height, int stride);

//申请ive image bgr带cache格式(需要和cpu交互时,刷cache方式更快)
xmedia_ive_image_s malloc_ive_image_bgr_cache(int width, int height, int stride);

//申请ive image yuv带cache格式(需要和cpu交互时,刷cache方式更快)
xmedia_ive_image_s malloc_ive_image_yuv_cache(int width, int height, int stride);

//把cache刷到ive物理地址上(保证IVE硬件访问的是最新的内容)
int flush_ive_image(xmedia_ive_image_s image);

//初始化ive image为某一个值
int memset_ive_image(xmedia_ive_image_s image, const xmedia_u64& var);

//释放ive image
void free_ive_image(xmedia_ive_image_s image);

//ive image 通过dma拷贝
int ive_dma(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image);

//ive image dma to nnie 通过dma拷贝到指定物理地址,给nnie使用
int ive_dma_to_nnie(xmedia_ive_image_s src_image, xmedia_u32 u32Stride, xmedia_u64 u64VirAddr, xmedia_u64 u64PhyAddr);

//ive image  通过dma任意抠图
// int ive_dma_roi(const xmedia_ive_image_s& ive_image, Rect roi, xmedia_ive_image_s dst_image);

//ive image bgr 通过dma向外pad, 预先分配好dst_image的宽高,通过roi dma实现
int ive_dma_bgr_pad(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image, const int& top, const int& bottom, const int& left, const int& right);

//ive image resize 支持最大分辨率1920*1920
int ive_resize_image(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image);

//ive image 批量resize 支持最大分辨率1920*1920
int ive_resize_image_all(std::vector<xmedia_ive_image_s>& src_image, std::vector<xmedia_ive_image_s>& dst_image);

//ive image resize 先抠图(内部会宽高以2对齐)再resize, 支持最大分辨率1920*1920
// int roi_and_resize(xmedia_ive_image_s ive_image, cv::Rect roi, xmedia_ive_image_s dst_image);

//ive image resize 先抠图(代码内部扣正方形)再resize, 支持最大分辨率1920*1920
// int crop_and_resize(xmedia_ive_image_s ive_image, cv::Rect& roi, xmedia_ive_image_s dst_image);

//ive image 批量resize 先抠图(代码内部扣正方形)再resize, 支持最大分辨率1920*1920
// int crop_and_resize_all(xmedia_ive_image_s ive_image, vector<cv::Rect> rois, std::vector<xmedia_ive_image_s>& dst_images);

//ive image csc  支持最大分辨率1920*1920
int ive_csc_image_yuv2bgr(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image);
//ive 做仿射变换 支持U8C1 U8C3_PLANNAR  YUV420SP
int ive_affine_trans(xmedia_ive_image_s pstSrcBgr, xmedia_ive_image_s pstDestBgr, float* points_from, float* points_to);

// void mapping_to_image(cv::Rect rect, int width, int height, std::vector<cv::Point>& points);
// void mapping_rect(cv::Rect src, int src_width, int src_height, int dst_width, int dst_height, cv::Rect& dst);

int min(int a, int b);
int max(int a, int b);


xmedia_ive_image_s FRAME_TO_IVE_IMAGE(const xmedia_video_frame_info& frame, xmedia_u64 &viraddr);

// FACE_IMAGE_S IVE_IMAGE_TO_FACE_IMAGE(const xmedia_ive_image_s& image);
// xmedia_ive_image_s FACE_IMAGE_TO_IVE_IMAGE(const FACE_IMAGE_S& image);


#endif