/**
 * @file xcam_fbdev.h
 * @author 
 * @brief 
 * @version 0.1
 * @date 
 * 
 * @copyright Copyright (c) 2024
 * 
 */

#ifndef _XCAM_FBDEV_H_
#define _XCAM_FBDEV_H_

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#ifndef LV_DRV_NO_CONF
#ifdef LV_CONF_INCLUDE_SIMPLE
#include "lv_drv_conf.h"
#else
#include "../../lv_drv_conf.h"
#endif
#endif

#if USE_FBDEV || USE_BSD_FBDEV

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/
void xcam_fbdev_init(uint32_t fb_index, uint32_t width, uint32_t height);
void xcam_fbdev_exit(uint32_t fb_index);
void xcam_fbdev_flush_fb0(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p);
void xcam_fbdev_flush_fb1(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p);
void xcam_fbdev_get_sizes(uint32_t fb_index, uint32_t *width, uint32_t *height, uint32_t *dpi);
/**
 * Set the X and Y offset in the variable framebuffer info.
 * @param xoffset horizontal offset
 * @param yoffset vertical offset
 */
void xcam_fbdev_set_offset(uint32_t fb_index, uint32_t xoffset, uint32_t yoffset);

void* xcam_fbdev_get_disp_buf1(uint32_t fb_index);
void* xcam_fbdev_get_disp_buf2(uint32_t fb_index);
uint32_t xcam_fbdev_get_disp_buf_size(uint32_t fb_index);

/**********************
 *      MACROS
 **********************/

#endif  /*USE_FBDEV*/

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /*_XCAM_FBDEV_H_*/
