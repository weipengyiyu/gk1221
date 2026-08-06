/**
 * @file gui_menu.h
 * @author huangmingle (huangmingle@goke.com)
 * @brief
 * @version 0.1
 * @date 2024-05-14
 *
 * @copyright Copyright (c) 2024
 *
 */

#ifndef __SAMPLE_VEHICLE_GUI_H__
#define __SAMPLE_VEHICLE_GUI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "xmedia_type.h"

/*********************
 *      INCLUDES
 *********************/

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/
xmedia_s32 ui_init(xmedia_u32 width, xmedia_u32 heigh);
xmedia_void ui_exit(xmedia_void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /*__GUI_MENU_H__*/
