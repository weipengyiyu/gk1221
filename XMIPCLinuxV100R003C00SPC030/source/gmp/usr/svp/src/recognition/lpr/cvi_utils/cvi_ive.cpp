#include "cvi_ive.h"
#include "xmedia_vgs.h"
#include <sys/time.h>
#include <mutex>
#include "xmedia_mmz.h"
#include "xmedia_cl_common.h"
using namespace std;

static xmedia_s32 XMEDIA_API_SYS_MmzAlloc_Cached(xmedia_u64 *pu64PhyAddr,
                                          xmedia_void **ppVirAddr,
                                          const xmedia_char *strMmb,
                                          const xmedia_char *strZone,
                                          xmedia_u32 u32Len)
{
    *pu64PhyAddr = xmedia_mmz_alloc(strZone, strMmb, u32Len);
    if (*pu64PhyAddr == 0) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    *ppVirAddr = xmedia_mmz_map(*pu64PhyAddr, u32Len, XMEDIA_TRUE);
    if (*ppVirAddr == NULL) {
        return XMEDIA_CL_OUT_OF_HOST_MEMORY;
    }

    return XMEDIA_CL_SUCCESS;
}

static xmedia_s32 XMEDIA_API_SYS_MmzFree(xmedia_u64 u64PhyAddr, xmedia_void *pVirAddr)
{
    xmedia_cl_s32 ret;

    ret = xmedia_mmz_unmap(pVirAddr);
    if (ret != XMEDIA_CL_SUCCESS) {
        return -1;
    }

    return xmedia_mmz_free(u64PhyAddr);
}


xmedia_ive_image_s make_ive_image(int width, int height, int stride, xmedia_u64 phy_addr, void* vir_addr, xmedia_ive_image_type_e image_type)
{
    xmedia_ive_image_s image;
    image.en_type = image_type;
    image.u32width = width;
    image.u32height = height;
    image.au64phyaddr[0] = phy_addr;
    image.au64viraddr[0] = (xmedia_u64)vir_addr;
    image.au32stride[0] = stride;
    if(image_type == XMEDIA_IVE_IMAGE_TYPE_YUV420SP)
    {    
        image.au64phyaddr[1] = phy_addr + stride * height;
        image.au64viraddr[1] = (xmedia_u64)vir_addr + stride * height;
        image.au32stride[1] = stride;
        image.au64phyaddr[2] = 0;
        image.au64viraddr[2] = 0;
        image.au32stride[2] = 0;
    }
    else if(image_type == XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR)
    {
      image.au64phyaddr[1] = phy_addr + stride * height;
      image.au64viraddr[1] = (xmedia_u64)vir_addr + stride * height;
      image.au32stride[1] = stride;
      image.au64phyaddr[2] = phy_addr + stride * height * 2;
      image.au64viraddr[2] = (xmedia_u64)vir_addr + stride * height * 2;
      image.au32stride[2] = stride;
    }
    else if(image_type == XMEDIA_IVE_IMAGE_TYPE_U8C3_PACKAGE || image_type == XMEDIA_IVE_IMAGE_TYPE_U8C1)
    {
      image.au64phyaddr[1] = 0;
      image.au64viraddr[1] = 0;
      image.au32stride[1] = 0;
      image.au64phyaddr[2] = 0;
      image.au64viraddr[2] = 0;
      image.au32stride[2] = 0;
    }
    return image;
}


xmedia_ive_image_s malloc_ive_image_bgr(int width, int height, int stride)
{
  	xmedia_u64 pu64phyaddrSrc = 0;
	xmedia_void* ppVirAddrSrc = NULL;
    xmedia_char *buf_name = (xmedia_char *)"malloc_ive_imge_bgr_buf";
    xmedia_u32 s32Ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &pu64phyaddrSrc,
                                             &ppVirAddrSrc, stride * height * 3);
	if(s32Ret != XMEDIA_SUCCESS)
		printf("Alloc Ive Memory Failed: %x\n", s32Ret);

  	return make_ive_image(width, height, stride, pu64phyaddrSrc, ppVirAddrSrc, XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR);
}

xmedia_ive_image_s malloc_ive_image_yuv(int width, int height, int stride)
{
  	xmedia_u64 pu64phyaddrSrc = 0;
	xmedia_void* ppVirAddrSrc = NULL;
    xmedia_char *buf_name = (xmedia_char *)"malloc_ive_image_yuv_buf";
    xmedia_u32 s32Ret = svp_mmz_alloc_and_map(XMEDIA_NULL, buf_name, &pu64phyaddrSrc,
                                             &ppVirAddrSrc, stride * height * 3 / 2);
	if(s32Ret != XMEDIA_SUCCESS)
		printf("Alloc Ive Memory Failed: %x\n", s32Ret);

  	return make_ive_image(width, height, stride, pu64phyaddrSrc, ppVirAddrSrc, XMEDIA_IVE_IMAGE_TYPE_YUV420SP);
}

xmedia_ive_image_s malloc_ive_image_bgr_cache(int width, int height, int stride)
{
  	xmedia_u64 pu64phyaddrSrc = 0;
	xmedia_void* ppVirAddrSrc = NULL;
	xmedia_u32 s32Ret = XMEDIA_API_SYS_MmzAlloc_Cached(&pu64phyaddrSrc, &ppVirAddrSrc, NULL, NULL, stride * height * 3);
	if(s32Ret != XMEDIA_SUCCESS)
		printf("Alloc Ive Cache Memory Failed: %x\n", s32Ret);

  	return make_ive_image(width, height, stride, pu64phyaddrSrc, ppVirAddrSrc, XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR);
}

xmedia_ive_image_s malloc_ive_image_yuv_cache(int width, int height, int stride)
{
  	xmedia_u64 pu64phyaddrSrc = 0;
	xmedia_void* ppVirAddrSrc = NULL;
	xmedia_u32 s32Ret = XMEDIA_API_SYS_MmzAlloc_Cached(&pu64phyaddrSrc, &ppVirAddrSrc, NULL, NULL, stride * height * 3 / 2);
	if(s32Ret != XMEDIA_SUCCESS)
		printf("Alloc Ive Cache Memory Failed: %x\n", s32Ret);

  	return make_ive_image(width, height, stride, pu64phyaddrSrc, ppVirAddrSrc, XMEDIA_IVE_IMAGE_TYPE_YUV420SP);
}

int flush_ive_image(xmedia_ive_image_s image)
{
	xmedia_u32 u32Size = 0;
	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PACKAGE == image.en_type|| XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == image.en_type)
	{
		u32Size = image.au32stride[0]*image.u32height*3;
	}else if(XMEDIA_IVE_IMAGE_TYPE_U8C1 == image.en_type)
	{
		u32Size = image.au32stride[0]*image.u32height;
	}else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == image.en_type)
	{
		u32Size = image.au32stride[0]*image.u32height * 3 /2;
	}else{
		printf("[%s][FAILED] flush_ive_image_bgr not support en_type, file:%s, line:%d\n", __func__, __FILE__, __LINE__);
		return -1;
	}

	xmedia_u32 s32Ret = xmedia_mmz_flush_cache(image.au64phyaddr[0], &image.au64viraddr[0], u32Size);;

	return s32Ret;
}

int memset_ive_image(xmedia_ive_image_s image, const xmedia_u64& var)
{
	//暂时没有处理高超过1080的情况
	xmedia_u32 s32Ret;
	xmedia_ive_src_data_s stSrcData;
	xmedia_ive_dma_ctrl_s stDmaCtrl;
	xmedia_ive_handle pIveHandle;
	stDmaCtrl.en_mode = XMEDIA_IVE_DMA_MODE_SET_3BYTE;//IVE_DMA_MODE_SET_8BYTE;
	stDmaCtrl.u64_val = var;
	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == image.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C3_PACKAGE == image.en_type)
	{

		stSrcData.u64viraddr = image.au64viraddr[0];
		stSrcData.u64phyaddr = image.au64phyaddr[0];
		stSrcData.u32width  = image.u32width*3; //因为限制高1080,本应该高乘3，变相使用宽和stride乘3来实现
		stSrcData.u32height = image.u32height;
		stSrcData.u32stride = image.au32stride[0]*3;
		// printf("w:%d,h:%d,s:%d\n", stSrcData.u32width, stSrcData.u32height, stSrcData.u32stride);
		
	}else if(XMEDIA_IVE_IMAGE_TYPE_U8C1 == image.en_type)
	{
		stSrcData.u64viraddr = image.au64viraddr[0];
		stSrcData.u64phyaddr = image.au64phyaddr[0];
		stSrcData.u32width  = image.u32width;
		stSrcData.u32height = image.u32height;
		stSrcData.u32stride = image.au32stride[0];
		// printf("w:%d,h:%d,s:%d\n", stSrcData.u32width, stSrcData.u32height, stSrcData.u32stride);
	}else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == image.en_type)
	{
		stSrcData.u64viraddr = image.au64viraddr[0];
		stSrcData.u64phyaddr = image.au64phyaddr[0];
		stSrcData.u32width  = image.u32width;
		stSrcData.u32height = image.u32height* 3 / 2;//如果乘出来高>1080 可以用宽来实现,如果宽乘出来也超了,可以分区实现
		stSrcData.u32stride = image.au32stride[0];
		// printf("w:%d,h:%d,s:%d\n", stSrcData.u32width, stSrcData.u32height, stSrcData.u32stride);
	}else{
		printf("[%s][FAILED] memset_ive_image not support en_type, file:%s, line:%d\n", __func__, __FILE__, __LINE__);
		return -1;
	}
	
	// struct timeval t0, t1;
	// gettimeofday(&t0, NULL);
	s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, NULL, &stDmaCtrl, XMEDIA_TRUE);
	if (s32Ret != XMEDIA_SUCCESS) 
	{
		printf("[%s][FAILED] xmedia_ive_dma fail,Error(%#x), file:%s, line:%d\n", __func__, s32Ret, __FILE__, __LINE__);
		return s32Ret;
	}
	xmedia_bool pbFinish = XMEDIA_FALSE;
	s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
	while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	{
		usleep(100);
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		if (s32Ret != XMEDIA_SUCCESS) 
		{
			printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
			return s32Ret;
		}
	}
	// gettimeofday(&t1, NULL);
	// printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
	//printf("dma copy success.\n");
	return 0;

}

void free_ive_image(xmedia_ive_image_s image)
{
	xmedia_u32 sRet = XMEDIA_API_SYS_MmzFree(image.au64phyaddr[0], (void*)(image.au64viraddr[0]));
	if(sRet != XMEDIA_SUCCESS)
	{
		printf("Free Ive Memory Failed, ret: %d\n", sRet);
	}
}

int ive_dma(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image)
{
	xmedia_u32 s32Ret;
	xmedia_ive_src_data_s stSrcData;
	xmedia_ive_dst_data_s stDstData;
	xmedia_ive_dma_ctrl_s stDmaCtrl;
	xmedia_ive_handle pIveHandle;
	stDmaCtrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;

	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == src_image.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type)
	{
		int loop = XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type ? 1 : 3;
		for(int i = 0; i < loop; i++)
		{
			stSrcData.u64viraddr = src_image.au64viraddr[i];
			stSrcData.u64phyaddr = src_image.au64phyaddr[i];
			stSrcData.u32width  = src_image.u32width;
			stSrcData.u32height = src_image.u32height;
			stSrcData.u32stride = src_image.au32stride[i];

			stDstData.u64viraddr = dst_image.au64viraddr[i];
			stDstData.u64phyaddr = dst_image.au64phyaddr[i];
			stDstData.u32width  = dst_image.u32width;
			stDstData.u32height = dst_image.u32height;
			stDstData.u32stride = dst_image.au32stride[i];

		#if 0
			printf("stSrcData.u64viraddr: %lld\n", stSrcData.u64viraddr);
			printf("stSrcData.u64phyaddr: %lld\n", stSrcData.u64phyaddr);
			printf("stSrcData.u32width: %d\n", stSrcData.u32width);
			printf("stSrcData.u32height: %d\n", stSrcData.u32height);
			printf("stSrcData.u32stride: %d\n", stSrcData.u32stride);
			
			printf("stDstData.u64viraddr: %lld\n", stDstData.u64viraddr);
			printf("stDstData.u64phyaddr: %lld\n", stDstData.u64phyaddr);
			printf("stDstData.u32width: %d\n", stDstData.u32width);
			printf("stDstData.u32height: %d\n", stDstData.u32height);
			printf("stDstData.u32stride: %d\n", stDstData.u32stride);
		#endif
			//struct timeval t0, t1;
			//gettimeofday(&t0, NULL);
			s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("[%s][FAILED] xmedia_ive_dma bgr planner fail,Error(%#x), file:%s, line:%d\n", __func__, s32Ret, __FILE__, __LINE__);
				return -1;
			}
			xmedia_bool pbFinish = XMEDIA_FALSE;
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
			{
				usleep(100);
				s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
				if (s32Ret != XMEDIA_SUCCESS) 
				{
					printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
					return s32Ret;
				}
			}
			//gettimeofday(&t1, NULL);
			//printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
		}
	}
	else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == src_image.en_type)
	{
		for(int i = 0; i < 2; i++)
		{
			stSrcData.u64viraddr = src_image.au64viraddr[i];
			stSrcData.u64phyaddr = src_image.au64phyaddr[i];
			stSrcData.u32width  = src_image.u32width;
			stSrcData.u32height = i < 1 ? src_image.u32height : src_image.u32height / 2;
			stSrcData.u32stride = src_image.au32stride[i];

			stDstData.u64viraddr = dst_image.au64viraddr[i];
			stDstData.u64phyaddr = dst_image.au64phyaddr[i];
			stDstData.u32width  = dst_image.u32width;
			stDstData.u32height = i < 1 ? dst_image.u32height : dst_image.u32height / 2; //UV只有一半
			stDstData.u32stride = dst_image.au32stride[i];

			//struct timeval t0, t1;
			//gettimeofday(&t0, NULL);
			s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("[%s][FAILED] xmedia_ive_dma yuv420sp fail,Error(%#x), file:%s, line:%d\n", __func__, s32Ret, __FILE__, __LINE__);
				return -1;
			}
			xmedia_bool pbFinish = XMEDIA_FALSE;
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
			{
				usleep(100);
				s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
				if (s32Ret != XMEDIA_SUCCESS) 
				{
					printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
					return s32Ret;
				}
			}
			//gettimeofday(&t1, NULL);
			//printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
		}
	}else{
		printf("[%s][FAILED] ive_dma not support en_type, file:%s, line:%d\n", __func__, __FILE__, __LINE__);
		return -1;
	}
	
	
	//printf("dma copy BGR success.\n");
	return 0;
}

int ive_dma_to_nnie(xmedia_ive_image_s src_image, xmedia_u32 u32stride, xmedia_u64 u64viraddr, xmedia_u64 u64phyaddr)
{
	xmedia_u32 s32Ret;
    xmedia_ive_src_data_s stSrcData;
    xmedia_ive_dst_data_s stDstData;
    xmedia_ive_dma_ctrl_s stDmaCtrl;
    xmedia_ive_handle pIveHandle;
    stDmaCtrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;

    // for(int i = 0; i < 3; i++)
    // {
    //     stSrcData.u64viraddr = src_image.au64viraddr[i];
    //     stSrcData.u64phyaddr = src_image.au64phyaddr[i];
    //     stSrcData.u32width  = src_image.u32width;
    //     stSrcData.u32height = src_image.u32height;
    //     stSrcData.u32stride = src_image.au32stride[i];

    //     stDstData.u64viraddr = u64viraddr + i * stSrcData.u32height * u32stride;
    //     stDstData.u64phyaddr = u64phyaddr + i * stSrcData.u32height * u32stride;
    //     stDstData.u32width  = stSrcData.u32width;
    //     stDstData.u32height = stSrcData.u32height;
    //     stDstData.u32stride = u32stride;

    // #if 0
    //     printf("stSrcData.u64viraddr: %lld\n", stSrcData.u64viraddr);
    //     printf("stSrcData.u64phyaddr: %lld\n", stSrcData.u64phyaddr);
    //     printf("stSrcData.u32width: %d\n", stSrcData.u32width);
    //     printf("stSrcData.u32height: %d\n", stSrcData.u32height);
    //     printf("stSrcData.u32stride: %d\n", stSrcData.u32stride);
        
    //     printf("stDstData.u64viraddr: %lld\n", stDstData.u64viraddr);
    //     printf("stDstData.u64phyaddr: %lld\n", stDstData.u64phyaddr);
    //     printf("stDstData.u32width: %d\n", stDstData.u32width);
    //     printf("stDstData.u32height: %d\n", stDstData.u32height);
    //     printf("stDstData.u32stride: %d\n", stDstData.u32stride);
    // #endif
    //     //struct timeval t0, t1;
    //     //gettimeofday(&t0, NULL);
    //     s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
    //     if (s32Ret != XMEDIA_SUCCESS) 
    //     {
    //     printf("[%s][FAILED] ive_dma_bgr Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
    //     return -1;
    //     }
    //     xmedia_bool pbFinish = XMEDIA_FALSE;
    //     s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
	// 	while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	// 	{
	// 		usleep(100);
	// 		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);xmedia_ive_dma
	// 		if (s32Ret != XMEDIA_SUCCESS) 
	// 		{
	// 			printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
	// 			return s32Ret;
	// 		}
	// 	}

    //     //gettimeofday(&t1, NULL);
    //     //printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
    // }
	

	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == src_image.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type)
	{
		int loop = XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type ? 1 : 3;
		for(int i = 0; i < loop; i++)
		{
			stSrcData.u64viraddr = src_image.au64viraddr[i];
			stSrcData.u64phyaddr = src_image.au64phyaddr[i];
			stSrcData.u32width  = src_image.u32width;
			stSrcData.u32height = src_image.u32height;
			stSrcData.u32stride = src_image.au32stride[i];

			stDstData.u64viraddr = u64viraddr + i * stSrcData.u32height * u32stride;
			stDstData.u64phyaddr = u64phyaddr + i * stSrcData.u32height * u32stride;
			stDstData.u32width  = stSrcData.u32width;
			stDstData.u32height = stSrcData.u32height;
			stDstData.u32stride = u32stride;
			//struct timeval t0, t1;
			//gettimeofday(&t0, NULL);
			s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("[%s][FAILED] xmedia_ive_dma bgr planner fail,Error(%#x), file:%s, line:%d\n", __func__, s32Ret, __FILE__, __LINE__);
				return -1;
			}
			xmedia_bool pbFinish = XMEDIA_FALSE;
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
			{
				usleep(100);
				s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
				if (s32Ret != XMEDIA_SUCCESS) 
				{
					printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
					return s32Ret;
				}
			}
			//gettimeofday(&t1, NULL);
			//printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
		}
	}
	else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == src_image.en_type)
	{
		for(int i = 0; i < 2; i++)
		{
			stSrcData.u64viraddr = src_image.au64viraddr[i];
			stSrcData.u64phyaddr = src_image.au64phyaddr[i];
			stSrcData.u32width  = src_image.u32width;
			stSrcData.u32height = i < 1 ? src_image.u32height : src_image.u32height / 2; //UV只有一半
			stSrcData.u32stride = src_image.au32stride[i];
			// printf("w:%d,h:%d,s:%d,s:%d\n",stSrcData.u32width,stSrcData.u32height,stSrcData.u32stride,u32stride);
			stDstData.u64viraddr = u64viraddr + i * src_image.u32height * u32stride;
			stDstData.u64phyaddr = u64phyaddr + i * src_image.u32height * u32stride;
			stDstData.u32width  = stSrcData.u32width;
			stDstData.u32height = stSrcData.u32height;
			stDstData.u32stride = u32stride;

			//struct timeval t0, t1;
			//gettimeofday(&t0, NULL);
			s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("[%s][FAILED] xmedia_ive_dma yuv420sp fail,Error(%#x), file:%s, line:%d\n", __func__, s32Ret, __FILE__, __LINE__);
				return -1;
			}
			xmedia_bool pbFinish = XMEDIA_FALSE;
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
			{
				usleep(100);
				s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
				if (s32Ret != XMEDIA_SUCCESS) 
				{
					printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
					return s32Ret;
				}
			}
			//gettimeofday(&t1, NULL);
			//printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
		}
	}else{
		printf("[%s][FAILED] ive_dma_to_nnie not support en_type, file:%s, line:%d\n", __func__, __FILE__, __LINE__);
		return -1;
	}
    
    //printf("dma copy BGR success.\n");
    return 0;
}

int ive_dma_bgr_pad(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image, const int& top, const int& bottom, const int& left, const int& right)
{
	xmedia_u32 s32Ret;
	xmedia_ive_src_data_s stSrcData;
	xmedia_ive_dst_data_s stDstData;
	xmedia_ive_dma_ctrl_s stDmaCtrl;
	xmedia_ive_handle pIveHandle;
	stDmaCtrl.en_mode = XMEDIA_IVE_DMA_MODE_DIRECT_COPY;

	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == src_image.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type)
	{
		int loop = XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type ? 1 : 3;
		for(int i = 0; i < loop; i++)
		{
			stSrcData.u64viraddr = src_image.au64viraddr[i];
			stSrcData.u64phyaddr = src_image.au64phyaddr[i];
			stSrcData.u32width  = src_image.u32width;
			stSrcData.u32height = src_image.u32height;
			stSrcData.u32stride = src_image.au32stride[i];

			stDstData.u64viraddr = dst_image.au64viraddr[i] + (dst_image.au32stride[i] * top + left);
			stDstData.u64phyaddr = dst_image.au64phyaddr[i] + (dst_image.au32stride[i] * top + left);
			stDstData.u32width  = stSrcData.u32width;
			stDstData.u32height = stSrcData.u32height;
			stDstData.u32stride = dst_image.au32stride[i];

			//struct timeval t0, t1;
			//gettimeofday(&t0, NULL);
			s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
			printf("[%s][FAILED] ive_dma_bgr Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
			return -1;
			}
			xmedia_bool pbFinish = XMEDIA_FALSE;
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
			{
				usleep(100);
				s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
				if (s32Ret != XMEDIA_SUCCESS) 
				{
					printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
					return s32Ret;
				}
			}
			//gettimeofday(&t1, NULL);
			//printf("===========dma: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
		}
	}else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == src_image.en_type)
	{
		//YYYY------------
		stSrcData.u64viraddr = src_image.au64viraddr[0];
		stSrcData.u64phyaddr = src_image.au64phyaddr[0];
		stSrcData.u32width  = src_image.u32width;
		stSrcData.u32height = src_image.u32height;
		stSrcData.u32stride = src_image.au32stride[0];

		stDstData.u64viraddr = dst_image.au64viraddr[0] + (dst_image.au32stride[0] * top + left);
		stDstData.u64phyaddr = dst_image.au64phyaddr[0] + (dst_image.au32stride[0] * top + left);
		stDstData.u32width  = stSrcData.u32width;
		stDstData.u32height = stSrcData.u32height;
		stDstData.u32stride = dst_image.au32stride[0];

		//struct timeval t0, t1;
		//gettimeofday(&t0, NULL);
		s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
		if (s32Ret != XMEDIA_SUCCESS) 
		{
		printf("[%s][FAILED] ive_dma_bgr Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
		return -1;
		}
		xmedia_bool pbFinish = XMEDIA_FALSE;
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
		{
			usleep(100);
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
				return s32Ret;
			}
		}

		//UVUV------------
		stSrcData.u64viraddr = src_image.au64viraddr[1];
		stSrcData.u64phyaddr = src_image.au64phyaddr[1];
		stSrcData.u32width  = src_image.u32width;
		stSrcData.u32height = src_image.u32height;
		stSrcData.u32stride = src_image.au32stride[1];

		stDstData.u64viraddr = dst_image.au64viraddr[1] + (dst_image.au32stride[1] * top / 2 + left);
		stDstData.u64phyaddr = dst_image.au64phyaddr[1] + (dst_image.au32stride[1] * top / 2 + left);
		stDstData.u32width  = stSrcData.u32width;
		stDstData.u32height = stSrcData.u32height / 2;
		stDstData.u32stride = dst_image.au32stride[1];

		//struct timeval t0, t1;
		//gettimeofday(&t0, NULL);
		s32Ret = xmedia_ive_dma(&pIveHandle, &stSrcData, &stDstData, &stDmaCtrl, XMEDIA_TRUE);
		if (s32Ret != XMEDIA_SUCCESS) 
		{
		printf("[%s][FAILED] ive_dma_bgr Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
		return -1;
		}
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
		{
			usleep(100);
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
				return s32Ret;
			}
		}
	}
	
	return 0;
}

/*
int ive_resize_image(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image)
{
	// struct timeval t0, t1;
	// gettimeofday(&t0, NULL);
	xmedia_u32 s32Ret = XMEDIA_SUCCESS;

	if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == src_image.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C1 == src_image.en_type)
	{
		//缩放需要的额外内存
		xmedia_u64 pu64phyaddrResize = 0;
		xmedia_void* ppVirAddrResize = NULL;
		xmedia_ive_resize_ctrl_s pstResizeCtrl;
		
		s32Ret = XMEDIA_API_SYS_MmzAlloc(&pu64phyaddrResize, &ppVirAddrResize, NULL, NULL, 1024);
		if(s32Ret == XMEDIA_SUCCESS)
			;//printf("Alloc Resize Memory Successed. %p, %p\n", ppVirAddrResize, pu64phyaddrResize);
		else
			printf("Alloc Resize Memory Failed.\n");

		pstResizeCtrl.en_mode = XMEDIA_IVE_RESIZE_MODE_LINEAR;
		pstResizeCtrl.stmem.u64phyaddr = pu64phyaddrResize;//25 * U8C1_NUM + 49 * (pstResizeCtrl->u16Num – U8C1_NUM);
		pstResizeCtrl.stmem.u64viraddr = (xmedia_u64)ppVirAddrResize;
		pstResizeCtrl.stmem.u32size = 25 * 1024;
		xmedia_ive_handle pIveHandle;

		if(src_image.u32height > 1080)
		{
			xmedia_ive_image_s  tmp_src_image[2];
			tmp_src_image[0].en_type = src_image.en_type;
			tmp_src_image[0].u32width = src_image.u32width;
			tmp_src_image[0].u32height = 1080;
			for(int k=0; k<3; k++)
			{
				tmp_src_image[0].au32stride[k] = src_image.au32stride[k];
				tmp_src_image[0].au64viraddr[k] = src_image.au64viraddr[k];
				tmp_src_image[0].au64phyaddr[k] = src_image.au64phyaddr[k];
			}

			tmp_src_image[1].en_type = src_image.en_type;
			tmp_src_image[1].u32width = src_image.u32width;
			tmp_src_image[1].u32height = src_image.u32height - 1080;
			for(int k=0; k<3; k++)
			{
				tmp_src_image[1].au32stride[k] = src_image.au32stride[k];
				tmp_src_image[1].au64viraddr[k] = src_image.au64viraddr[k] + tmp_src_image[0].au32stride[k]*tmp_src_image[0].u32height;
				tmp_src_image[1].au64phyaddr[k] = src_image.au64phyaddr[k] + tmp_src_image[0].au32stride[k]*tmp_src_image[0].u32height;
			}
			
			int cut_dis_h = CALC_STRIDE(int(1080.f / src_image.u32height * dst_image.u32height), 2);
			// printf("cut_dis_h:%d\n", cut_dis_h);
			xmedia_ive_image_s  tmp_dst_image[2];
			tmp_dst_image[0].en_type = dst_image.en_type;
			tmp_dst_image[0].u32width = dst_image.u32width;
			tmp_dst_image[0].u32height = cut_dis_h;
			for(int k=0; k<3; k++)
			{
				tmp_dst_image[0].au32stride[k] = dst_image.au32stride[k];
				tmp_dst_image[0].au64viraddr[k] = dst_image.au64viraddr[k];
				tmp_dst_image[0].au64phyaddr[k] = dst_image.au64phyaddr[k];
			}

			tmp_dst_image[1].en_type = dst_image.en_type;
			tmp_dst_image[1].u32width = dst_image.u32width;
			tmp_dst_image[1].u32height = dst_image.u32height - cut_dis_h;
			for(int k=0; k<3; k++)
			{
				tmp_dst_image[1].au32stride[k] = dst_image.au32stride[k];
				tmp_dst_image[1].au64viraddr[k] = dst_image.au64viraddr[k] + tmp_dst_image[0].au32stride[k]*tmp_dst_image[0].u32height;
				tmp_dst_image[1].au64phyaddr[k] = dst_image.au64phyaddr[k] + tmp_dst_image[0].au32stride[k]*tmp_dst_image[0].u32height;
			}
			pstResizeCtrl.u16_num = 2;
			s32Ret = XMEDIA_API_IVE_Resize(&pIveHandle, tmp_src_image, tmp_dst_image, &pstResizeCtrl, XMEDIA_TRUE);
		}else{
			pstResizeCtrl.u16Num = 1;
			s32Ret = XMEDIA_API_IVE_Resize(&pIveHandle, &src_image, &dst_image, &pstResizeCtrl, XMEDIA_TRUE);
		}

		xmedia_bool pbFinish = XMEDIA_FALSE;
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
		{
			usleep(100);
			s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
			if (s32Ret != XMEDIA_SUCCESS) 
			{
				printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
				return s32Ret;
			}
		}
		
		s32Ret = XMEDIA_API_SYS_MmzFree(pu64phyaddrResize, ppVirAddrResize);
		if(s32Ret != XMEDIA_SUCCESS)
		{
			printf("XMEDIA_API_SYS_MmzFree failed, ret: %x\n", s32Ret);
		}
		else
		{
			;//printf("-==========resize success.\n");
		}
	}else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == src_image.en_type)
	{
		//ive不支持yuv   使用vgs来代替
		VGS_TASK_ATTR_S vgs_task;
		
		VGS_SCLCOEF_MODE_E vgs_sclcoef_mode = VGS_SCLCOEF_NORMAL;

		memset(&vgs_task, 0, sizeof(vgs_task));

		vgs_task.stImgIn.stVFrame.enField         = VIDEO_FIELD_FRAME;
		vgs_task.stImgIn.stVFrame.enPixelFormat   = PIXEL_FORMAT_YUV_SEMIPLANAR_420;//PIXEL_FORMAT_YUV_SEMIPLANAR_420;
		vgs_task.stImgIn.stVFrame.enVideoFormat   = VIDEO_FORMAT_LINEAR;
		vgs_task.stImgIn.stVFrame.enCompressMode  = COMPRESS_MODE_NONE;
		vgs_task.stImgIn.stVFrame.u32width        = src_image.u32width;
		vgs_task.stImgIn.stVFrame.u32height       = src_image.u32height;
		vgs_task.stImgIn.stVFrame.u32stride[0]    = src_image.au32stride[0];
		vgs_task.stImgIn.stVFrame.u32stride[1]    = src_image.au32stride[1];
		vgs_task.stImgIn.stVFrame.u32stride[2]    = src_image.au32stride[2];
		vgs_task.stImgIn.stVFrame.u64phyaddr[0]   = src_image.au64phyaddr[0];
		vgs_task.stImgIn.stVFrame.u64phyaddr[1]   = src_image.au64phyaddr[1];
		vgs_task.stImgIn.stVFrame.u64phyaddr[2]   = src_image.au64phyaddr[2];
		vgs_task.stImgIn.stVFrame.u64viraddr[0]   = src_image.au64viraddr[0];
		vgs_task.stImgIn.stVFrame.u64viraddr[1]   = src_image.au64viraddr[1];
		vgs_task.stImgIn.stVFrame.u64viraddr[2]   = src_image.au64viraddr[2];

		vgs_task.stImgOut.stVFrame.enField        = VIDEO_FIELD_FRAME;
		vgs_task.stImgOut.stVFrame.enPixelFormat  = PIXEL_FORMAT_YUV_SEMIPLANAR_420;//PIXEL_FORMAT_YUV_SEMIPLANAR_420;
		vgs_task.stImgOut.stVFrame.enVideoFormat  = VIDEO_FORMAT_LINEAR;
		vgs_task.stImgOut.stVFrame.enCompressMode = COMPRESS_MODE_NONE;
		vgs_task.stImgOut.stVFrame.u32width       = dst_image.u32width;
		vgs_task.stImgOut.stVFrame.u32height      = dst_image.u32height;
		vgs_task.stImgOut.stVFrame.u32stride[0]   = dst_image.au32stride[0];
		vgs_task.stImgOut.stVFrame.u32stride[1]   = dst_image.au32stride[1];
		vgs_task.stImgOut.stVFrame.u32stride[2]   = dst_image.au32stride[2];
		vgs_task.stImgOut.stVFrame.u64phyaddr[0]  = dst_image.au64phyaddr[0];
		vgs_task.stImgOut.stVFrame.u64phyaddr[1]  = dst_image.au64phyaddr[1];
		vgs_task.stImgOut.stVFrame.u64phyaddr[2]  = dst_image.au64phyaddr[2];
		vgs_task.stImgOut.stVFrame.u64viraddr[0]  = dst_image.au64viraddr[0];
		vgs_task.stImgOut.stVFrame.u64viraddr[1]  = dst_image.au64viraddr[1];
		vgs_task.stImgOut.stVFrame.u64viraddr[2]  = dst_image.au64viraddr[2];

		VGS_HANDLE mphHandle;
		s32Ret = XMEDIA_API_VGS_BeginJob(&mphHandle);
		if (s32Ret != XMEDIA_SUCCESS) {
			printf("[%s][FAILED] XMEDIA_API_VGS_BeginJob Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
			return s32Ret;
		}
		s32Ret = XMEDIA_API_VGS_AddScaleTask(mphHandle, &vgs_task, vgs_sclcoef_mode);
		if (s32Ret != XMEDIA_SUCCESS) {
			printf("[%s][FAILED] XMEDIA_API_VGS_AddScaleTask Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
			return s32Ret;
		}
		s32Ret = XMEDIA_API_VGS_EndJob(mphHandle);
		if (s32Ret != XMEDIA_SUCCESS) {
			printf("[%s][FAILED] XMEDIA_API_VGS_EndJob Error(%#x), file:%s, line:%d\n",  __func__, s32Ret, __FILE__, __LINE__);
			return s32Ret;
		}
	}
	
	

	// gettimeofday(&t1, NULL);
	// printf("===========vgs: %dus\n", (t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_usec - t0.tv_usec));
	return s32Ret;
}
*/

/*
int ive_resize_image_all(std::vector<xmedia_ive_image_s>& src_image, std::vector<xmedia_ive_image_s>& dst_image)
{
  	//缩放需要的额外内存
	xmedia_u64 pu64phyaddrResize = 0;
	xmedia_void* ppVirAddrResize = NULL;
	IVE_RESIZE_CTRL_S pstResizeCtrl;
	xmedia_u32 s32Ret = 0;
		
	s32Ret = XMEDIA_API_SYS_MmzAlloc(&pu64phyaddrResize, &ppVirAddrResize, NULL, NULL, 1024 * 30);
	if(s32Ret == XMEDIA_SUCCESS)
		;//printf("Alloc Resize Memory Successed. %p, %p\n", ppVirAddrResize, pu64phyaddrResize);
	else
		printf("Alloc Resize Memory Failed.\n");

	pstResizeCtrl.enMode = IVE_RESIZE_MODE_LINEAR;
	pstResizeCtrl.stMem.u64phyaddr = pu64phyaddrResize;//25 * U8C1_NUM + 49 * (pstResizeCtrl->u16Num – U8C1_NUM);
	pstResizeCtrl.stMem.u64viraddr = (xmedia_u64)ppVirAddrResize;
	pstResizeCtrl.stMem.u32Size = 25 * 1024;

	#if 0
	for(int i = 0; i < src_image.size(); i++)
	{
		IVE_SRC_IMAGE_S stSrcData = src_image[i];
		IVE_DST_IMAGE_S stDstData = dst_image[i];
		printf("stSrcData.u64viraddr[0]: %p\n", stSrcData.au64viraddr[0]);
		printf("stSrcData.u64viraddr[1]: %p\n", stSrcData.au64viraddr[1]);
		printf("stSrcData.u64viraddr[2]: %p\n", stSrcData.au64viraddr[2]);
		printf("stSrcData.u64phyaddr[0]: %p\n", stSrcData.au64phyaddr[0]);
		printf("stSrcData.u64phyaddr[1]: %p\n", stSrcData.au64phyaddr[1]);
		printf("stSrcData.u64phyaddr[2]: %p\n", stSrcData.au64phyaddr[2]);
		printf("stSrcData.u32width: %d\n", stSrcData.u32width);
		printf("stSrcData.u32height: %d\n", stSrcData.u32height);
		printf("stSrcData.u32stride[0]: %d\n", stSrcData.au32stride[0]);
		printf("stSrcData.u32stride[1]: %d\n", stSrcData.au32stride[1]);
		printf("stSrcData.u32stride[2]: %d\n", stSrcData.au32stride[2]);
		
		printf("stDstData.u64viraddr[0]: %p\n", stDstData.au64viraddr[0]);
		printf("stDstData.u64viraddr[1]: %p\n", stDstData.au64viraddr[1]);
		printf("stDstData.u64viraddr[2]: %p\n", stDstData.au64viraddr[2]);
		printf("stDstData.u64phyaddr[0]: %p\n", stDstData.au64phyaddr[0]);
		printf("stDstData.u64phyaddr[1]: %p\n", stDstData.au64phyaddr[1]);
		printf("stDstData.u64phyaddr[2]: %p\n", stDstData.au64phyaddr[2]);
		printf("stDstData.u32width: %d\n", stDstData.u32width);
		printf("stDstData.u32height: %d\n", stDstData.u32height);
		printf("stDstData.u32stride[0]: %d\n", stDstData.au32stride[0]);
		printf("stDstData.u32stride[1]: %d\n", stDstData.au32stride[1]);
		printf("stDstData.u32stride[2]: %d\n", stDstData.au32stride[2]);  
	}
	#endif
	IVE_HANDLE pIveHandle;
	pstResizeCtrl.u16Num = src_image.size();
	xmedia_ive_image_s stSrcData[16];
	xmedia_ive_image_s stDstData[16];
	for(size_t i = 0; i < src_image.size(); i++)
	{
		stSrcData[i] = src_image[i];
		stDstData[i] = dst_image[i];
	}
	s32Ret = XMEDIA_API_IVE_Resize(&pIveHandle, stSrcData, stDstData, &pstResizeCtrl, XMEDIA_TRUE);
	if(s32Ret != XMEDIA_SUCCESS)
	{
		printf("XMEDIA_API_IVE_Resize failed, ret: %x\n", s32Ret);
	}
	else
	{
		;//printf("XMEDIA_API_IVE_Resize images success.\n");
	}
	xmedia_bool pbFinish = XMEDIA_TRUE;
	s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
	while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	{
		usleep(100);
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		if (s32Ret != XMEDIA_SUCCESS) 
		{
			printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
			return s32Ret;
		}
	}
	XMEDIA_API_SYS_MmzFree(pu64phyaddrResize, ppVirAddrResize);
	return s32Ret;
}
*/

int ive_csc_image_yuv2bgr(xmedia_ive_image_s src_image, xmedia_ive_image_s dst_image)
{
	xmedia_u32 s32Ret = 0;
    xmedia_ive_handle pIveHandle;
	xmedia_ive_csc_ctrl_s pstCscCtrl;
    pstCscCtrl.en_mode = XMEDIA_IVE_CSC_MODE_PIC_BT709_YUV2RGB;
	if(src_image.u32height > 1080)
	{
		xmedia_ive_image_s  tmp_src_image[2];
		tmp_src_image[0].en_type = src_image.en_type;
		tmp_src_image[0].u32width = src_image.u32width;
		tmp_src_image[0].u32height = 1080;
		for(int k=0; k<2; k++)
		{
			tmp_src_image[0].au32stride[k] = src_image.au32stride[k];
			tmp_src_image[0].au64viraddr[k] = src_image.au64viraddr[k];
			tmp_src_image[0].au64phyaddr[k] = src_image.au64phyaddr[k];
		}

		tmp_src_image[1].en_type = src_image.en_type;
		tmp_src_image[1].u32width = src_image.u32width;
		tmp_src_image[1].u32height = src_image.u32height - 1080;
		
		tmp_src_image[1].au32stride[0] = src_image.au32stride[0];
		tmp_src_image[1].au64viraddr[0] = src_image.au64viraddr[0] + tmp_src_image[0].au32stride[0]*tmp_src_image[0].u32height;
		tmp_src_image[1].au64phyaddr[0] = src_image.au64phyaddr[0] + tmp_src_image[0].au32stride[0]*tmp_src_image[0].u32height;

		tmp_src_image[1].au32stride[1] = src_image.au32stride[1];
		tmp_src_image[1].au64viraddr[1] = src_image.au64viraddr[1] + tmp_src_image[0].au32stride[1]*tmp_src_image[0].u32height/2;
		tmp_src_image[1].au64phyaddr[1] = src_image.au64phyaddr[1] + tmp_src_image[0].au32stride[1]*tmp_src_image[0].u32height/2;
		
		
		int cut_dis_h = CALC_STRIDE(int(1080.f / src_image.u32height * dst_image.u32height), 2);
		// printf("cut_dis_h:%d\n", cut_dis_h);
		xmedia_ive_image_s  tmp_dst_image[2];
		tmp_dst_image[0].en_type = dst_image.en_type;
		tmp_dst_image[0].u32width = dst_image.u32width;
		tmp_dst_image[0].u32height = cut_dis_h;
		for(int k=0; k<3; k++)
		{
			tmp_dst_image[0].au32stride[k] = dst_image.au32stride[k];
			tmp_dst_image[0].au64viraddr[k] = dst_image.au64viraddr[k];
			tmp_dst_image[0].au64phyaddr[k] = dst_image.au64phyaddr[k];
		}

		tmp_dst_image[1].en_type = dst_image.en_type;
		tmp_dst_image[1].u32width = dst_image.u32width;
		tmp_dst_image[1].u32height = dst_image.u32height - cut_dis_h;
		for(int k=0; k<3; k++)
		{
			tmp_dst_image[1].au32stride[k] = dst_image.au32stride[k];
			tmp_dst_image[1].au64viraddr[k] = dst_image.au64viraddr[k] + tmp_dst_image[0].au32stride[k]*tmp_dst_image[0].u32height;
			tmp_dst_image[1].au64phyaddr[k] = dst_image.au64phyaddr[k] + tmp_dst_image[0].au32stride[k]*tmp_dst_image[0].u32height;
		}
		
		xmedia_ive_handle pIveHandle_tmp;
		s32Ret = xmedia_ive_csc(&pIveHandle_tmp, &tmp_src_image[0], &tmp_dst_image[0], &pstCscCtrl, XMEDIA_TRUE);

		s32Ret = xmedia_ive_csc(&pIveHandle, &tmp_src_image[1], &tmp_dst_image[1], &pstCscCtrl, XMEDIA_TRUE);
	}else{
		s32Ret = xmedia_ive_csc(&pIveHandle, &src_image, &dst_image, &pstCscCtrl, XMEDIA_TRUE);
	}
	if(s32Ret != XMEDIA_SUCCESS)
	{
		printf("XMEDIA_API_IVE_Resize failed, ret: %x\n", s32Ret);
	}
    
    xmedia_bool pbFinish = XMEDIA_FALSE;
    s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
	while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	{
		usleep(100);
		s32Ret = xmedia_ive_query(pIveHandle,&pbFinish,XMEDIA_TRUE);
		if (s32Ret != XMEDIA_SUCCESS) 
		{
			printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
			return s32Ret;
		}
	}
	return s32Ret;
}

//#include <iostream>

int ive_affine_trans(xmedia_ive_image_s pstSrcBgr, xmedia_ive_image_s pstDestBgr, float* points_from, float* points_to)
{
	// xmedia_u32 s32Ret = XMEDIA_SUCCESS;
	// XMEDIA_U16 u16RoiNum = 1;
	// XMEDIA_U16 u16PointPairNum = 5;

	// // 输入图像有效区域 w,h ->[20, 1024]范围内
	// IVE_RECT_U32_S astRoi[1] = {0};
	// astRoi[0].u32X = 0;
	// astRoi[0].u32Y = 0;
	// astRoi[0].u32width = pstSrcBgr.u32width;
	// astRoi[0].u32height = pstSrcBgr.u32height;

	// // 根据landmark计算有效的扩展区域
	// s32Ret = nnie_ive_cacle_trans_roi(pstSrcBgr, points_from, &astRoi[0]);
	
	// if(s32Ret < 0)
	// {
	// 	// SAMPLE_SVP_TRACE(SAMPLE_SVP_ERR_LEVEL_ERROR, "[%u, %u, %u, %u]\n", astRoi[0].u32X, astRoi[0].u32Y, 
	// 	// astRoi[0].u32width, astRoi[0].u32height);
	// 	printf("cacle_trans_roi failed\n");
	// 	return XMEDIA_FAILURE;
	// }
	
	// // 图像点对信息
	// IVE_SRC_MEM_INFO_S astPointPair[1] = {0};
	// // s32Ret = SAMPLE_COMM_IVE_CreateMemInfo(&astPointPair[0], sizeof(IVE_PERSP_TRANS_POINT_PAIR_S) * u16PointPairNum);
	// astPointPair[0].u32Size = sizeof(IVE_PERSP_TRANS_POINT_PAIR_S) * u16PointPairNum;
	// s32Ret = XMEDIA_API_SYS_MmzAlloc(&(astPointPair[0].u64phyaddr), (xmedia_void**)&(astPointPair[0].u64viraddr), NULL, NULL, astPointPair[0].u32Size);
    // if (s32Ret != XMEDIA_SUCCESS)
    // {
    //     printf("Mmz Alloc fail,Error(%#x)\n", s32Ret);
    //     return XMEDIA_FAILURE;
    // }

	// IVE_PERSP_TRANS_POINT_PAIR_S *pstTmp = (IVE_PERSP_TRANS_POINT_PAIR_S *)(XMEDIA_UL)astPointPair[0].u64viraddr;
	// for (int j = 0; j < u16PointPairNum; j++)
	// {
	// 	XMEDIA_U16 src_x = ((XMEDIA_U16)(points_from[j * 2 + 0] - astRoi[0].u32X));
	// 	XMEDIA_U16 src_y = ((XMEDIA_U16)(points_from[j * 2 + 1] - astRoi[0].u32Y));
	// 	XMEDIA_U16 dst_x = ((XMEDIA_U16)(points_to[j * 2 + 0]));
	// 	XMEDIA_U16 dst_y = ((XMEDIA_U16)(points_to[j * 2 + 1]));

	// 	// printf("get(%d) [%d, %d] [%d, %d]\n", j, src_x, src_y, dst_x, dst_y);

	// 	pstTmp->stSrcPoint.u14q2X = src_x << 2;
	// 	pstTmp->stSrcPoint.u14q2Y = src_y << 2;
	// 	pstTmp->stDstPoint.u14q2X = dst_x << 2;
	// 	pstTmp->stDstPoint.u14q2Y = dst_y << 2;
	// 	pstTmp++;
	// }

	// IVE_PERSP_TRANS_CTRL_S stAffineTransCtrl;
	// stAffineTransCtrl.enAlgMode = IVE_PERSP_TRANS_ALG_MODE_AFFINE;//IVE_PERSP_TRANS_ALG_MODE_SIM;
	// stAffineTransCtrl.enCscMode = IVE_PERSP_TRANS_CSC_MODE_NONE;
	// stAffineTransCtrl.u16RoiNum = u16RoiNum;
	// stAffineTransCtrl.u16PointPairNum = u16PointPairNum;

	// IVE_HANDLE IveHandle;
	// xmedia_bool bFinish = XMEDIA_FALSE;
	// xmedia_bool bBlock = XMEDIA_TRUE;
	// xmedia_bool bInstant = XMEDIA_TRUE;

	// if(XMEDIA_IVE_IMAGE_TYPE_U8C3_PLANAR == pstSrcBgr.en_type || XMEDIA_IVE_IMAGE_TYPE_U8C1 == pstSrcBgr.en_type)
	// {
	// 	int loop = XMEDIA_IVE_IMAGE_TYPE_U8C1 == pstSrcBgr.en_type ? 1 : 3;
	// 	for(int c = 0; c < loop; c++)
	// 	{
	// 		// 这里可能需要两个临时变量来转换一下输入和输出，因为不接受u8c3的格式
	// 		IVE_SRC_IMAGE_S pSrcIve;
	// 		IVE_DST_IMAGE_S pDstIve[1] = {0};

	// 		pSrcIve.en_type = XMEDIA_IVE_IMAGE_TYPE_U8C1;
	// 		pSrcIve.u32width = pstSrcBgr.u32width;
	// 		pSrcIve.u32height = pstSrcBgr.u32height;
	// 		pSrcIve.au32stride[0] = pstSrcBgr.au32stride[c];
	// 		pSrcIve.au64viraddr[0] = pstSrcBgr.au64viraddr[c];
	// 		pSrcIve.au64phyaddr[0] = pstSrcBgr.au64phyaddr[c];

	// 		pDstIve[0].en_type = XMEDIA_IVE_IMAGE_TYPE_U8C1;
	// 		pDstIve[0].u32width = pstDestBgr.u32width;
	// 		pDstIve[0].u32height = pstDestBgr.u32height;
	// 		pDstIve[0].au32stride[0] = pstDestBgr.au32stride[c];
	// 		pDstIve[0].au64viraddr[0] = pstDestBgr.au64viraddr[c];
	// 		pDstIve[0].au64phyaddr[0] = pstDestBgr.au64phyaddr[c];

	// 		s32Ret = XMEDIA_API_IVE_PerspTrans(&IveHandle, &pSrcIve, astRoi, astPointPair,
	// 		pDstIve, &stAffineTransCtrl, bInstant);
	// 		if(s32Ret != XMEDIA_SUCCESS)
	// 		{
	// 			XMEDIA_API_SYS_MmzFree(astPointPair[0].u64phyaddr, (xmedia_void *)(XMEDIA_UL)(astPointPair[0].u64viraddr));
	// 			// IVE_MMZ_FREE(astPointPair[0].u64phyaddr, astPointPair[0].u64viraddr);
	// 			return XMEDIA_FAILURE;
	// 		}
	// 		s32Ret = xmedia_ive_query(IveHandle, &bFinish, bBlock);
	// 		while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	// 		{
	// 			usleep(100);
	// 			s32Ret = xmedia_ive_query(IveHandle,&bFinish,bBlock);
	// 			if (s32Ret != XMEDIA_SUCCESS) 
	// 			{
	// 				printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
	// 				return s32Ret;
	// 			}
	// 		}
	// 	}
	// }
	// else if(XMEDIA_IVE_IMAGE_TYPE_YUV420SP == pstSrcBgr.en_type)
	// {
	// 	// printf("affine  yuv______\n");
	// 	s32Ret = XMEDIA_API_IVE_PerspTrans(&IveHandle, &pstSrcBgr, astRoi, astPointPair,
	// 										&pstDestBgr, &stAffineTransCtrl, bInstant);
	// 	if(s32Ret != XMEDIA_SUCCESS)
	// 	{
	// 		// printf("XMEDIA_API_IVE_PerspTrans[%d]:0x%x\n", c, s32Ret);
	// 		// printf("XMEDIA_API_IVE_PerspTrans:[%u, %u, %u, %p, %zu]\n",
	// 		// pstDestBgr.u32width, pstDestBgr.u32height, pstDestBgr.au32stride[0], pstDestBgr.au64viraddr[0], pstDestBgr.au64phyaddr[0]);

	// 		//printf("XMEDIA_API_IVE_PerspTrans:,[%u, %u, %u, %p, %zu]\n",
	// 		//pDstIve[0].u32width, pDstIve[0].u32height, pDstIve[0].au32stride[0], pDstIve[0].au64viraddr[0], pDstIve[0].au64phyaddr[0]);

	// 		//printf("XMEDIA_API_IVE_PerspTrans:[%u, %u, %u, %p, %zu]\n",
	// 		//pSrcIve.u32width, pSrcIve.u32height, pSrcIve.au32stride[0], pSrcIve.au64viraddr[0], pSrcIve.au64phyaddr[0]);
	// 		XMEDIA_API_SYS_MmzFree(astPointPair[0].u64phyaddr, (xmedia_void *)(XMEDIA_UL)(astPointPair[0].u64viraddr));
	// 		return XMEDIA_FAILURE;
	// 	}
	// 	s32Ret = xmedia_ive_query(IveHandle, &bFinish, bBlock);
	// 	while(XMEDIA_IVE_ERR_FD_SYS_TIMEOUT == s32Ret)
	// 	{
	// 		usleep(100);
	// 		s32Ret = xmedia_ive_query(IveHandle,&bFinish,bBlock);
	// 		if (s32Ret != XMEDIA_SUCCESS) 
	// 		{
	// 			printf("Error(%#x),xmedia_ive_query failed!\n",s32Ret);
	// 			return s32Ret;
	// 		}
	// 	}
	// }
	
	// XMEDIA_API_SYS_MmzFree(astPointPair[0].u64phyaddr, (xmedia_void *)(XMEDIA_UL)(astPointPair[0].u64viraddr));
	// // IVE_MMZ_FREE(astPointPair[0].u64phyaddr, astPointPair[0].u64viraddr);
	
	return 0;
}

// void mapping_to_image(cv::Rect rect, int width, int height, std::vector<cv::Point>& points)
// {
//     float width_scale = rect.width * 1. / width;
//     float height_scale = rect.height * 1. / height;
//     for(int n = 0; n < 5; n++)
//     {
//         cv::Point p(rect.x + points[n].x * width_scale, rect.y + points[n].y * height_scale);
//         points[n] = p;
//     }
// }

// void mapping_rect(cv::Rect src, int src_width, int src_height, int dst_width, int dst_height, cv::Rect& dst)
// {
// 	float width_scale = src_width * 1. / dst_width;
// 	float height_scale = src_height * 1. / dst_height;
// 	dst.x = src.x / width_scale;
// 	dst.width = src.width / width_scale;
// 	dst.y = src.y / height_scale;
// 	dst.height = src.height / height_scale;
// }


int min(int a, int b)
{
	if(a < b)
		return a;
	else
		return b;
}

int max(int a, int b)
{
	if(a > b)
		return a;
	else
		return b;
}

xmedia_ive_image_s FRAME_TO_IVE_IMAGE(const xmedia_video_frame_info& frame, xmedia_u64 &viraddr)
{
  xmedia_ive_image_s image;
  image.en_type = XMEDIA_IVE_IMAGE_TYPE_YUV420SP;
  image.au64phyaddr[0] = frame.frame.addr.y_phy_addr;
  image.au64phyaddr[1] = frame.frame.addr.c_phy_addr;
  image.au64phyaddr[2] = frame.frame.addr.c_phy_addr;

  image.au64viraddr[0] = (xmedia_u64)viraddr;
  image.au64viraddr[1] = image.au64viraddr[0] + frame.frame.stride.y_stride * frame.frame.height;
  image.au64viraddr[2] = image.au64viraddr[1];

  image.au32stride[0] = frame.frame.stride.y_stride;
  image.au32stride[1] = frame.frame.stride.c_stride;
  image.au32stride[2] = frame.frame.stride.c_stride;

  image.u32width = frame.frame.width;
  image.u32height = frame.frame.height;
  return image;
}

// FACE_IMAGE_S IVE_IMAGE_TO_FACE_IMAGE(const xmedia_ive_image_s& image)
// {
//   FACE_IMAGE_S _image;
//   for(int i = 0; i < 3; i++)
//   {
//     _image.au64phyaddr[i] = image.au64phyaddr[i];
//     _image.au64viraddr[i] = image.au64viraddr[i];
//     _image.au32stride[i] = image.au32stride[i];
//   }

//   _image.u32width = image.u32width;
//   _image.u32height = image.u32height;
//   _image.en_type = image.en_type;
//   return _image;
// }

// xmedia_ive_image_s FACE_IMAGE_TO_IVE_IMAGE(const FACE_IMAGE_S& image)
// {
//   xmedia_ive_image_s _image;
//   for(int i = 0; i < 3; i++)
//   {
//     _image.au64phyaddr[i] = image.au64phyaddr[i];
//     _image.au64viraddr[i] = image.au64viraddr[i];
//     _image.au32stride[i] = image.au32stride[i];
//   }

//   _image.u32width = image.u32width;
//   _image.u32height = image.u32height;
//   _image.en_type = (XMEDIA_IVE_IMAGE_TYPE_E)image.en_type;
//   return _image;
// }
