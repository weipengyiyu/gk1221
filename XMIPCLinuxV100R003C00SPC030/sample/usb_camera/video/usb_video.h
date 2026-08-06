/*
 * Copyright (c) XMEDIA. All rights reserved.
 */
#ifndef __USB_VIDEO__
#define __USB_VIDEO__

int usb_video_init(void);
int usb_video_deinit(void);
int usb_video_open(void);
int usb_video_close(void);
int usb_video_start(void);
int usb_video_stop(void);
int usb_video_dump(char* buffer, int len);

#endif
